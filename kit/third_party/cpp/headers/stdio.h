// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#include "vcruntime_va.h"
typedef struct _iobuf { void *_Placeholder; } FILE;
typedef long long fpos_t;
extern "C" _ACRTIMP FILE *__cdecl __acrt_iob_func(unsigned);
#define stdin (__acrt_iob_func(0))
#define stdout (__acrt_iob_func(1))
#define stderr (__acrt_iob_func(2))
#define EOF (-1)
#define SEEK_CUR 1
#define SEEK_END 2
#define SEEK_SET 0
#define _IOFBF 0x0000
#define _IOLBF 0x0040
#define _IONBF 0x0004
#define BUFSIZ 512
#define FILENAME_MAX 260
#define FOPEN_MAX 20
#define L_tmpnam 260
#define TMP_MAX 0x7fffffff
extern "C" {
_ACRTIMP void __cdecl clearerr(FILE *);
_ACRTIMP int __cdecl fclose(FILE *);
_ACRTIMP int __cdecl feof(FILE *);
_ACRTIMP int __cdecl ferror(FILE *);
_ACRTIMP int __cdecl fflush(FILE *);
_ACRTIMP int __cdecl fgetc(FILE *);
_ACRTIMP int __cdecl fgetpos(FILE *, fpos_t *);
_ACRTIMP char *__cdecl fgets(char *, int, FILE *);
_ACRTIMP FILE *__cdecl fopen(const char *, const char *);
_ACRTIMP errno_t __cdecl fopen_s(FILE **, const char *, const char *);
_ACRTIMP FILE *__cdecl _fsopen(const char *, const char *, int);
_ACRTIMP FILE *__cdecl _wfsopen(const wchar_t *, const wchar_t *, int);
_ACRTIMP int __cdecl fputc(int, FILE *);
_ACRTIMP int __cdecl fputs(const char *, FILE *);
_ACRTIMP size_t __cdecl fread(void *, size_t, size_t, FILE *);
_ACRTIMP FILE *__cdecl freopen(const char *, const char *, FILE *);
_ACRTIMP int __cdecl fseek(FILE *, long, int);
_ACRTIMP int __cdecl _fseeki64(FILE *, long long, int);
_ACRTIMP int __cdecl fsetpos(FILE *, const fpos_t *);
_ACRTIMP long __cdecl ftell(FILE *);
_ACRTIMP long long __cdecl _ftelli64(FILE *);
_ACRTIMP size_t __cdecl fwrite(const void *, size_t, size_t, FILE *);
_ACRTIMP int __cdecl getc(FILE *);
_ACRTIMP int __cdecl getchar(void);
_ACRTIMP void __cdecl perror(const char *);
_ACRTIMP int __cdecl putc(int, FILE *);
_ACRTIMP int __cdecl putchar(int);
_ACRTIMP int __cdecl puts(const char *);
_ACRTIMP int __cdecl remove(const char *);
_ACRTIMP int __cdecl rename(const char *, const char *);
_ACRTIMP void __cdecl rewind(FILE *);
_ACRTIMP void __cdecl setbuf(FILE *, char *);
_ACRTIMP int __cdecl setvbuf(FILE *, char *, int, size_t);
_ACRTIMP FILE *__cdecl tmpfile(void);
_ACRTIMP char *__cdecl tmpnam(char *);
_ACRTIMP int __cdecl ungetc(int, FILE *);
_ACRTIMP void __cdecl _lock_file(FILE *);
_ACRTIMP void __cdecl _unlock_file(FILE *);
_ACRTIMP errno_t __cdecl _get_stream_buffer_pointers(FILE *, char ***, char ***, int **);
_ACRTIMP int __cdecl _fileno(FILE *);
_ACRTIMP int __cdecl __stdio_common_vfprintf(unsigned long long, FILE *, const char *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vsprintf(unsigned long long, char *, size_t, const char *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vsprintf_s(unsigned long long, char *, size_t, const char *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vfscanf(unsigned long long, FILE *, const char *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vsscanf(unsigned long long, const char *, size_t, const char *, _locale_t, va_list);

inline int __cdecl vsnprintf(char *out, size_t room, const char *format, va_list rest) { const int n = __stdio_common_vsprintf(2, out, room, format, nullptr, rest); return n < 0 ? -1 : n; }
inline int __cdecl vsprintf(char *out, const char *format, va_list rest) { return __stdio_common_vsprintf(1, out, (size_t)-1, format, nullptr, rest); }
inline int __cdecl vsprintf_s(char *out, size_t room, const char *format, va_list rest) { return __stdio_common_vsprintf_s(0, out, room, format, nullptr, rest); }
inline int __cdecl vfprintf(FILE *f, const char *format, va_list rest) { return __stdio_common_vfprintf(0, f, format, nullptr, rest); }
inline int __cdecl vprintf(const char *format, va_list rest) { return vfprintf(stdout, format, rest); }
inline int __cdecl vfscanf(FILE *f, const char *format, va_list rest) { return __stdio_common_vfscanf(0, f, format, nullptr, rest); }
inline int __cdecl vscanf(const char *format, va_list rest) { return vfscanf(stdin, format, rest); }
inline int __cdecl vsscanf(const char *text, const char *format, va_list rest) { return __stdio_common_vsscanf(0, text, (size_t)-1, format, nullptr, rest); }
#define KIT_REST(call) va_list rest; va_start(rest, format); const int made = call; va_end(rest); return made
inline int __cdecl snprintf(char *out, size_t room, const char *format, ...) { KIT_REST(vsnprintf(out, room, format, rest)); }
inline int __cdecl sprintf(char *out, const char *format, ...) { KIT_REST(vsprintf(out, format, rest)); }
inline int __cdecl sprintf_s(char *out, size_t room, const char *format, ...) { KIT_REST(vsprintf_s(out, room, format, rest)); }
inline int __cdecl fprintf(FILE *f, const char *format, ...) { KIT_REST(vfprintf(f, format, rest)); }
inline int __cdecl printf(const char *format, ...) { KIT_REST(vprintf(format, rest)); }
inline int __cdecl fscanf(FILE *f, const char *format, ...) { KIT_REST(vfscanf(f, format, rest)); }
inline int __cdecl scanf(const char *format, ...) { KIT_REST(vscanf(format, rest)); }
inline int __cdecl _vscprintf(const char *format, va_list rest) { return __stdio_common_vsprintf(2, nullptr, 0, format, nullptr, rest); }
inline int __cdecl _scprintf(const char *format, ...) { KIT_REST(_vscprintf(format, rest)); }
inline int __cdecl sscanf(const char *text, const char *format, ...) { KIT_REST(vsscanf(text, format, rest)); }
}
