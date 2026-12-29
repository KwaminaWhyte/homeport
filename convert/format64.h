// printf's formats as Microsoft's libraries read them: long has 32 bits, and each argument has a place of eight bytes.
#ifndef CONVERT_FORMAT64_H
#define CONVERT_FORMAT64_H

#include <windows.h>

#include <cstdint>
#include <string>

// The options of ucrtbase, as its programs give them.
enum { FORMAT_WIDE_IS_OTHER = 4 /* %s of a wide function is wide */, FORMAT_THREE_DIGITS = 16 /* e+005 */, FORMAT_OLD = FORMAT_WIDE_IS_OTHER | FORMAT_THREE_DIGITS };
std::string format64(const char *format, const uint64_t *arguments, uint64_t options);
std::u16string format64(const WCHAR *format, const uint64_t *arguments, uint64_t options);
std::string to_narrow64(const WCHAR *text, size_t count);
std::u16string to_wide64(const char *text, size_t count);

// sscanf's: the number of values read, or -1 when the text ended before the first.
// sizes: each text has the size of its place after it, as for sscanf_s. wide: texts are wide unless the format says h.
int scan64(const char *text, size_t room, const char *format, const uint64_t *arguments, bool sizes, bool wide = false, size_t *read = nullptr);

#endif
