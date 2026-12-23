#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <initializer_list>
using std::isfinite;
uint32_t millis();
inline size_t strlcpy(char *d,const char *s,size_t n) {
    size_t l=std::strlen(s);
    if (n) {size_t copy=l<n-1?l:n-1;std::memcpy(d,s,copy);d[copy]=0;}
    return l;
}