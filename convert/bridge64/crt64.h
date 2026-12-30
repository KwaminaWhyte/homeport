// What the parts of the 64-bit C library share.
#ifndef CONVERT_CRT64_H
#define CONVERT_CRT64_H

#include "bridge64.h"
#include "crt_plain.h"
#include "format64.h"

#include <malloc/malloc.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>

int *crt_errno64();
void crt_start64();
void crt_closed64(FILE *file);

inline WCHAR *copy_text64(const std::u16string &text) // for the program to free
{
    auto out = static_cast<WCHAR *>(std::malloc((text.size() + 1) * 2));
    std::memcpy(out, text.c_str(), (text.size() + 1) * 2);
    return out;
}
inline size_t malloc_usable64(const void *block) { return malloc_size(block); }

// What crt_text.h, crt_files.h and crt_numbers.h leave to the bridge that takes them in.
using Rest = const uint64_t *; // arguments behind a format, or a va_list
inline int *crt_errno() { return crt_errno64(); }
template <class T, class Which> T &crt_own() { return thread_own64<T, Which>(); } // of the running thread, for the program to look at
inline void *crt_alloc(size_t size) { return std::malloc(size); } // for the program to free
inline void crt_free(void *block) { std::free(block); }
inline std::string crt_format(const char *format, Rest rest, uint64_t options) { return format64(format, rest, options); }
inline std::u16string crt_format(const WCHAR *format, Rest rest, uint64_t options) { return format64(format, rest, options); }
inline int crt_scan(const char *text, size_t room, const char *format, Rest rest, bool sizes, bool wide = false, size_t *read = nullptr)
    { return scan64(text, room, format, rest, sizes, wide, read); }

#endif
