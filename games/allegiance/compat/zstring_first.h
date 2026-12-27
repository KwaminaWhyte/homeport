// Included before every C++ file.
#ifdef __cplusplus
#include "zlib/zstring.h"
#include <type_traits>

// ZString converts to const char*, so for "string + 1.5f" ISO C++ finds two equal answers: join two strings,
// or move the pointer by the number. MSVC never moves a pointer by a number, and joins. The exact match below
// gives clang the same answer, without an edit to zstring.h.
template <class Number, typename std::enable_if<std::is_arithmetic<Number>::value, int>::type = 0>
inline ZString operator+(const ZString &text, Number number)
{
    return text + ZString(number);
}

// Two debug lines pass a whole ZString for %s. MSVC sends the object's bytes; clang refuses, as C++ leaves it
// undefined. This better match sends the text.
void debugf(const char *, ...);
inline const char *debug_argument(const ZString &text) { return text; }
template <class First, class... Rest>
inline typename std::enable_if<std::is_same<First, ZString>::value>::type debugf(const char *format, const First &first, const Rest &...rest)
{
    debugf(format, debug_argument(first), rest...);
}
#endif
