// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
extern "C" {
_ACRTIMP double __cdecl wcstod(const wchar_t *, wchar_t **);
_ACRTIMP float __cdecl wcstof(const wchar_t *, wchar_t **);
_ACRTIMP long double __cdecl wcstold(const wchar_t *, wchar_t **);
_ACRTIMP long __cdecl wcstol(const wchar_t *, wchar_t **, int);
_ACRTIMP long long __cdecl wcstoll(const wchar_t *, wchar_t **, int);
_ACRTIMP unsigned long __cdecl wcstoul(const wchar_t *, wchar_t **, int);
_ACRTIMP unsigned long long __cdecl wcstoull(const wchar_t *, wchar_t **, int);
}
