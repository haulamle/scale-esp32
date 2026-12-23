#pragma once
#include <string>
#include <vector>
#include <cstdlib>
#include <cstdint>
#include <limits>
#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif
namespace qcm {
template<class T> struct Alloc {
    using value_type = T;
    Alloc() = default;
    template<class U> Alloc(const Alloc<U>&) {}
    T *allocate(size_t n) {
        if (n > SIZE_MAX / sizeof(T)) std::abort();
#ifdef ARDUINO
        void *p = heap_caps_malloc(n * sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        void *p = std::malloc(n * sizeof(T));
#endif
        if (!p) std::abort(); // Never acknowledge a record that was not stored.
        return static_cast<T*>(p);
    }
    void deallocate(T *p, size_t) { std::free(p); }
};
template<class T, class U> bool operator==(const Alloc<T>&, const Alloc<U>&) { return true; }
template<class T, class U> bool operator!=(const Alloc<T>&, const Alloc<U>&) { return false; }
using Text = std::basic_string<char, std::char_traits<char>, Alloc<char>>;
template<class T> using List = std::vector<T, Alloc<T>>;
constexpr size_t MAX_PRODUCTS = 64, MAX_SIZES = 512, MAX_CARDS = 1024, MAX_RECORDS = 2000;
struct Size {
    Text code, name, link, color, min, max;
    bool input = false;
};
struct Product {
    Text id, code, name, stage, stage_name;
    List<Size> sizes;
};
struct Worker { Text card, name, parent, link; };
struct Rule { Text name, value; };
struct Catalog {
    Text program, name, status, admin_card, admin_pin, zero_card;
    bool enabled = false, force_size = false, allow_stage = true;
    List<Product> products;
    List<Worker> workers;
    List<Rule> rules;
};
enum class Delivery { Pending, Sending, Sent, Uncertain, Rejected };
struct Record {
    Text id, device, program, card, scanned, staff, product, product_name, size, stage, timestamp, server_id;
    double weight = 0;
    bool valid = false, input = false;
    Delivery delivery = Delivery::Pending;
};
Text normalize(const Text&);
const char *delivery_name(Delivery);
bool delivery_parse(const Text&, Delivery&);
struct Resolved { int worker = -1, product = -1, size = -1; Text error; };
Resolved resolve(const Catalog&, const Text&, int product, int size);
struct Verdict { bool valid; Text message; };
class Validator {
    struct Previous { Text card; double weight; uint64_t ms; };
    List<Previous> previous;
    bool legacy_set = false;
    double legacy_weight = 0;
    Text legacy_card;
public:
    Verdict check(const Catalog&, const Size&, const Text&, double weight, uint64_t now);
    void remember(const Catalog&, const Record&, uint64_t now);
    void reset();
};
class Rdm6300 {
    char frame[12]{};
    size_t length = 0;
    bool receiving = false;
    uint8_t trailer = 0;
    uint32_t start = 0, last_seen = 0;
    Text last_card;
public:
    // Matches the Pi reader: decimal value of the final SIX hex tag digits.
    bool feed(uint8_t byte, uint32_t ms, Text &card);
};
Text csv_row(const List<Text>&);
class Csv {
    List<Text> fields;
    Text field;
    bool quoted = false, after_quote = false, started = false, cr = false, bad = false;
    size_t bytes = 0;
public:
    bool feed(char byte, List<Text>& row); // true only for a complete, valid row
    bool complete() const { return !bad && !started && !quoted; }
    bool failed() const { return bad; }
};
Text number(double);
Text serialize_record(const Record&);
bool parse_record(const List<Text>&, Record&);
Text catalog_csv(const Catalog&);
bool catalog_row(Catalog&, const List<Text>&);
bool catalog_valid(const Catalog&);
}