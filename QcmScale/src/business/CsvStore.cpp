#include "CsvStore.h"
#include <cstdio>
#include <cstring>
#include <cerrno>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#include <filesystem>
#define fsync _commit
#define fileno _fileno
#define ftruncate _chsize
#else
#include <unistd.h>
#include <dirent.h>
#endif
#include <sys/stat.h>
namespace qcm {
static const char *header="id,state,device_id,program_id,card_no,scanned_card,staff,product_code,product_name,size_code,stage_id,device_timestamp,weight,action,is_input,server_id\n";
static bool durable_close(FILE *f) {
    bool ok=fflush(f)==0;
    if (ok) ok=fsync(fileno(f))==0;
    return fclose(f)==0 && ok;
}
bool CsvStore::replace(const char *name,const Text &data) {
    Text path=root+"/"+name, temporary=path+".tmp";
    FILE *f=fopen(temporary.c_str(),"wb"); if (!f) return false;
    bool written=fwrite(data.data(),1,data.size(),f)==data.size();
    bool closed=durable_close(f);
    if (!written || !closed) return false;
    // LittleFS rename atomically replaces the old file. No remove-before-rename.
#ifdef _WIN32
    return MoveFileExA(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    return rename(temporary.c_str(),path.c_str())==0;
#endif
}
bool CsvStore::load_catalog(Catalog &catalog) {
    Catalog candidate; catalog=Catalog{};
    Text path=root+"/catalog.csv";
    struct stat st{};
    if (stat(path.c_str(),&st)==0) {
        if (st.st_size>1024*1024) return healthy=false;
        FILE *f=fopen(path.c_str(),"rb"); if (!f) return healthy=false;
        Csv parser; List<Text> row; bool first=true, ended=false, valid=true;
        int ch;
        while ((ch=fgetc(f))!=EOF) {
            if (parser.feed(char(ch),row)) {
                if (ended || (first && (row.size()!=2 || row[0]!="QCM_CATALOG"))) { valid=false;break; }
                first=false;
                if (!catalog_row(candidate,row)) { valid=false;break; }
                ended=!row.empty() && row[0]=="END";
            }
            if (parser.failed()) { valid=false;break; }
        }
        bool io=ferror(f)==0;fclose(f);
        if (!io || !valid || !ended || !parser.complete() || !catalog_valid(candidate)) return healthy=false;
        catalog=std::move(candidate);
    } else if (errno!=ENOENT) return healthy=false;
    return true;
}
bool CsvStore::load(Catalog &catalog) {
    records.clear(); archived.clear();archive_number=0;healthy=true;
    if (!load_catalog(catalog)) return healthy=false;
    struct stat st{};Text path;
    path=root+"/records.csv";
    if (stat(path.c_str(),&st)!=0) return errno==ENOENT?load_archives():(healthy=false);
    if (st.st_size>8*1024*1024) return healthy=false;
    FILE *f=fopen(path.c_str(),"r+b");if (!f) return healthy=false;
    Csv parser;List<Text> row;long last_good=0;bool first=true, valid=true;
    int ch;
    while ((ch=fgetc(f))!=EOF) {
        if (parser.feed(char(ch),row)) {
            if (first) {
                first=false;
                if (row.size()!=16 || row[0]!="id" || row[1]!="state") { valid=false;break; }
            } else {
                Record record;
                if (!parse_record(row,record)) { valid=false;break; }
                size_t index=0;
                while (index<records.size() && records[index].id!=record.id) ++index;
                if (index==records.size()) {
                    if (records.size()>=MAX_RECORDS || record.delivery!=Delivery::Pending) { valid=false;break; }
                    records.push_back(std::move(record));
                } else {
                    // State events must never change the original immutable transaction.
                    Record old=records[index], compare=record;
                    compare.delivery=old.delivery;compare.server_id=old.server_id;
                    if (serialize_record(compare)!=serialize_record(old)) { valid=false;break; }
                    records[index]=std::move(record);
                }
            }
            last_good=ftell(f);
        }
        if (parser.failed()) { valid=false;break; }
    }
    bool io=ferror(f)==0;
    if (valid && io && !parser.complete()) {
        // Power loss during final append: retain every previously flushed complete row.
        valid=ftruncate(fileno(f),last_good)==0 && fflush(f)==0 && fsync(fileno(f))==0;
    }
    fclose(f);
    if (!valid || !io || (first && last_good==0)) return healthy=false;
    // A reset after request dispatch cannot prove whether the server saved it.
    for (auto &r:records) if (r.delivery==Delivery::Sending) r.delivery=Delivery::Uncertain;
    return load_archives();
}
bool CsvStore::save_catalog(const Catalog &catalog) {
    return healthy && catalog_valid(catalog) && replace("catalog.csv",catalog_csv(catalog));
}
bool CsvStore::append(const Text &line) {
    if (!healthy) return false;
    Text path=root+"/records.csv";
    FILE *f=fopen(path.c_str(),"ab");if (!f) return healthy=false;
    bool ok=true;
    if (fseek(f,0,SEEK_END)!=0) ok=false;
    if (ok && ftell(f)==0) ok=fwrite(header,1,strlen(header),f)==strlen(header);
    if (ok) ok=fwrite(line.data(),1,line.size(),f)==line.size();
    bool closed=durable_close(f);
    if (!ok || !closed) healthy=false; // Stop appending behind a possibly torn row.
    return ok && closed;
}
bool CsvStore::add(const Record &record) {
    if (!healthy || record.delivery!=Delivery::Pending || serialize_record(record).size()>16000) return false;
    if (records.size()>=MAX_RECORDS && !archive_sent()) return false;
    for (auto &r:records) if (r.id==record.id) return false;
    if (!append(serialize_record(record))) return false;
    records.push_back(record);return true;
}
bool CsvStore::transition(size_t index,Delivery state,const Text &server_id) {
    if (index>=records.size() || !healthy) return false;
    Record updated=records[index];updated.delivery=state;updated.server_id=server_id;
    Delivery from=records[index].delivery;
    bool allowed=(from==Delivery::Pending && state==Delivery::Sending) ||
        (from==Delivery::Sending && (state==Delivery::Sent || state==Delivery::Uncertain || state==Delivery::Rejected));
    if (!allowed || (state==Delivery::Sent && server_id.empty())) return false;
    if (!append(serialize_record(updated))) return false;
    records[index]=std::move(updated);return true;
}
bool CsvStore::reconcile(size_t index,bool mark_sent) {
    if (index>=records.size() || !healthy) return false;
    Record updated=records[index];
    if (updated.delivery!=Delivery::Uncertain && updated.delivery!=Delivery::Rejected) return false;
    updated.delivery=mark_sent?Delivery::Sent:Delivery::Pending;
    updated.server_id=mark_sent?"operator-confirmed":"";
    if (!append(serialize_record(updated))) return false;
    records[index]=std::move(updated);return true;
}
bool CsvStore::compact() {
    if (!healthy) return false;
    Text data=header;
    // Preserve initial pending event so replay can validate subsequent state events.
    for (auto &r:records) {
        Record initial=r;initial.delivery=Delivery::Pending;initial.server_id.clear();
        data+=serialize_record(initial);
        if (r.delivery!=Delivery::Pending) data+=serialize_record(r);
    }
    return replace("records.csv",data);
}
}
namespace qcm {
static bool add_totals(List<Totals> &totals,const Record &r) {
    for (auto &t:totals) if (t.program==r.program) {
        ++t.count;if (r.valid) {if (r.input)t.input+=r.weight;else t.output+=r.weight;}return true;
    }
    if (totals.size()>=256) return false;
    Totals t;t.program=r.program;t.count=1;
    if (r.valid) {if (r.input)t.input=r.weight;else t.output=r.weight;}
    totals.push_back(std::move(t));return true;
}
bool CsvStore::load_archives() {
    List<Text> names;bool pruned=false;
#ifdef _WIN32
    for (auto &entry:std::filesystem::directory_iterator(root.c_str())) {
        std::string name=entry.path().filename().string();
        if (name.rfind("archive-",0)==0 && name.size()==18 && name.substr(14)==".csv") names.emplace_back(name.c_str());
    }
#else
    DIR *directory=opendir(root.c_str());if (!directory) return healthy=false;
    struct dirent *entry;
    while ((entry=readdir(directory))) {
        Text name=entry->d_name;
        if (name.compare(0,8,"archive-")==0 && name.size()==18 && name.substr(14)==".csv") names.push_back(name);
    }
    closedir(directory);
#endif
    for (auto &name:names) {
        unsigned index=strtoul(name.c_str()+8,nullptr,10);
        if (index>archive_number) archive_number=index;
        FILE *f=fopen((root+"/"+name).c_str(),"rb");if (!f) return healthy=false;
        Csv parser;List<Text> row;bool first=true,valid=true;int ch;
        while ((ch=fgetc(f))!=EOF) {
            if (parser.feed(char(ch),row)) {
                if (first) {
                    first=false;
                    if (row.size()!=16 || row[0]!="id") {valid=false;break;}
                } else {
                    Record r;
                    if (!parse_record(row,r) || r.delivery!=Delivery::Sent || !add_totals(archived,r)) {valid=false;break;}
                    for (auto it=records.begin();it!=records.end();++it) if (it->id==r.id) {
                        if (serialize_record(*it)!=serialize_record(r)) {valid=false;break;}
                        records.erase(it);pruned=true;break;
                    }
                }
            }
            if (parser.failed() || !valid) {valid=false;break;}
        }
        bool io=ferror(f)==0;fclose(f);
        if (!valid || !io || first || !parser.complete()) return healthy=false;
    }
    return pruned?compact():true;
}
bool CsvStore::archive_sent() {
    if (!healthy) return false;
    List<Record> moved;List<Record> retained;
    for (auto &r:records) {
        if (r.delivery==Delivery::Sent && moved.size()<500) moved.push_back(r);
        else retained.push_back(r);
    }
    if (moved.empty() || archive_number>=999999) return false;
    List<Totals> totals=archived;
    Text data=header;
    for (auto &r:moved) {if (!add_totals(totals,r)) return false;data+=serialize_record(r);}
    char name[32];snprintf(name,sizeof(name),"archive-%06u.csv",archive_number+1);
    if (!replace(name,data)) return false;
    ++archive_number;
    records=std::move(retained);archived=std::move(totals);
    if (!compact()) return healthy=false;
    return true;
}
}