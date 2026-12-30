// printf's and scanf's formats for 64-bit programs. Every argument has a place of eight bytes.
#include "crt_format.h"

struct Slots64 {
    enum { POINTER = 8, COUNTS = 0 };
    const uint64_t *at;
    uint64_t small() { return *at++; }
    uint64_t large() { return *at++; }
    void *place() { return reinterpret_cast<void *>(*at++); }
};

std::string format64(const char *format, const uint64_t *arguments, uint64_t options) { return formatted<std::string>(format, Slots64{arguments}, options); }
std::u16string format64(const WCHAR *format, const uint64_t *arguments, uint64_t options) { return formatted<std::u16string>(format, Slots64{arguments}, options); }
int scan64(const char *text, size_t room, const char *format, const uint64_t *arguments, bool sizes, bool wide, size_t *read)
{
    const char *p = nullptr, *first = nullptr;
    const int found = scan(text, room, p, format, Slots64{arguments}, sizes, wide, first);
    if (read) *read = static_cast<size_t>(p - first);
    return found;
}
