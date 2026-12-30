// Our own, for building the C++ library.
#pragma once
#include "vcruntime.h"
extern "C" {
_VCRTIMP const void *__cdecl memchr(const void *, int, size_t);
int __cdecl memcmp(const void *, const void *, size_t);
void *__cdecl memcpy(void *, const void *, size_t);
_VCRTIMP void *__cdecl memmove(void *, const void *, size_t);
void *__cdecl memset(void *, int, size_t);
_VCRTIMP const char *__cdecl strchr(const char *, int);
_VCRTIMP const char *__cdecl strrchr(const char *, int);
_VCRTIMP const char *__cdecl strstr(const char *, const char *);
_VCRTIMP const wchar_t *__cdecl wcschr(const wchar_t *, wchar_t);
_VCRTIMP const wchar_t *__cdecl wcsrchr(const wchar_t *, wchar_t);
_VCRTIMP const wchar_t *__cdecl wcsstr(const wchar_t *, const wchar_t *);
__declspec(dllimport) size_t __cdecl wcsnlen(const wchar_t *, size_t);
}
