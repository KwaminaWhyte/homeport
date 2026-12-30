// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#include "vcruntime_string.h"
#define _NLSCMPERROR 0x7fffffff
extern "C" {
_ACRTIMP wchar_t *__cdecl _wcsdup(const wchar_t *);
_ACRTIMP char *__cdecl strcpy(char *, const char *);
_ACRTIMP char *__cdecl strcat(char *, const char *);
int __cdecl strcmp(const char *, const char *);
size_t __cdecl strlen(const char *);
_ACRTIMP size_t __cdecl strnlen(const char *, size_t);
_ACRTIMP int __cdecl strcoll(const char *, const char *);
_ACRTIMP size_t __cdecl strcspn(const char *, const char *);
_ACRTIMP size_t __cdecl strspn(const char *, const char *);
_ACRTIMP char *__cdecl strerror(int);
_ACRTIMP char *__cdecl strncat(char *, const char *, size_t);
_ACRTIMP int __cdecl strncmp(const char *, const char *, size_t);
_ACRTIMP char *__cdecl strncpy(char *, const char *, size_t);
_ACRTIMP const char *__cdecl strpbrk(const char *, const char *);
_ACRTIMP char *__cdecl strtok(char *, const char *);
_ACRTIMP size_t __cdecl strxfrm(char *, const char *, size_t);
_ACRTIMP char *__cdecl _strdup(const char *);
_ACRTIMP errno_t __cdecl strcpy_s(char *, rsize_t, const char *);
_ACRTIMP errno_t __cdecl memcpy_s(void *, rsize_t, const void *, rsize_t);
}
inline void *__cdecl memchr(void *p, int c, size_t n) { return const_cast<void *>(memchr(static_cast<const void *>(p), c, n)); }
inline char *__cdecl strchr(char *p, int c) { return const_cast<char *>(strchr(static_cast<const char *>(p), c)); }
inline char *__cdecl strrchr(char *p, int c) { return const_cast<char *>(strrchr(static_cast<const char *>(p), c)); }
inline char *__cdecl strstr(char *p, const char *c) { return const_cast<char *>(strstr(static_cast<const char *>(p), c)); }
inline char *__cdecl strpbrk(char *p, const char *c) { return const_cast<char *>(strpbrk(static_cast<const char *>(p), c)); }
