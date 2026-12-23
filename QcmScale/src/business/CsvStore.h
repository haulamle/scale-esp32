#pragma once
#include "Domain.h"
namespace qcm {
struct Totals {Text program;size_t count=0;double input=0, output=0;};
class CsvStore {
    Text root;
    bool healthy = true;
    bool replace(const char*, const Text&);
    bool append(const Text&);
    bool archive_sent();
    bool load_archives();
    unsigned archive_number=0;
public:
    List<Record> records;
    List<Totals> archived;
    explicit CsvStore(const char *base) : root(base) {}
    bool load(Catalog&);
    bool load_catalog(Catalog&);
    bool save_catalog(const Catalog&);
    bool add(const Record&);
    bool transition(size_t, Delivery, const Text &server_id = {});
    bool reconcile(size_t, bool mark_sent); // Explicit operator decision, never automatic.
    bool compact();
    bool ready() const { return healthy; }
};
}