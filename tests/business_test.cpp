#include "../QcmScale/src/business/Domain.h"
#include "../QcmScale/src/business/Protocol.h"
#include "../QcmScale/src/business/CsvStore.h"
#include "../QcmScale/src/business/ConnectionSettings.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace qcm;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) {fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::abort();}} while(0)
static List<List<Text>> rows(const Text &data) {
    Csv parser;List<Text> row;List<List<Text>> result;
    for (char c:data) if (parser.feed(c,row)) result.push_back(row);
    CHECK(parser.complete());CHECK(!parser.failed());return result;
}
static void connection_tests() {
    ConnectionSettings old,next,restored;
    strcpy(old.connection.url,"https://connect-dev.qcm.com.vn");
    Business::Connection input=old.connection;
    strcpy(input.ssid,"QCM-WIFI");strcpy(input.password,"example-pass");strcpy(input.key,"test-device-key");
    CHECK(prepare_connection(old,input,true,false,"123456",next)==nullptr);
    CHECK(!strcmp(next.pin,"123456") && !strcmp(next.connection.key,"test-device-key"));
    CHECK(decode_settings(&next,sizeof(next),restored));CHECK(!memcmp(&next,&restored,sizeof(next)));
    CHECK(!decode_settings(&next,sizeof(next)-1,restored));
    auto broken=next;broken.version=0;CHECK(!decode_settings(&broken,sizeof(broken),restored));
    broken=next;memset(broken.connection.ssid,'x',sizeof(broken.connection.ssid));
    CHECK(!decode_settings(&broken,sizeof(broken),restored));
    broken=next;memset(broken.pin,'1',sizeof(broken.pin));CHECK(!decode_settings(&broken,sizeof(broken),restored));
    broken=next;strcpy(broken.pin,"123");CHECK(!decode_settings(&broken,sizeof(broken),restored));
    CHECK(prepare_connection(old,input,true,false,"12345",restored)!=nullptr);
    CHECK(prepare_connection(old,input,true,false,"12345x",restored)!=nullptr);
    CHECK(prepare_connection(old,input,true,false,nullptr,restored)!=nullptr);
    input.password[0]=0;input.key[0]=0;
    CHECK(prepare_connection(next,input,false,false,nullptr,restored)==nullptr);
    CHECK(!strcmp(restored.connection.password,"example-pass") && !strcmp(restored.connection.key,"test-device-key"));
    CHECK(!strcmp(restored.pin,"123456"));
    CHECK(prepare_connection(next,input,false,true,nullptr,restored)==nullptr);CHECK(!restored.connection.password[0]);
    auto open=restored;
    CHECK(prepare_connection(open,input,false,true,nullptr,restored)==nullptr);
    CHECK(prepare_connection(open,input,false,false,nullptr,restored)!=nullptr);
    strcpy(input.url,"https://other.example.com");CHECK(prepare_connection(next,input,false,false,nullptr,restored)!=nullptr);
    strcpy(input.key,"new-key");CHECK(prepare_connection(next,input,false,false,nullptr,restored)==nullptr);
    const char *bad_urls[]={"http://host","https://","https:///api","https://host user","https://user@host","https://host?key=x","https://host#x"};
    for (auto url:bad_urls) {strcpy(input.url,url);CHECK(prepare_connection(next,input,false,false,nullptr,restored)!=nullptr);}
    strcpy(input.url,next.connection.url);strcpy(input.password,"short");CHECK(prepare_connection(next,input,false,false,nullptr,restored)!=nullptr);
    memset(input.password,'a',64);input.password[64]=0;CHECK(prepare_connection(next,input,false,false,nullptr,restored)==nullptr);
    input.password[0]='z';CHECK(prepare_connection(next,input,false,false,nullptr,restored)!=nullptr);
    input.ssid[0]=0;CHECK(prepare_connection(next,input,false,false,nullptr,restored)!=nullptr);
    input=old.connection;CHECK(prepare_connection(old,input,true,true,"123456",restored)!=nullptr);
    // Failed validation never overwrites the caller's last known good record.
    CHECK(!strcmp(restored.connection.key,"new-key"));
}
static Catalog sample() {
    Catalog c;c.program="program-1";c.name="Cá, tươi \"A\"\nCa sáng";c.status="Running";c.enabled=true;
    c.products.push_back({"1","CA","Cá","stage-1","Cắt",{{"L","Lớn","link-l","#008800","0,9","1,2",false}}});
    c.workers.push_back({"000123","Nguyễn A","",""});
    c.workers.push_back({"000456","Nguyễn A","000123","link-l"});
    c.rules.push_back({"ALLOWABLE_ERROR","0.03"});return c;
}
static Record record(const char *id="local-1") {
    Record r;r.id=id;r.device="ESP001";r.program="program-1";r.card="123";r.scanned="456";
    r.staff="Nguyễn, \"A\"\nB";r.product="CA";r.product_name="Cá tươi";r.size="L";r.stage="stage-1";
    r.timestamp="2026-12-22T04:00:00.123Z";r.weight=1.03;r.valid=true;return r;
}
static void validation_oracle(const char *file) {
    std::ifstream f(file);std::string text((std::istreambuf_iterator<char>(f)),{});
    cJSON *j=cJSON_Parse(text.c_str());CHECK(cJSON_IsArray(j));
    const cJSON *scenario;
    cJSON_ArrayForEach(scenario,j) {
        Catalog c;const cJSON *r;
        cJSON_ArrayForEach(r,cJSON_GetObjectItem(scenario,"rules"))
            c.rules.push_back({cJSON_GetObjectItem(r,"name")->valuestring,cJSON_GetObjectItem(r,"value")->valuestring});
        Validator v;
        cJSON_ArrayForEach(r,cJSON_GetObjectItem(scenario,"rows")) {
            Size s;s.min=cJSON_GetObjectItem(r,"min")->valuestring;s.max=cJSON_GetObjectItem(r,"max")->valuestring;
            auto verdict=v.check(c,s,cJSON_GetObjectItem(r,"card")->valuestring,cJSON_GetObjectItem(r,"weight")->valuedouble,
                uint64_t(cJSON_GetObjectItem(r,"now")->valuedouble));
            CHECK(verdict.valid==bool(cJSON_IsTrue(cJSON_GetObjectItem(r,"valid"))));
        }
    }
    cJSON_Delete(j);
}
int main(int argc,char **argv) {
    connection_tests();
    if (argc==2 && strcmp(argv[1],"--socket-loop")==0) {
        std::string line;
        while (std::getline(std::cin,line)) {
            auto p=socket_packet(line.c_str());
            if (p.kind==SocketKind::Connected) p.reply=interaction_packet("TEST-ESP","TEST-PROGRAM");
            cJSON *j=cJSON_CreateObject();
            cJSON_AddNumberToObject(j,"kind",int(p.kind));cJSON_AddNumberToObject(j,"seconds",p.seconds);
            cJSON_AddStringToObject(j,"reply",p.reply.c_str());
            char *text=cJSON_PrintUnformatted(j);puts(text);fflush(stdout);cJSON_free(text);cJSON_Delete(j);
        }
        return 0;
    }
    CHECK(argc==3);
    validation_oracle(argv[1]);
    auto c=sample();
    CHECK(normalize("00 0123x")=="123");CHECK(normalize("000").empty());
    auto resolved=resolve(c,"000456",-1,-1);
    CHECK(resolved.error.empty() && resolved.worker==0 && resolved.product==0 && resolved.size==0);
    CHECK(resolve(c,"123",0,0).error.empty());CHECK(!resolve(c,"123",0,-1).error.empty());
    auto duplicate=c;duplicate.products.push_back(c.products[0]);
    CHECK(!resolve(duplicate,"456",0,0).error.empty());
    CHECK(!resolve(c,"999",0,0).error.empty());
    Text encoded=catalog_csv(c);auto lines=rows(encoded);Catalog restored;
    for (auto &line:lines) CHECK(catalog_row(restored,line));
    CHECK(catalog_valid(restored));CHECK(catalog_csv(restored)==encoded);
    auto r=record();auto rr=rows(serialize_record(r));Record decoded;
    CHECK(rr.size()==1 && parse_record(rr[0],decoded));CHECK(serialize_record(decoded)==serialize_record(r));
    Csv broken;List<Text> row;for (char ch:Text("\"a\"oops\n")) broken.feed(ch,row);
    CHECK(broken.failed());
    Rdm6300 parser;Text tag;bool got=false;uint32_t ms=100;
    for (uint8_t b:Text("\x02""010012345652\x03")) if(parser.feed(b,ms++,tag))got=true;
    CHECK(!got); // Correct XOR checksum is 71.
    auto feed=[&](uint32_t start,const char *frame) {
        bool ok=false;for(const unsigned char *b=(const unsigned char*)frame;*b;++b)if(parser.feed(*b,start++,tag))ok=true;
        return ok;
    };
    CHECK(feed(1000,"\x02""010012345671\x03"));CHECK(tag=="1193046");
    CHECK(!feed(1100,"\x02""010012345671\x03"));CHECK(feed(2500,"\x02""010012345671\x03"));
    CHECK(!feed(3000,"\x02""010012345670\x03"));
    CHECK(feed(5000,"\x02""010012345671\r\n\x03"));
    CHECK(!feed(7000,"\x02""010012345671\n\x03"));
    CHECK(socket_packet("0{\"sid\":\"a\"}").reply=="40/ws/iot,{}");
    CHECK(socket_packet("2probe").reply=="3probe");
    CHECK(socket_packet("40/ws/iot,{\"sid\":\"x\"}").kind==SocketKind::Connected);
    CHECK(socket_packet("42/ws/iot,[\"sync-request\",true]").kind==SocketKind::Sync);
    CHECK(socket_packet("42/ws/iot,[\"pause-request\",{\"countdown_seconds\":15}]").seconds==15);
    CHECK(socket_packet("42/ws/iot,[\"sync-request\",false]").kind==SocketKind::Ignore);
    CHECK(socket_packet("42/wrong,[\"sync-request\",true]").kind==SocketKind::Ignore);
    CHECK(socket_packet("42/ws/iot,[malformed").kind==SocketKind::Ignore);
    CHECK(interaction_packet("ESP001","p").find("iot-interacted")!=Text::npos);
    const char *partial=R"({"scale_program":{"id":"program-1","status":"Running","data":{"name":"Ca mới","products":[{"product_code":"CA","stage_id":"stage-1","sizes":[]}],"workers":[],"configuration":[]}}})";
    cJSON *json=cJSON_Parse(partial);Catalog next;
    CHECK(apply_sync(c,json,next,false)==SyncResult::Applied);
    CHECK(next.workers.size()==2 && next.products[0].sizes.size()==1);
    auto other=c;other.program="old";
    CHECK(apply_sync(other,json,next,false)==SyncResult::NeedFull);
    CHECK(apply_sync(c,json,next,true)==SyncResult::NeedFull);cJSON_Delete(json);
    json=cJSON_Parse("{}");CHECK(apply_sync(c,json,next,false)==SyncResult::NoProgram && next.products.empty());cJSON_Delete(json);
    json=cJSON_Parse("{\"statusCode\":401}");CHECK(apply_sync(c,json,next,false)==SyncResult::Invalid);cJSON_Delete(json);
    const char *full=R"({"scale_program":{"id":"program-2","status":"DeviceToStart","reload_required":true,"data":{"name":"Ca mới","products":[{"id":2,"product_code":"CA","product_name":"Cá","stage_id":"stage-2","stage_name":"Cắt","sizes":[{"code":"L","name":"Lớn","link_code":"link-l","min_value":"0,9","max_value":"1,2","is_input":true}]}],"workers":[{"card_no":"000123","name":"Nguyễn A","sub_cards":[{"card_no":"000456","size_link_code":"link-l"}]}],"configuration":[{"name":"ALLOWABLE_ERROR","value":"0.03"},{"name":"VALIDATE_WEIGHT_RANGE","value":"true"}]}}})";
    json=cJSON_Parse(full);CHECK(apply_sync(c,json,next,true)==SyncResult::Applied);cJSON_Delete(json);
    CHECK(next.program=="program-2" && next.products[0].sizes[0].input && next.workers.size()==2);
    json=cJSON_Parse(full);
    cJSON *stage_list=cJSON_GetObjectItem(cJSON_GetObjectItem(cJSON_GetObjectItem(json,"scale_program"),"data"),"products");
    cJSON_AddItemToArray(stage_list,cJSON_Parse(R"({"id":3,"product_code":"CA","product_name":"Cá","stage_id":"output-only","stage_name":"Đóng gói","sizes":[]})"));
    CHECK(apply_sync(c,json,next,true)==SyncResult::Applied);cJSON_Delete(json);
    CHECK(next.products.size()==2 && next.products[1].sizes.empty() && catalog_valid(next));
    CHECK(resolve(next,"456",-1,-1).worker==0);
    json=cJSON_Parse(R"({"data":{"enabled":true,"force_select_size":true,"allow_select_stage":false,"device_admin_card_number":"00099","device_admin_code":"123456","zero_card_number":"00088"}})");
    CHECK(apply_device(next,json));cJSON_Delete(json);
    CHECK(next.enabled && next.force_size && !next.allow_stage && next.admin_card=="99" && next.zero_card=="88");
    json=cJSON_Parse(transaction_json(r).c_str());CHECK(json);
    CHECK(strcmp(cJSON_GetObjectItem(json,"card_no")->valuestring,"123")==0);
    CHECK(strcmp(cJSON_GetObjectItem(json,"stage_id")->valuestring,"stage-1")==0);
    CHECK(cJSON_IsFalse(cJSON_GetObjectItem(json,"approval_required")));cJSON_Delete(json);
    auto oversized=c;oversized.workers[0].name=Text(257,'a');CHECK(!catalog_valid(oversized));
    std::filesystem::path dir=argv[2];std::filesystem::create_directories(dir);
    CsvStore store(dir.string().c_str());Catalog boot;
    CHECK(store.load(boot));CHECK(store.save_catalog(c));CHECK(store.add(r));
    CHECK(!store.add(r));CHECK(store.add(record("local-2")));
    CHECK(store.transition(0,Delivery::Sending));CHECK(store.transition(0,Delivery::Sent,"server-1"));
    CHECK(!store.transition(1,Delivery::Sent,"server-2"));
    CsvStore restart(dir.string().c_str());CHECK(restart.load(boot));CHECK(restart.records.size()==2);
    CHECK(restart.records[0].delivery==Delivery::Sent && restart.records[1].delivery==Delivery::Pending);
    CHECK(catalog_csv(boot)==catalog_csv(c));
    CHECK(restart.transition(1,Delivery::Sending));
    CsvStore crash(dir.string().c_str());CHECK(crash.load(boot));
    CHECK(crash.records[1].delivery==Delivery::Uncertain);
    CHECK(crash.reconcile(1,false));CHECK(crash.transition(1,Delivery::Sending));
    CHECK(crash.transition(1,Delivery::Uncertain));CHECK(crash.reconcile(1,true));
    CHECK(crash.compact());
    {std::ofstream f(dir/"records.csv",std::ios::app|std::ios::binary);f<<"\"torn\",\"pending";}
    CsvStore torn(dir.string().c_str());CHECK(torn.load(boot));CHECK(torn.records.size()==2);
    CHECK(torn.records[0].delivery==Delivery::Sent && torn.records[1].delivery==Delivery::Sent);
    CHECK(torn.add(record("local-3")));
    CsvStore after(dir.string().c_str());CHECK(after.load(boot));CHECK(after.records.size()==3);
    CHECK(after.records[2].delivery==Delivery::Pending);
    c.name="Chương trình đã cập nhật";CHECK(after.save_catalog(c));
    CsvStore again(dir.string().c_str());CHECK(again.load(boot));CHECK(boot.name==c.name);
    {std::ofstream f(dir/"records.csv",std::ios::app|std::ios::binary);f<<"bad,row\n";}
    CsvStore corrupt(dir.string().c_str());CHECK(!corrupt.load(boot));CHECK(!corrupt.add(record("local-4")));
    auto archive_dir=dir/"rollover";std::filesystem::create_directories(archive_dir);
    CsvStore rollover(archive_dir.string().c_str());CHECK(rollover.load(boot));
    CHECK(rollover.save_catalog(sample()));
    for (size_t i=0;i<MAX_RECORDS;++i) {
        Record item=record(("row-"+number(double(i))).c_str());
        item.delivery=i%10==0?Delivery::Pending:Delivery::Sent;
        if (item.delivery==Delivery::Sent)item.server_id="server";
        rollover.records.push_back(std::move(item));
    }
    CHECK(rollover.compact());
    std::ifstream before_file(archive_dir/"records.csv",std::ios::binary);
    std::string before((std::istreambuf_iterator<char>(before_file)),{});
    before_file.close();
    CHECK(rollover.add(record("new-row")));CHECK(rollover.records.size()==1501);
    CHECK(rollover.archived.size()==1 && rollover.archived[0].count==500);
    CsvStore archived(archive_dir.string().c_str());CHECK(archived.load(boot));CHECK(archived.records.size()==1501);
    CHECK(archived.archived[0].count+archived.records.size()==2001);
    size_t pending=0;for(auto &item:archived.records)if(item.delivery==Delivery::Pending)++pending;
    CHECK(pending==201);
    // Simulate reset after archive rename, before pruning the original active journal.
    {std::ofstream old(archive_dir/"records.csv",std::ios::binary);old.write(before.data(),before.size());}
    CsvStore cut(archive_dir.string().c_str());CHECK(cut.load(boot));CHECK(cut.records.size()==1500);
    CHECK(cut.archived[0].count+cut.records.size()==2000);
    CHECK(cut.add(record("after-reset")));
    CsvStore cut_again(archive_dir.string().c_str());CHECK(cut_again.load(boot));
    CHECK(cut_again.records.size()==1501 && cut_again.archived[0].count==500);
    printf("PASS: %d checks: Pi validation parity, RFID, CSV, protocol, offline replay and crash recovery.\n",checks);
}