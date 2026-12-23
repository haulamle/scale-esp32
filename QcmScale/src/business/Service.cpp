#include "Service.h"
#include "Protocol.h"
#include "CsvStore.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebSocketsClient.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <esp_timer.h>
#include <esp_system.h>
#include <time.h>
#include <sys/time.h>
#include <cmath>
#include <algorithm>
#if __has_include("../../config.h")
#include "../../config.h"
#else
#include "../../config.example.h"
#endif
#if __has_include("../../business_config.h")
#include "../../business_config.h"
#else
#include "../../business_config.example.h"
#endif
static_assert(BusinessConfig::RFID_RX == 44, "7B RX GPIO44; recheck wiring before changing");
static_assert(!BusinessConfig::RFID_ENABLED ||
    (Config::HX711_DOUT != BusinessConfig::RFID_RX && Config::HX711_SCK != BusinessConfig::RFID_RX),
    "RFID RX must not overlap HX711");
namespace {
using namespace qcm;
SemaphoreHandle_t mutex;
QueueHandle_t commands;
Catalog catalog;
CsvStore store("/qcm");
Validator validator;
Business::View view{};
Business::Connection link_settings{};
Preferences settings;
ConnectionSettings saved_settings;
bool settings_open=false, settings_valid=true;
Text device_id;
WebSocketsClient socket;
bool fs_mounted=false, scan_waiting=false;
bool socket_started=false, sync_requested=true, socket_ready=false, online_before=false, time_started=false;
bool activity_pending=false, reconnect_settings=false, info_ready=false, cache_ready=false, full_requested=false;
uint32_t last_poll=0, admin_until=0, last_auth=0, pause_until=0, generation=0;
uint64_t last_timestamp=0;
unsigned auth_failures=0, heartbeat_ms=45000;
uint32_t last_engine_packet=0;
enum class Kind { Scan, Sync, Reconcile, Connection, Restart };
struct Command {
    Kind kind;
    char card[33], id[64];
    double weight;
    uint64_t timestamp;
    uint32_t generation;
    int product, size;
    bool mark_sent;
    ConnectionSettings settings;
};
struct Guard {
    Guard() { xSemaphoreTake(mutex, portMAX_DELAY); }
    ~Guard() { xSemaphoreGive(mutex); }
};
bool setup_required_locked() {
    return !saved_settings.pin[0] && !BusinessConfig::ADMIN_PIN[0] && catalog.admin_pin.empty() && catalog.admin_card.empty();
}
uint64_t clock_ms() { struct timeval t{};gettimeofday(&t,nullptr);return uint64_t(t.tv_sec)*1000+t.tv_usec/1000; }
bool clock_ready() { return time(nullptr)>=1735689600; }
bool network_ready() { return WiFi.status()==WL_CONNECTED && clock_ready(); }
Text url_encode(const Text &in) {
    Text out;const char *hex="0123456789ABCDEF";
    for (unsigned char c:in) {
        if ((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.') out+=char(c);
        else {out+='%';out+=hex[c>>4];out+=hex[c&15];}
    }
    return out;
}
class Body : public Stream {
    size_t maximum;
public:
    Text text;
    explicit Body(size_t max) : maximum(max) { text.reserve(4096); }
    int available() override {return 0;} int read() override {return -1;} int peek() override {return -1;}
    void flush() override {}
    size_t write(uint8_t c) override { return write(&c,1); }
    size_t write(const uint8_t *data,size_t n) override {
        if (n>maximum-text.size()) return 0;
        text.append(reinterpret_cast<const char*>(data),n);return n;
    }
};
struct Response { int status=0;Text body; bool complete=false; };
Response request(const char *path,const Text &payload={},const Record *record=nullptr,size_t limit=256*1024) {
    Response result;
    if (!network_ready() || !Config::ROOT_CA[0] || !link_settings.key[0]) return result;
    String base=link_settings.url;
    if (!base.startsWith("https://")) return result;
    while (base.endsWith("/")) base.remove(base.length()-1);
    WiFiClientSecure tls;tls.setCACert(Config::ROOT_CA);tls.setHandshakeTimeout(5);
    HTTPClient http;http.setConnectTimeout(3000);http.setTimeout(5000);
    if (!http.begin(tls,base+path)) return result;
    http.addHeader("Content-Type","application/json");
    http.addHeader("Accept-Encoding","identity");
    http.addHeader("x-device-id",record?record->device.c_str():device_id.c_str());
    http.addHeader("x-access-key",link_settings.key);
    if (record) {
        http.addHeader("program_id",record->program.c_str());
        http.addHeader("scale_id",record->device.c_str());
    }
    result.status=payload.empty()?http.GET():http.POST((uint8_t*)payload.data(),payload.size());
    if (result.status>0 && http.getSize()<=int(limit)) {
        Body body(limit);
        result.complete=http.writeToStream(&body)>=0;
        if (result.complete) result.body=std::move(body.text);
    }
    http.end();return result;
}
void update_view() {
    Guard guard;
    view.count=0;view.pending=0;view.uncertain=0;view.rejected=0;view.input=0;view.output=0;
    for (auto &t:store.archived) if (t.program==catalog.program) {
        view.count+=t.count;view.input+=t.input;view.output+=t.output;
    }
    for (auto &r:store.records) {
        if (r.delivery==Delivery::Pending || r.delivery==Delivery::Sending) ++view.pending;
        if (r.delivery==Delivery::Uncertain) ++view.uncertain;
        if (r.delivery==Delivery::Rejected) ++view.rejected;
        if (r.program==catalog.program) {
            ++view.count;
            if (r.valid) { if (r.input) view.input+=r.weight;else view.output+=r.weight; }
        }
    }
    strlcpy(view.last_time,store.records.empty()?"":store.records.back().timestamp.c_str(),sizeof(view.last_time));
    view.storage=fs_mounted && store.ready();
    view.ready=cache_ready && view.storage && catalog.enabled && catalog.status=="Running";
    view.socket=socket_ready;
    strlcpy(view.program,catalog.name.empty()?"Chưa có chương trình":catalog.name.c_str(),sizeof(view.program));
    strlcpy(view.status,catalog.status.empty()?"Chưa đồng bộ":catalog.status.c_str(),sizeof(view.status));
    ++view.revision;
}
bool mount_storage() {
    // Do not ever format a nonblank partition automatically.
    if (LittleFS.begin(false,"/qcm",8,"ffat")) return true;
    const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"ffat");
    if (!p) return false;
    uint8_t block[512];
    for (size_t offset=0;offset<p->size;offset+=sizeof(block)) {
        if (esp_partition_read(p,offset,block,sizeof(block))!=ESP_OK) return false;
        for (auto b:block) if (b!=0xff) return false;
        if ((offset&0xffff)==0) vTaskDelay(1);
    }
    bool formatted=LittleFS.format();
    esp_log_level_set("*",ESP_LOG_NONE);
    return formatted && LittleFS.begin(false,"/qcm",8,"ffat");
}
void rebuild_validator() {
    validator.reset();
    if (!clock_ready()) return;
    for (auto &r:store.records) {
        struct tm tm{};
        if (!strptime(r.timestamp.c_str(),"%Y-%m-%dT%H:%M:%S",&tm)) continue;
        uint64_t when=uint64_t(mktime(&tm))*1000; // TZ is UTC for wire timestamps.
        size_t dot=r.timestamp.find('.');
        if (dot!=Text::npos) when+=strtoul(r.timestamp.c_str()+dot+1,nullptr,10);
        if (r.program==catalog.program) validator.remember(catalog,r,when);
        last_timestamp=std::max(last_timestamp,when);
    }
}
bool commit_catalog(Catalog &next,bool reset_selection) {
    {Guard guard;cache_ready=false;view.ready=false;}
    if (!store.save_catalog(next)) { App::notify("Lỗi lưu CSV danh mục. Chưa xác nhận đồng bộ.");return false; }
    Catalog persisted;
    if (!store.load_catalog(persisted)) {App::notify("Không đọc lại được CSV danh mục. Chưa mở cân.");return false;}
    next=std::move(persisted);
    {
        Guard guard;
        catalog=std::move(next);cache_ready=!catalog.program.empty() && catalog_valid(catalog);
        if (reset_selection || view.product<0 || size_t(view.product)>=catalog.products.size()) {
            view.product=-1;
            for (size_t i=0;i<catalog.products.size();++i) if (!catalog.products[i].sizes.empty()) {view.product=int(i);break;}
            view.size=-1;
        }
        if (view.product>=0 && view.size>=int(catalog.products[view.product].sizes.size())) view.size=-1;
        ++generation;
    }
    rebuild_validator();update_view();return true;
}
bool device_info() {
    auto response=request("/api/v1/iot/device-info");
    if (response.status!=200 || !response.complete) return false;
    cJSON *j=cJSON_Parse(response.body.c_str());Catalog next;
    {Guard guard;next=catalog;}
    bool valid=apply_device(next,j);cJSON_Delete(j);
    if (!valid) return false;
    if (!next.enabled) {Guard guard;cache_ready=false;view.ready=false;}
    bool changed=catalog_csv(next)!=catalog_csv(catalog);
    if (changed && !commit_catalog(next,false)) return false;
    info_ready=true;return true;
}
Text sync_body(bool full,const char *action=nullptr,const Text &program={}) {
    cJSON *j=cJSON_CreateObject();if (!j) return {};
    cJSON_AddStringToObject(j,"device_id",device_id.c_str());
    if (action) {
        cJSON *p=cJSON_AddObjectToObject(j,"scale_program");
        cJSON_AddStringToObject(p,"id",program.c_str());
        cJSON_AddBoolToObject(p,action,true);
    } else if (full) cJSON_AddBoolToObject(j,"reload_required",true);
    else cJSON_AddBoolToObject(j,"reload_required",false);
    char *text=cJSON_PrintUnformatted(j);Text out=text?text:"";cJSON_free(text);cJSON_Delete(j);return out;
}
void synchronize() {
    if (!network_ready()) return;
    // A failed refresh never grants new permissions; cached offline operation remains available.
    if (!device_info() && !info_ready) { App::notify("Chưa lấy được thông tin thiết bị. Kiểm tra ID, access key và CA.");return; }
    bool full=full_requested || !cache_ready;
    // Omit reload flag for regular polls: do not clear an unpersisted server reload request.
    Text body;
    if (full) body=sync_body(true);
    else {
        body="{\"device_id\":\"";body+=device_id;body+="\"}";
    }
    auto response=request("/api/v1/iot/sync",body);
    if (response.status!=201 && response.status!=200) { App::notify("Chưa đồng bộ được chương trình; đang giữ CSV hiện có.");return; }
    cJSON *j=response.complete?cJSON_Parse(response.body.c_str()):nullptr;
    Catalog next;SyncResult result=apply_sync(catalog,j,next,full);
    cJSON_Delete(j);
    if (result==SyncResult::NeedFull) {
        // Block stale old-program selections immediately until a full valid catalog arrives.
        {Guard guard;cache_ready=false;view.ready=false;view.size=-1;}
        full_requested=true;
        App::notify("Cần danh mục đầy đủ. Đang yêu cầu lại size/nhân viên từ máy chủ.");return;
    }
    if (result==SyncResult::Invalid) { App::notify("Danh mục API không hợp lệ/quá giới hạn. CSV cũ được giữ lại.");return; }
    bool changed_program=next.program!=catalog.program;
    if (changed_program || next.status!="Running") {Guard guard;cache_ready=false;view.ready=false;}
    Text status=next.status, program=next.program;
    bool changed=catalog_csv(next)!=catalog_csv(catalog);
    if (changed && !commit_catalog(next,changed_program || full)) return;
    if (!changed) {cache_ready=!catalog.program.empty() && catalog_valid(catalog);update_view();}
    full_requested=false;
    // ACK only after the full CSV has been flushed and atomically committed.
    if (status=="DeviceToStart" || status=="DeviceToPause" || status=="DeviceToStop") {
        const char *action=status=="DeviceToStart"?"started":"stopped";
        auto ack=request("/api/v1/iot/sync",sync_body(false,action,program));
        cJSON *json=ack.complete?cJSON_Parse(ack.body.c_str()):nullptr;
        const cJSON *p=cJSON_GetObjectItemCaseSensitive(json,"scale_program");
        const cJSON *state=cJSON_GetObjectItemCaseSensitive(p,"status");
        const cJSON *id=cJSON_GetObjectItemCaseSensitive(p,"id");
        if ((ack.status==200 || ack.status==201) && cJSON_IsString(state) && cJSON_IsString(id) &&
            program==id->valuestring && ((status=="DeviceToStart" && strcmp(state->valuestring,"Running")==0) ||
            (status=="DeviceToPause" && strcmp(state->valuestring,"Paused")==0) ||
            (status=="DeviceToStop" && strcmp(state->valuestring,"Stopped")==0))) {
            Catalog acknowledged=catalog;acknowledged.status=state->valuestring;
            commit_catalog(acknowledged,false);
        }
        cJSON_Delete(json);
    }
    if (full) request("/api/v1/iot/sync",sync_body(false),nullptr,4096); // Ignore thin ACK data.
    if (catalog.status!="Running") pause_until=0;
    App::notify(catalog.status=="Running"?"Đã đồng bộ CSV. Chọn size rồi quét thẻ để cân.":"Đã cập nhật trạng thái chương trình.");
}
void process_scan(const Command &cmd) {
    if (cmd.generation!=generation || !cache_ready || !catalog.enabled || catalog.status!="Running") {
        App::notify("Chương trình/danh mục đã thay đổi hoặc đang dừng. Chọn lại size rồi cân.");return;
    }
    auto found=resolve(catalog,cmd.card,cmd.product,cmd.size);
    if (!found.error.empty()) { App::notify(found.error.c_str(),Notice::Error);return; }
    if (!store.ready() || LittleFS.totalBytes()-LittleFS.usedBytes()<256*1024) {
        App::notify("Bộ nhớ CSV lỗi/đầy. Chưa ghi nhận lần cân.");return;
    }
    const auto &p=catalog.products[found.product];const auto &s=p.sizes[found.size];
    Record record;record.program=catalog.program;record.device=device_id;
    record.card=normalize(catalog.workers[found.worker].card);record.scanned=normalize(cmd.card);
    record.staff=catalog.workers[found.worker].name;record.product=p.code;record.product_name=p.name;
    record.stage=p.stage;record.size=s.code;record.weight=cmd.weight;record.input=s.input;
    uint64_t stamp=std::max(cmd.timestamp,last_timestamp+1);
    // Milliseconds must be unique because scale-web deduplicates using device + timestamp.
    if (stamp>cmd.timestamp+10000) {App::notify("Đồng hồ đang lùi. Đồng bộ giờ trước khi cân.");return;}
    time_t seconds=stamp/1000;struct tm utc{};gmtime_r(&seconds,&utc);
    char timestamp[32],base[24];strftime(base,sizeof(base),"%Y-%m-%dT%H:%M:%S",&utc);
    snprintf(timestamp,sizeof(timestamp),"%s.%03uZ",base,unsigned(stamp%1000));record.timestamp=timestamp;
    char local_id[64];snprintf(local_id,sizeof(local_id),"%s-%llu",device_id.c_str(),(unsigned long long)stamp);
    record.id=local_id;
    // Only mutate fraud history if CSV persistence succeeds.
    Validator candidate=validator;
    auto verdict=candidate.check(catalog,s,record.card,record.weight,stamp);
    record.valid=verdict.valid;
    bool saved; {Guard guard; saved=store.add(record);}
    if (!saved) {App::notify("Không ghi được CSV. Kiểm tra bộ nhớ hoặc bản ghi chờ đối soát.");return;}
    validator=std::move(candidate);last_timestamp=stamp;
    {
        Guard guard;
        if (catalog.force_size) view.size=-1;
        else {view.product=found.product;view.size=found.size;}
        snprintf(view.last,sizeof(view.last),"%s | %s | %.3f kg | %s",record.staff.c_str(),
            record.size.c_str(),record.weight,record.valid?"Hợp lệ":"Cần duyệt");
    }
    Text message=record.scanned+" - "+record.staff+"\n"+record.product_name+" - "+record.size+
        (record.input?" - Đầu vào: ":" - Đầu ra: ")+number(record.weight)+" kg\n"+
        (record.valid?Text("Đã ghi nhận khối lượng"):verdict.message);
    App::notify(message.c_str(),record.valid?Notice::Success:Notice::Warning);update_view();
}
void send_pending() {
    if (!network_ready() || !info_ready || !catalog.enabled || !store.ready()) return;
    for (size_t i=0;i<store.records.size();++i) {
        auto &r=store.records[i];
        if (r.delivery!=Delivery::Pending) continue;
        if (r.device!=device_id) { App::notify("CSV có ID thiết bị khác. Cần đối soát trước khi gửi.");return; }
        Text payload=transaction_json(r);
        bool sending=false; {Guard guard; if (!payload.empty()) sending=store.transition(i,Delivery::Sending);}
        if (!sending) return;
        Text path="/api/v1/iot/scale/"+url_encode(r.program)+"/"+url_encode(r.device)+"/data";
        auto response=request(path.c_str(),payload,&r,16384);
        cJSON *j=response.complete?cJSON_Parse(response.body.c_str()):nullptr;
        const cJSON *id=cJSON_GetObjectItemCaseSensitive(j,"id");
        if (response.status>=200 && response.status<300 && cJSON_IsString(id) && id->valuestring[0]) {
            bool sent; {Guard guard;sent=store.transition(i,Delivery::Sent,id->valuestring);}
            if (sent) {
                const cJSON *messages=cJSON_GetObjectItemCaseSensitive(j,"messages"), *m;
                cJSON_ArrayForEach(m,messages) {
                    const cJSON *code=cJSON_GetObjectItemCaseSensitive(m,"code");
                    if (cJSON_IsString(code) && strcmp(code->valuestring,"ExceedBlockLimit")==0)
                        App::notify("Bồn đã đạt giới hạn khối lượng. Kiểm tra thông báo trên scale-web.");
                }
            }
        } else {
            Delivery state=response.status>=400 && response.status<500 && response.status!=408 ?
                Delivery::Rejected:Delivery::Uncertain;
            {Guard guard;store.transition(i,state);}
            App::notify(state==Delivery::Rejected?"Máy chủ từ chối bản ghi. CSV được giữ để đối soát.":
                "Lần gửi chưa rõ kết quả. CSV được giữ; kiểm tra scale-web trước khi gửi lại.");
        }
        cJSON_Delete(j);update_view();return; // One record per loop; keep Socket.IO responsive.
    }
}
void socket_event(WStype_t type,uint8_t *payload,size_t length) {
    if (type==WStype_DISCONNECTED || type==WStype_ERROR) {socket_ready=false;return;}
    if (type!=WStype_TEXT || length>8192) return;
    last_engine_packet=millis();
    auto packet=socket_packet(Text(reinterpret_cast<char*>(payload),length));
    if (!packet.reply.empty()) socket.sendTXT(packet.reply.c_str(),packet.reply.size());
    switch (packet.kind) {
        case SocketKind::Open: heartbeat_ms=packet.heartbeat_ms;break;
        case SocketKind::Connected: socket_ready=true;sync_requested=true;break;
        case SocketKind::Sync: sync_requested=true;break;
        case SocketKind::Pause: pause_until=millis()+packet.seconds*1000;break;
        case SocketKind::Disconnect: socket_ready=false;socket.disconnect();break;
        case SocketKind::Update: App::notify("Bản cập nhật Pi không dùng cho ESP32. Nạp firmware ESP32 bằng USB.");break;
        default:break;
    }
}
void start_socket() {
    String host=BusinessConfig::SOCKET_HOST;
    uint16_t port=BusinessConfig::SOCKET_PORT;
    if (!host.length()) {
        String base=link_settings.url;
        if (!base.startsWith("https://")) return;
        base.remove(0,8);int slash=base.indexOf('/');if (slash>=0) base.remove(slash);
        int colon=base.indexOf(':');
        if (colon>=0) {port=base.substring(colon+1).toInt();base.remove(colon);}
        host=base;
    }
    if (!host.length() || !port || !Config::ROOT_CA[0]) return;
    Text path="/socket.io/?EIO=4&transport=websocket&type=device&deviceId="+url_encode(device_id)+
        "&accessKey="+url_encode(link_settings.key);
    socket.onEvent(socket_event);
    socket.beginSslWithCA(host.c_str(),port,path.c_str(),Config::ROOT_CA,"");
    socket.setReconnectInterval(10000);socket_started=true;
}
void rfid_task(void*) {
    HardwareSerial reader(1);
    reader.begin(9600,SERIAL_8N1,BusinessConfig::RFID_RX,-1);
    Rdm6300 parser;Text card;
    for (;;) {
        while (reader.available()) if (parser.feed(uint8_t(reader.read()),millis(),card)) App::send(card.c_str());
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
void service_task(void*) {
    bool mounted=mount_storage(); fs_mounted=mounted;
    if (mounted) {
        Guard guard; bool restored=store.load(catalog);
        cache_ready=restored && !catalog.program.empty() && catalog_valid(catalog);
        if (!restored) App::notify("CSV hỏng/không đọc được. Dữ liệu được giữ nguyên; tạm khóa ghi cân.");
    } else App::notify("Không gắn được bộ nhớ CSV. Không tự xóa dữ liệu. Cần kiểm tra flash.");
    {Guard guard;view.settings_ready=true;view.storage=mounted && store.ready();view.product=-1;
            for (size_t i=0;i<catalog.products.size();++i) if (!catalog.products[i].sizes.empty()) {view.product=int(i);break;}view.size=-1;}
    if (!mounted) cache_ready=false;
    update_view();
    setenv("TZ","UTC0",1);tzset();
    WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);
    device_id=Config::DEVICE_ID;
    if (device_id.empty()) {String mac=WiFi.macAddress();mac.replace(":","");mac.toUpperCase();device_id=mac.c_str();}
    App::network(false,"Đang kết nối Wi-Fi...",device_id.c_str());
    if (link_settings.ssid[0]) WiFi.begin(link_settings.ssid,link_settings.password);
    uint32_t reconnect_at=millis(),last_send=0,last_compact=0;
    bool rebuilt=false;
    for (;;) {
        Command cmd{};
        if (xQueueReceive(commands,&cmd,0)==pdTRUE) {
            if (cmd.kind==Kind::Restart) {
                auto scale=App::snapshot();
                if (scale.collecting || scale.sending || uxQueueMessagesWaiting(commands))
                    App::notify("Đang lưu/xử lý. Vui lòng khởi động lại sau.",Notice::Warning);
                else esp_restart(); // Business task is between CSV/API operations here.
            }
            if (cmd.kind==Kind::Sync) {sync_requested=true;full_requested=true;}
            if (cmd.kind==Kind::Scan) {process_scan(cmd);{Guard guard;scan_waiting=false;}App::busy(false);}
            if (cmd.kind==Kind::Reconcile) {
                for (size_t i=0;i<store.records.size();++i) if (store.records[i].id==cmd.id) {
                    bool ok;{Guard guard;ok=store.reconcile(i,cmd.mark_sent);}App::notify(ok?"Đã lưu quyết định đối soát vào CSV.":"Không cập nhật được CSV.");break;
                }
                update_view();
            }
            if (cmd.kind==Kind::Connection) {
                // NVS commits the PIN and credentials in one atomic blob.
                bool ok=settings_open && settings.putBytes("setup",&cmd.settings,sizeof(cmd.settings))==sizeof(cmd.settings);
                if (ok) {
                    Guard guard;saved_settings=cmd.settings;link_settings=saved_settings.connection;
                    ++view.connection_revision;admin_until=0;auth_failures=0;
                }
                {Guard guard;view.connection_saving=false;}
                if (ok) {reconnect_settings=true;App::notify("Đã lưu kết nối. Đang kết nối lại...");}
                else App::notify("Không lưu được cấu hình. Vui lòng thử lại; kết nối cũ được giữ.");
            }
        }
        bool online=WiFi.status()==WL_CONNECTED;
        if (online && !time_started) {configTime(0,0,"pool.ntp.org","time.google.com");time_started=true;}
        if (clock_ready() && !rebuilt) {rebuild_validator();rebuilt=true;}
        if (reconnect_settings) {
            if (socket_started) socket.disconnect();
            socket_started=false;socket_ready=false;info_ready=false;online_before=false;
            WiFi.disconnect();WiFi.begin(link_settings.ssid,link_settings.password);reconnect_settings=false;
        }
        if (!online && uint32_t(millis()-reconnect_at)>30000 && link_settings.ssid[0]) {WiFi.reconnect();reconnect_at=millis();}
        bool ready=online && clock_ready();
        if (ready && !online_before) {sync_requested=true;info_ready=false;}
        online_before=ready;
        if (ready && link_settings.key[0] && Config::ROOT_CA[0]) {
            if (!socket_started) start_socket();
            socket.loop();
            if (socket_ready && uint32_t(millis()-last_engine_packet)>heartbeat_ms+3000) {
                socket.disconnect();socket_ready=false;
            }
            bool activity;
            {Guard guard;activity=activity_pending;activity_pending=false;}
            if (activity && socket_ready) {
                Text packet=interaction_packet(device_id,catalog.program);
                socket.sendTXT(packet.c_str(),packet.size());pause_until=0;
            }
            if (sync_requested || uint32_t(millis()-last_poll)>=BusinessConfig::POLL_MS) {
                sync_requested=false;last_poll=millis();synchronize();
                if (socket_started) socket.loop();
            }
            if (uint32_t(millis()-last_send)>1200) {last_send=millis();send_pending();}
        } else if (socket_ready) {socket.disconnect();socket_ready=false;}
        if (pause_until && int32_t(millis()-pause_until)>=0) {pause_until=0;sync_requested=true;}
        char network[160];
        snprintf(network,sizeof(network),"%s | %s | %s",online?WiFi.localIP().toString().c_str():"Chưa có Wi-Fi",
            clock_ready()?"Giờ OK":"Chờ giờ NTP",socket_ready?"Socket.IO OK":"Socket.IO chờ");
        App::network(ready,network,device_id.c_str());
        {Guard guard;view.socket=socket_ready;view.pause_seconds=pause_until?unsigned((pause_until-millis()+999)/1000):0;}
        if (mounted && store.ready() && uint32_t(millis()-last_compact)>60000) {
            last_compact=millis();
            File f=LittleFS.open("/records.csv","r");size_t bytes=f?f.size():0;f.close();
            if (bytes>2*1024*1024 && bytes>store.records.size()*1500) {Guard guard;store.compact();}
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
Text clean_option(Text text) {
    for (char &c:text) if (c=='\n'||c=='\r') c=' ';
    return text;
}
}
namespace Business {
void begin() {
    mutex=xSemaphoreCreateMutex();commands=xQueueCreate(4,sizeof(Command));
    configASSERT(mutex && commands);
    cJSON_Hooks hooks;
    hooks.malloc_fn=[](size_t n)->void* {return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);};
    hooks.free_fn=free;cJSON_InitHooks(&hooks);
    strlcpy(link_settings.ssid,Config::WIFI_SSID,sizeof(link_settings.ssid));
    strlcpy(link_settings.password,Config::WIFI_PASSWORD,sizeof(link_settings.password));
    strlcpy(link_settings.url,Config::API_BASE_URL,sizeof(link_settings.url));
    strlcpy(link_settings.key,Config::ACCESS_KEY,sizeof(link_settings.key));
    saved_settings.connection=link_settings;
    settings_open=settings.begin("qcm-connect",false);
    if (settings_open) {
        size_t length=settings.getBytesLength("setup");
        if (length) {
            ConnectionSettings loaded;
            settings_valid=length==sizeof(loaded) && settings.getBytes("setup",&loaded,sizeof(loaded))==sizeof(loaded) &&
                decode_settings(&loaded,sizeof(loaded),saved_settings);
        } else if (settings.getBytesLength("connection")==sizeof(Connection)) {
            Connection legacy{};
            if (settings.getBytes("connection",&legacy,sizeof(legacy))==sizeof(legacy) && connection_terminated(legacy))
                saved_settings.connection=legacy;
            else settings_valid=false;
        }
    }
    link_settings=saved_settings.connection;
    view.product=-1;view.size=-1;
    configASSERT(xTaskCreatePinnedToCore(service_task,"qcm-business",18432,nullptr,1,nullptr,0)==pdPASS);
    if (BusinessConfig::RFID_ENABLED)
        configASSERT(xTaskCreatePinnedToCore(rfid_task,"rdm6300",4096,nullptr,1,nullptr,0)==pdPASS);
}
View snapshot() {
    Guard guard;View result=view;
    result.setup_required=result.settings_ready && setup_required_locked();
    result.connection_missing=!link_settings.ssid[0] || !link_settings.key[0];
    result.admin=admin_until && int32_t(admin_until-millis())>0;
    return result;
}
Text product_options() {
    Guard guard;Text out;
    for (auto &p:catalog.products) {if (!out.empty()) out+='\n';out+=clean_option(p.name+" / "+p.stage_name);}
    return out.empty()?Text("Chưa đồng bộ"):out;
}
Text size_options() {
    Guard guard;Text out="Chọn size";
    if (view.product>=0 && size_t(view.product)<catalog.products.size())
        for (auto &s:catalog.products[view.product].sizes) out+="\n"+clean_option(s.name+" ["+s.code+"]"+(s.input?" - Nhập":""));
    return out;
}
List<Size> size_choices() {
    Guard guard;
    if (view.product>=0 && size_t(view.product)<catalog.products.size()) return catalog.products[view.product].sizes;
    return {};
}
void select_product(int p) {
    Guard guard;
    if (!catalog.allow_stage && view.product>=0 && p!=view.product) {App::notify("Thiết bị không được phép đổi công đoạn.");return;}
    if (p>=0 && size_t(p)<catalog.products.size()) {view.product=p;view.size=-1;++view.revision;activity_pending=true;}
}
void select_size(int s) {
    Guard guard;
    if (view.product>=0 && s>=-1 && s<int(catalog.products[view.product].sizes.size())) {
        view.size=s;++view.revision;activity_pending=true;
    }
}
bool admin() {Guard guard;return admin_until && int32_t(admin_until-millis())>0;}
bool unlock(const char *pin) {
    Guard guard;
    if (auth_failures>=5 && uint32_t(millis()-last_auth)<30000) return false;
    Text expected=catalog.admin_pin.empty()?(saved_settings.pin[0]?saved_settings.pin:BusinessConfig::ADMIN_PIN):catalog.admin_pin;
    if (!expected.empty() && pin && expected==pin) {admin_until=millis()+5*60000;auth_failures=0;return true;}
    ++auth_failures;last_auth=millis();return false;
}
void lock() {Guard guard;admin_until=0;}
void interacted() {Guard guard;activity_pending=true;}
void request_restart() {
    if (!admin()) {App::notify("Mở quản trị trước khi khởi động lại.",Notice::Warning);return;}
    Command cmd{};cmd.kind=Kind::Restart;
    if (xQueueSend(commands,&cmd,0)!=pdTRUE) App::notify("Hàng đợi đang bận.",Notice::Warning);
}
void request_sync() {Command c{};c.kind=Kind::Sync;if (xQueueSend(commands,&c,0)!=pdTRUE) App::notify("Hàng đợi đang bận.");}
void scan(const char *raw,const ScaleView &scale) {
    Text card=normalize(raw?raw:"");
    if (card.empty() || card.size()>32) {App::notify("Mã thẻ không hợp lệ.");return;}
    Command cmd{};cmd.kind=Kind::Scan;cmd.weight=scale.weight;cmd.timestamp=clock_ms();
    {
        Guard guard;activity_pending=true;
        if (!catalog.admin_card.empty() && card==catalog.admin_card) {
            admin_until=millis()+5*60000;App::notify("Đã mở quản trị bằng thẻ. Mở HIỆU CHUẨN hoặc KẾT NỐI.");return;
        }
        if (!catalog.zero_card.empty() && card==catalog.zero_card) {App::zero();return;}
        if (!view.ready) {App::notify("Chưa sẵn sàng: cần CSV hợp lệ và chương trình Running.");return;}
        cmd.product=view.product;cmd.size=view.size;cmd.generation=generation;
    }
    if (scale.sending || scale.collecting) {App::notify("Đang xử lý. Vui lòng đợi.");return;}
    if (!scale.calibrated || !scale.stable || !scale.has_sample ||
        uint32_t(millis()-scale.sample_ms)>=Config::SENSOR_TIMEOUT_MS || !std::isfinite(scale.weight) || scale.weight<=0) {
        App::notify("Cần cân dương, ổn định, đã hiệu chuẩn và HX711 đang hoạt động.");return;
    }
    if (!clock_ready()) {App::notify("Cần đồng bộ giờ NTP một lần sau khi bật nguồn để lưu thời gian cân.");return;}
    strlcpy(cmd.card,card.c_str(),sizeof(cmd.card));
    {Guard guard;if (scan_waiting) {App::notify("Đang xử lý thẻ trước. Vui lòng đợi.");return;}scan_waiting=true;}
    App::busy(true);
    if (xQueueSend(commands,&cmd,0)!=pdTRUE) {{Guard guard;scan_waiting=false;}App::busy(false);App::notify("Hàng đợi đang bận, chưa lưu lần cân.");}
}
Text history(unsigned page,Text *record_id) {
    Guard guard;

    Text out;
    size_t offset=size_t(page);
    for (size_t n=offset;n<std::min(store.records.size(),offset+1);++n) {
        const auto &r=store.records[store.records.size()-1-n];
        if (record_id && n==offset) *record_id=r.id;
        out+=r.timestamp+" | "+r.staff+" | "+r.size+"\n";
        out+="SP: "+r.product+" | Công đoạn: "+r.stage+"\n";
        out+="Thẻ quét: "+r.scanned+" | Thẻ chính: "+r.card+"\n";
        out+=number(r.weight)+" kg | "+delivery_name(r.delivery)+(r.valid?" | Hợp lệ":" | Cần duyệt")+"\n";
        out+="ID: "+r.id+"\nWeb ID: "+r.server_id+"\n";
    }
    return out.empty()?Text("Chưa có bản ghi CSV"):out;
}
void reconcile(const char *id,bool mark_sent) {
    if (!admin()) {App::notify("Cần quyền quản trị để đối soát.");return;}
    Command cmd{};cmd.kind=Kind::Reconcile;cmd.mark_sent=mark_sent;strlcpy(cmd.id,id?id:"",sizeof(cmd.id));
    if (xQueueSend(commands,&cmd,0)!=pdTRUE) App::notify("Hàng đợi đang bận.");
}
Connection connection() {Guard guard;return ::link_settings;}
bool save_connection(const Connection &c,bool open_wifi,const char *setup_pin) {
    Guard guard;
    if (!view.settings_ready) {App::notify("Đang khởi động. Vui lòng đợi.");return false;}
    if (view.connection_saving) {App::notify("Đang lưu kết nối. Vui lòng đợi.");return false;}
    if (!settings_open || !settings_valid) {App::notify("Bộ nhớ cấu hình NVS chưa sẵn sàng. Chưa lưu thay đổi.");return false;}
    bool first=setup_required_locked();
    if (!first && !(admin_until && int32_t(admin_until-millis())>0)) {
        App::notify("Cần PIN/thẻ quản trị trước khi đổi kết nối.");return false;
    }
    Command cmd{};cmd.kind=Kind::Connection;
    const char *error=prepare_connection(saved_settings,c,first,open_wifi,setup_pin,cmd.settings);
    if (error) {App::notify(error);return false;}
    view.connection_saving=true;
    if (xQueueSend(commands,&cmd,0)!=pdTRUE) {
        view.connection_saving=false;App::notify("Hàng đợi đang bận, chưa lưu kết nối.");return false;
    }
    App::notify("Đang lưu cấu hình kết nối...");return true;
}
}
