// What the parts of the 64-bit C library share.
#ifndef CONVERT_CRT64_H
#define CONVERT_CRT64_H

#include "bridge64.h"
#include "format64.h"

#include <malloc/malloc.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>

int *crt_errno64();
int crt_error64(int error);
void crt_start64();
void crt_closed64(FILE *file);

// The Mac's functions for wide text expect 32 bits a character, so the program's have these. Without the attribute the compiler
// sees wcslen in the loop and calls the Mac's.
template <class T> __attribute__((no_builtin("wcslen"))) size_t text_length64(const T *text)
{
    size_t n = 0;
    while (text[n]) ++n;
    return n;
}
inline unsigned small_letter64(unsigned c) { return (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7) ? c + 32 : c; }
template <class T> int compared64(const T *a, const T *b, size_t count, bool fold, bool ends = true)
{
    using U = std::conditional_t<sizeof(T) == 1, uint8_t, uint16_t>;
    for (size_t i = 0; i < count; ++i) {
        unsigned x = static_cast<U>(a[i]), y = static_cast<U>(b[i]);
        if (fold) x = small_letter64(x), y = small_letter64(y);
        if (x != y) return x < y ? -1 : 1;
        if (ends && !x) return 0;
    }
    return 0;
}
inline WCHAR *copy_text64(const std::u16string &text) // for the program to free
{
    auto out = static_cast<WCHAR *>(std::malloc((text.size() + 1) * 2));
    std::memcpy(out, text.c_str(), (text.size() + 1) * 2);
    return out;
}
inline size_t malloc_usable64(const void *block) { return malloc_size(block); }

#endif
