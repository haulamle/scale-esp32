#include "Protocol.h"
#include <cstring>
namespace qcm {
static const cJSON *get(const cJSON *j, const char *key) { return cJSON_GetObjectItemCaseSensitive(j,key); }
static Text str(const cJSON *j) {
    if (cJSON_IsString(j)) return j->valuestring;
    if (cJSON_IsNumber(j)) return number(j->valuedouble);
    if (cJSON_IsBool(j)) return cJSON_IsTrue(j) ? "true" : "false";
    return {};
}
static Text field(const cJSON *j,const char *key) { return str(get(j,key)); }
static bool boolean(const cJSON *j) { return cJSON_IsTrue(j) || str(j)=="true"; }
static Text print(cJSON *j) {
    if (!j) return {};
    char *s=cJSON_PrintUnformatted(j); Text out=s?s:""; cJSON_free(s); cJSON_Delete(j); return out;
}
static bool parse_products(Catalog &c,const cJSON *array) {
    if (!cJSON_IsArray(array) || cJSON_GetArraySize(array)>int(MAX_PRODUCTS)) return false;
    c.products.clear(); size_t size_count=0;
    const cJSON *p;
    cJSON_ArrayForEach(p,array) {
        Product product;
        product.id=field(p,"id"); product.code=field(p,"product_code"); product.name=field(p,"product_name");
        product.stage=field(p,"stage_id"); product.stage_name=field(p,"stage_name");
        auto sizes=get(p,"sizes");
        if (!cJSON_IsArray(sizes)) return false;
        const cJSON *s;
        cJSON_ArrayForEach(s,sizes) {
            if (++size_count>MAX_SIZES) return false;
            product.sizes.push_back({field(s,"code"),field(s,"name"),field(s,"link_code"),
                field(s,"color"),field(s,"min_value"),field(s,"max_value"),boolean(get(s,"is_input"))});
        }
        c.products.push_back(std::move(product));
    }
    return true;
}
static bool parse_workers(Catalog &c,const cJSON *array) {
    if (!cJSON_IsArray(array)) return false;
    c.workers.clear();
    const cJSON *w;
    cJSON_ArrayForEach(w,array) {
        if (c.workers.size()>=MAX_CARDS) return false;
        Text card=field(w,"card_no"), name=field(w,"name");
        if (normalize(card).empty()) return false;
        c.workers.push_back({card,name,{},{}});
        const cJSON *sub;
        cJSON_ArrayForEach(sub,get(w,"sub_cards")) {
            if (c.workers.size()>=MAX_CARDS || normalize(field(sub,"card_no")).empty()) return false;
            c.workers.push_back({field(sub,"card_no"),name,card,field(sub,"size_link_code")});
        }
    }
    return true;
}
static bool parse_rules(Catalog &c,const cJSON *array) {
    if (!cJSON_IsArray(array) || cJSON_GetArraySize(array)>128) return false;
    c.rules.clear();
    const cJSON *r;
    cJSON_ArrayForEach(r,array) {
        Text name=field(r,"name");
        if (name.empty()) name=field(r,"key");
        if (name.empty()) return false;
        c.rules.push_back({name,field(r,"value")});
    }
    return true;
}
bool apply_device(Catalog &c,const cJSON *response) {
    const cJSON *d=get(response,"data");
    if (!cJSON_IsObject(d) || !cJSON_IsBool(get(d,"enabled"))) return false;
    c.enabled=boolean(get(d,"enabled"));
    c.force_size=boolean(get(d,"force_select_size"));
    c.allow_stage=boolean(get(d,"allow_select_stage"));
    c.admin_card=normalize(field(d,"device_admin_card_number"));
    c.admin_pin=field(d,"device_admin_code");
    c.zero_card=normalize(field(d,"zero_card_number"));
    return true;
}
SyncResult apply_sync(const Catalog &old,const cJSON *json,Catalog &next,bool full) {
    if (!cJSON_IsObject(json)) return SyncResult::Invalid;
    const cJSON *p=get(json,"scale_program");
    if (!p) {
        // Only an explicit empty object is the server's "no assigned program".
        if (json->child) return SyncResult::Invalid;
        next=old;next.program.clear();next.name.clear();next.status="Stopped";
        next.products.clear();next.workers.clear();next.rules.clear();return SyncResult::NoProgram;
    }
    Text id=field(p,"id"), status=field(p,"status");
    if (id.empty() || (status!="Running" && status!="Paused" && status!="Stopped" &&
        status!="DeviceToStart" && status!="DeviceToPause" && status!="DeviceToStop")) return SyncResult::Invalid;
    bool changed=id!=old.program;
    next=old;next.program=id;next.status=status;
    auto data=get(p,"data");
    if (!cJSON_IsObject(data)) return SyncResult::Invalid;
    next.name=field(data,"name");
    bool reload=boolean(get(p,"reload_required")) || full || status=="DeviceToStart";
    if (changed || reload || old.products.empty()) {
        auto products=get(data,"products");
        if (!cJSON_IsArray(products) || !cJSON_GetArraySize(products)) return SyncResult::NeedFull;
        // Running status-only responses intentionally contain products with EMPTY sizes.
        const cJSON *item;bool has_sizes=false;
        cJSON_ArrayForEach(item,products) {
            if (!cJSON_IsArray(get(item,"sizes"))) return SyncResult::Invalid;
            if (cJSON_GetArraySize(get(item,"sizes"))) has_sizes=true;
        }
        // An input-only device may legitimately have no eligible sizes in some stages.
        // A status-only response has no sizes in ANY stage and needs a full reload.
        if (!has_sizes) return SyncResult::NeedFull;
        if (!parse_products(next,products) || !parse_workers(next,get(data,"workers")) ||
            !parse_rules(next,get(data,"configuration")) || !catalog_valid(next)) return SyncResult::Invalid;
    }
    // For the same program, status-only empty arrays never overwrite cached data.
    return SyncResult::Applied;
}
Text transaction_json(const Record &r) {
    cJSON *j=cJSON_CreateObject();
    if (!j) return {};
    cJSON_AddStringToObject(j,"device_id",r.device.c_str());
    cJSON_AddStringToObject(j,"program_id",r.program.c_str());
    cJSON_AddStringToObject(j,"card_no",r.card.c_str());
    cJSON_AddStringToObject(j,"device_timestamp",r.timestamp.c_str());
    cJSON_AddStringToObject(j,"product_code",r.product.c_str());
    cJSON_AddStringToObject(j,"size_code",r.size.c_str());
    cJSON_AddStringToObject(j,"stage_id",r.stage.c_str());
    cJSON_AddBoolToObject(j,"approval_required",!r.valid);
    cJSON_AddNumberToObject(j,"weight",r.weight);
    return print(j);
}
SocketPacket socket_packet(const Text &text) {
    SocketPacket out;
    if (text.empty() || text.size()>8192) return out;
    if (text[0]=='0') {
        cJSON *j=cJSON_Parse(text.c_str()+1);
        if (!cJSON_IsObject(j)) {cJSON_Delete(j);return out;}
        const cJSON *interval=get(j,"pingInterval"), *timeout=get(j,"pingTimeout");
        if (cJSON_IsNumber(interval) && cJSON_IsNumber(timeout)) {
            double ms=interval->valuedouble+timeout->valuedouble;
            if (ms>=200 && ms<=180000) out.heartbeat_ms=unsigned(ms);
        }
        cJSON_Delete(j);out.kind=SocketKind::Open;out.reply="40/ws/iot,{}";return out;
    }
    if (text[0]=='2') { out.kind=SocketKind::Ping;out.reply="3"+text.substr(1);return out; }
    if (text=="1" || text.compare(0,10,"41/ws/iot,")==0 || text.compare(0,10,"44/ws/iot,")==0) {
        out.kind=SocketKind::Disconnect;return out;
    }
    if (text.compare(0,10,"40/ws/iot,")==0) { out.kind=SocketKind::Connected;return out; }
    if (text.compare(0,10,"42/ws/iot,")!=0) return out;
    cJSON *j=cJSON_Parse(text.c_str()+10);
    if (!cJSON_IsArray(j)) { cJSON_Delete(j);return out; }
    Text name=str(cJSON_GetArrayItem(j,0)); auto arg=cJSON_GetArrayItem(j,1);
    if (name=="sync-request" && cJSON_IsTrue(arg)) out.kind=SocketKind::Sync;
    if (name=="pause-request") {
        out.kind=SocketKind::Pause;
        int seconds=cJSON_IsNumber(get(arg,"countdown_seconds"))?get(arg,"countdown_seconds")->valueint:60;
        out.seconds=seconds>0 && seconds<=3600 ? unsigned(seconds):60;
    }
    if (name=="update-version") out.kind=SocketKind::Update;
    cJSON_Delete(j);return out;
}
Text interaction_packet(const Text &device,const Text &program) {
    cJSON *j=cJSON_CreateArray(), *arg=cJSON_CreateObject();
    if (!j || !arg) { cJSON_Delete(j);cJSON_Delete(arg);return {}; }
    cJSON_AddItemToArray(j,cJSON_CreateString("iot-interacted"));
    cJSON_AddStringToObject(arg,"device_id",device.c_str());
    cJSON_AddStringToObject(arg,"program_id",program.c_str());
    cJSON_AddItemToArray(j,arg);
    return "42/ws/iot,"+print(j);
}
}