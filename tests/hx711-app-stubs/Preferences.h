#pragma once
#include <cstddef>
extern bool test_save_ok;
extern unsigned test_saved;
struct Preferences {
    bool begin(const char*,bool){return true;}
    size_t getBytesLength(const char*){return 0;}
    size_t getBytes(const char*,void*,size_t){return 0;}
    size_t putBytes(const char*,const void*,size_t n){if(!test_save_ok)return 0;++test_saved;return n;}
};
