#include "Domain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cfloat>
namespace qcm {
Text normalize(const Text &s) {
    Text out;
    for (char c : s) if (c >= '0' && c <= '9') out += c;
    size_t start = out.find_first_not_of('0');
    return start == Text::npos ? Text() : out.substr(start);
}
Text number(double value) { char b[48]; snprintf(b, sizeof(b), "%.17g", value); return b; }
static bool numeric(const Text &s, double &v) {
    if (s.empty()) return false;
    Text text = s;
    size_t comma = text.find(',');
    if (comma != Text::npos) text[comma] = '.';
    char *end;
    v = strtod(text.c_str(), &end);
    if (end == text.c_str()) {
        if (text.find_first_not_of(" \t\r\n")==Text::npos) {v=0;return true;}
        return false;
    }
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
    return !*end && std::isfinite(v);
}
static Text rule(const Catalog &c, const char *name) {
    for (auto &r : c.rules) if (r.name == name) return r.value;
    return {};
}
static bool flag(Text v) {
    for (char &c : v) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return v == "true";
}
static double value(const Catalog &c, const char *key) {
    double n; return numeric(rule(c, key), n) ? n : 0;
}
static double tolerance(double w, double old, double error) {
    return error + DBL_EPSILON * std::max({1.0, fabs(w), fabs(old), fabs(error)});
}
void Validator::reset() { previous.clear(); legacy_set = false; legacy_card.clear(); }
Verdict Validator::check(const Catalog &c, const Size &s, const Text &card, double weight, uint64_t now) {
    double lo, hi;
    bool range = !flag(rule(c, "VALIDATE_WEIGHT_RANGE")) || !numeric(s.min, lo) ||
        !numeric(s.max, hi) || (weight >= std::min(lo, hi) && weight <= std::max(lo, hi));
    const double error = value(c, "ALLOWABLE_ERROR"), window = value(c, "FRAUD_TIME_WINDOW_MINUTES");
    bool fraud = true;
    if (window <= 0) {
        if (legacy_set)
            fraud = (flag(rule(c, "ACCEPT_DIFFERENCE_RFID")) && card != legacy_card) ||
                fabs(weight - legacy_weight) > tolerance(weight, legacy_weight, error);
        legacy_set = true; legacy_weight = weight; legacy_card = card;
    } else {
        auto found = std::find_if(previous.begin(), previous.end(), [&](const Previous &p) { return p.card == card; });
        if (found != previous.end())
            fraud = !(fabs(weight - found->weight) <= tolerance(weight, found->weight, error) &&
                (now>=found->ms?double(now-found->ms):-double(found->ms-now)) < window * 60000.0);
        if (fraud && range) {
            if (found != previous.end()) *found = {card, weight, now};
            else if (previous.size() < MAX_CARDS) previous.push_back({card, weight, now});
            else return {false, "Bộ nhớ kiểm tra thẻ đã đầy. Cần duyệt bản ghi."};
        }
    }
    Text message = range ? rule(c, "WEIGHT_ERROR_MESSAGE") : rule(c, "WEIGHT_RANGE_ERROR_MESSAGE");
    return {range && fraud, range && fraud ? Text("Đã ghi nhận lần cân") :
        !message.empty() ? message : !range ? Text("Cân ngoài dải size, cần duyệt") : Text("Nghi trùng lần cân, cần duyệt")};
}
void Validator::remember(const Catalog &c, const Record &r, uint64_t now) {
    if (value(c, "FRAUD_TIME_WINDOW_MINUTES") <= 0) {
        legacy_set = true; legacy_weight = r.weight; legacy_card = r.card;
    } else if (r.valid) {
        auto it = std::find_if(previous.begin(), previous.end(), [&](const Previous &p) { return p.card == r.card; });
        if (it != previous.end()) *it = {r.card, r.weight, now};
        else if (previous.size() < MAX_CARDS) previous.push_back({r.card, r.weight, now});
    }
}
Resolved resolve(const Catalog &c, const Text &raw, int product, int size) {
    Resolved out;
    Text card = normalize(raw);
    if (card.empty()) { out.error = "Mã thẻ không hợp lệ"; return out; }
    for (size_t i = 0; i < c.workers.size(); ++i) {
        const Worker &w = c.workers[i];
        if (normalize(w.card) != card) continue;
        if (out.worker != -1) { out.error = "Mã thẻ bị trùng trong danh sách"; return out; }
        out.worker = int(i);
    }
    if (out.worker < 0) { out.error = "Không tìm thấy nhân viên/thẻ"; return out; }
    Worker const *worker = &c.workers[out.worker];
    if (!worker->parent.empty()) {
        if (worker->link.empty()) { out.error = "Thẻ phụ chưa có size_link_code"; return out; }
        Text parent = normalize(worker->parent);
        int parent_index = -1;
        for (size_t i = 0; i < c.workers.size(); ++i)
            if (normalize(c.workers[i].card) == parent && c.workers[i].parent.empty()) parent_index = int(i);
        if (parent_index < 0) { out.error = "Không tìm thấy thẻ chính"; return out; }
        for (size_t p = 0; p < c.products.size(); ++p)
            for (size_t s = 0; s < c.products[p].sizes.size(); ++s)
                if (c.products[p].sizes[s].link == worker->link) {
                    if (out.product >= 0) { out.error = "size_link_code trùng nhiều công đoạn. Kiểm tra web."; return out; }
                    out.product = int(p); out.size = int(s);
                }
        out.worker = parent_index;
        if (out.product < 0) out.error = "Không tìm thấy size của thẻ phụ";
    } else {
        out.product = product; out.size = size;
        if (product < 0 || size < 0 || size_t(product) >= c.products.size() ||
            size_t(size) >= c.products[product].sizes.size()) out.error = "Hãy chọn sản phẩm/công đoạn và size";
    }
    return out;
}
const char *delivery_name(Delivery d) {
    switch (d) { case Delivery::Pending: return "pending"; case Delivery::Sending: return "sending";
        case Delivery::Sent: return "sent"; case Delivery::Uncertain: return "uncertain";
        case Delivery::Rejected: return "rejected"; }
    return "uncertain";
}
bool delivery_parse(const Text &s, Delivery &d) {
    for (auto v : {Delivery::Pending, Delivery::Sending, Delivery::Sent, Delivery::Uncertain, Delivery::Rejected})
        if (s == delivery_name(v)) { d = v; return true; }
    return false;
}
bool Rdm6300::feed(uint8_t b, uint32_t ms, Text &card) {
    if (b == 2) { receiving = true; length = 0; trailer = 0; start = ms; return false; }
    if (!receiving) return false;
    if (uint32_t(ms - start) > 250) { receiving = false; return false; }
    if (b != 3) {
        if (length == sizeof(frame)) {
            if (trailer==0 && b==13) {trailer=1;return false;}
            if (trailer==1 && b==10) {trailer=2;return false;}
            receiving=false;return false;
        }
        if (length == sizeof(frame) || !((b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') ||
            (b >= 'A' && b <= 'F'))) { receiving = false; return false; }
        frame[length++] = char(b); return false;
    }
    receiving = false;
    if (length != 12 || trailer==1) return false;
    auto hex = [](char x) { return x <= '9' ? x - '0' : (x | 32) - 'a' + 10; };
    uint8_t bytes[6], checksum = 0;
    for (int i = 0; i < 6; ++i) bytes[i] = uint8_t(hex(frame[2*i]) * 16 + hex(frame[2*i+1]));
    for (int i = 0; i < 5; ++i) checksum ^= bytes[i];
    if (checksum != bytes[5]) return false;
    uint32_t tag = (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 8) | bytes[4];
    char text[16]; snprintf(text, sizeof(text), "%lu", (unsigned long)tag);
    Text result = text;
    if (result == last_card && uint32_t(ms - last_seen) <= 1200) { last_seen = ms; return false; }
    last_card = result; last_seen = ms; card = result;
    return !normalize(card).empty();
}
Text csv_row(const List<Text> &fields) {
    Text out;
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i) out += ',';
        out += '"';
        for (char c : fields[i]) { if (c == '"') out += '"'; out += c; }
        out += '"';
    }
    out += '\n'; return out;
}
bool Csv::feed(char b, List<Text> &row) {
    if (bad) return false;
    if (++bytes > 16384 || b == '\0') { bad = true; return false; }
    if (cr) { cr = false; if (b == '\n') { bytes = 0; return false; } }
    if (quoted) {
        if (b == '"') { quoted = false; after_quote = true; }
        else field += b;
        return false;
    }
    if (after_quote && b == '"') { field += b; quoted = true; after_quote = false; return false; }
    if (b == ',' || b == '\n' || b == '\r') {
        if (fields.size() >= 32) { bad = true; return false; }
        fields.push_back(field); field.clear(); after_quote = false; started = b == ',';
        if (b == ',') return false;
        row.swap(fields); fields.clear(); bytes = 0; cr = b == '\r'; return true;
    }
    if (after_quote || b == '"' || (unsigned char)b < 0x20) {
        if (b == '"' && field.empty() && !after_quote) { quoted = true; started = true; return false; }
        bad = true; return false;
    }
    started = true; field += b; return false;
}
Text serialize_record(const Record &r) {
    return csv_row({r.id, delivery_name(r.delivery), r.device, r.program, r.card, r.scanned, r.staff,
        r.product, r.product_name, r.size, r.stage, r.timestamp, number(r.weight),
        r.valid ? "true" : "false", r.input ? "true" : "false", r.server_id});
}
bool parse_record(const List<Text> &f, Record &r) {
    if (f.size() != 16 || f[0].empty() || f[0] == "id" || !delivery_parse(f[1], r.delivery) ||
        !numeric(f[12], r.weight) || r.weight <= 0) return false;
    r.id=f[0]; r.device=f[2]; r.program=f[3]; r.card=f[4]; r.scanned=f[5]; r.staff=f[6];
    r.product=f[7]; r.product_name=f[8]; r.size=f[9]; r.stage=f[10]; r.timestamp=f[11];
    r.valid=f[13]=="true"; r.input=f[14]=="true"; r.server_id=f[15];
    return !r.device.empty() && !r.program.empty() && !r.card.empty() && !r.product.empty() &&
        !r.size.empty() && !r.stage.empty() && !r.timestamp.empty();
}
Text catalog_csv(const Catalog &c) {
    Text out = csv_row({"QCM_CATALOG","1"});
    out += csv_row({"program",c.program,c.name,c.status});
    out += csv_row({"device",c.enabled?"true":"false",c.force_size?"true":"false",
        c.allow_stage?"true":"false",c.admin_card,c.admin_pin,c.zero_card});
    for (auto &p : c.products) {
        out += csv_row({"product",p.id,p.code,p.name,p.stage,p.stage_name});
        for (auto &s : p.sizes) out += csv_row({"size",p.code,p.stage,s.code,s.name,s.link,s.color,
            s.min,s.max,s.input?"true":"false"});
    }
    for (auto &w : c.workers) out += csv_row({"worker",w.card,w.name,w.parent,w.link});
    for (auto &r : c.rules) out += csv_row({"rule",r.name,r.value});
    out += csv_row({"END",number(double(c.products.size())),number(double(c.workers.size())),number(double(c.rules.size()))});
    return out;
}
bool catalog_row(Catalog &c, const List<Text> &f) {
    if (f.empty()) return false;
    if (f[0]=="QCM_CATALOG") return f.size()==2 && f[1]=="1";
    if (f[0]=="program" && f.size()==4) { c.program=f[1];c.name=f[2];c.status=f[3]; return true; }
    if (f[0]=="device" && f.size()==7) {
        c.enabled=f[1]=="true";c.force_size=f[2]=="true";c.allow_stage=f[3]=="true";
        c.admin_card=f[4];c.admin_pin=f[5];c.zero_card=f[6];return true;
    }
    if (f[0]=="product" && f.size()==6 && c.products.size()<MAX_PRODUCTS) {
        c.products.push_back({f[1],f[2],f[3],f[4],f[5],{}});return true;
    }
    if (f[0]=="size" && f.size()==10) {
        size_t count=0; for (auto &p:c.products) count+=p.sizes.size();
        if (count>=MAX_SIZES) return false;
        for (auto &p:c.products) if (p.code==f[1] && p.stage==f[2]) {
            p.sizes.push_back({f[3],f[4],f[5],f[6],f[7],f[8],f[9]=="true"}); return true;
        }
    }
    if (f[0]=="worker" && f.size()==5 && c.workers.size()<MAX_CARDS) {
        c.workers.push_back({f[1],f[2],f[3],f[4]});return true;
    }
    if (f[0]=="rule" && f.size()==3 && c.rules.size()<128) { c.rules.push_back({f[1],f[2]});return true; }
    if (f[0]=="END" && f.size()==4) return f[1]==number(double(c.products.size())) &&
        f[2]==number(double(c.workers.size())) && f[3]==number(double(c.rules.size()));
    return false;
}
bool catalog_valid(const Catalog &c) {
    if (c.admin_card.size()>32 || c.zero_card.size()>32 || c.admin_pin.size()>32) return false;
    if (c.program.empty()) return c.products.empty() && c.workers.empty();
    if (c.program.size()>96 || c.name.size()>256 || c.rules.size()>128) return false;
    for (auto &w:c.workers)
        if (normalize(w.card).empty() || w.card.size()>32 || w.parent.size()>32 ||
            w.name.size()>256 || w.link.size()>128) return false;
    for (auto &r:c.rules) if (r.name.empty() || r.name.size()>96 || r.value.size()>512) return false;
    if (c.products.empty() || c.products.size()>MAX_PRODUCTS || c.workers.size()>MAX_CARDS) return false;
    size_t sizes=0;
    for (size_t i=0;i<c.products.size();++i) {
        auto &p=c.products[i]; if (p.code.empty() || p.stage.empty() || p.code.size()>96 ||
            p.stage.size()>96 || p.id.size()>96 || p.name.size()>256 || p.stage_name.size()>256) return false;
        for (size_t j=0;j<i;++j) if (c.products[j].code==p.code && c.products[j].stage==p.stage) return false;
        sizes+=p.sizes.size();
        for (size_t s=0;s<p.sizes.size();++s) {
            auto &size=p.sizes[s];
            if (size.code.empty() || size.code.size()>96 || size.name.size()>256 || size.link.size()>128 ||
                size.color.size()>32 || size.min.size()>32 || size.max.size()>32) return false;
            for (size_t t=0;t<s;++t) if (p.sizes[t].code==p.sizes[s].code) return false;
        }
    }
    return sizes>0 && sizes<=MAX_SIZES;
}
}