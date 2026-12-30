// Small things about text and errors that every part of the C library needs, for 32-bit and 64-bit programs.
#ifndef CONVERT_CRT_PLAIN_H
#define CONVERT_CRT_PLAIN_H

#include <windows.h>

#include "../../kit/src/platform/posix/code_page.h"
extern "C" BOOL kit_lead_byte(UINT page, BYTE byte);

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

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
        if (fold && (sizeof(T) > 1 || x < 0x80 || !kit_own_page())) x = small_letter64(x);
        if (fold && (sizeof(T) > 1 || y < 0x80 || !kit_own_page())) y = small_letter64(y);
        if (x != y) return x < y ? -1 : 1;
        if (ends && !x) return 0;
    }
    return 0;
}
inline std::string type_name64(const std::string &name) // .?AVInner@Outer@@ is class Outer::Inner
{
    std::string out;
    const char *kind = name.compare(0, 4, ".?AV") ? name.compare(0, 4, ".?AU") ? nullptr : "struct " : "class ";
    if (!kind || name.find('?', 4) != std::string::npos) return name.substr(1);
    for (size_t at = 4, next; (next = name.find('@', at)) != std::string::npos && next > at; at = next + 1)
        out = name.substr(at, next - at) + (out.empty() ? "" : "::") + out;
    return kind + out;
}
inline int crt_error64(int error) // errno's own numbers, as Windows counts them
{
    switch (error) {
    case EAGAIN: return 11;
    case ENAMETOOLONG: return 38;
    case ENOTEMPTY: return 41;
    case EILSEQ: return 42;
    case EDEADLK: return 36;
    default: return error;
    }
}

#endif
