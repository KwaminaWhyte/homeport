// Our own, for building the C++ library.
#pragma once
#include "vcruntime.h"
typedef unsigned short wint_t;
typedef unsigned short wctype_t;
typedef int errno_t;
typedef size_t rsize_t;
typedef long __time32_t;
typedef long long __time64_t;
typedef __time64_t time_t;
struct __crt_locale_data;
struct __crt_multibyte_data;
struct __crt_locale_data_public { const unsigned short *_locale_pctype; int _locale_mb_cur_max; unsigned int _locale_lc_codepage; };
typedef struct __crt_locale_pointers { struct __crt_locale_data *locinfo; struct __crt_multibyte_data *mbcinfo; } __crt_locale_pointers;
typedef __crt_locale_pointers *_locale_t;
typedef struct _Mbstatet { unsigned long _Wchar; unsigned short _Byte, _State; } _Mbstatet;
typedef _Mbstatet mbstate_t;
extern "C" {
_ACRTIMP __declspec(noreturn) void __cdecl _invalid_parameter_noinfo_noreturn(void);
_ACRTIMP void __cdecl _invalid_parameter_noinfo(void);
__declspec(noreturn) _ACRTIMP void __cdecl _invoke_watson(const wchar_t *, const wchar_t *, const wchar_t *, unsigned int, uintptr_t);
}
#define _NLSCMPERROR 0x7fffffff
#define _TRUNCATE ((size_t)-1)
#define _CRT_SECURE_INVALID_PARAMETER(e) ::_invalid_parameter_noinfo_noreturn()
#define __crt_countof(a) (sizeof(a) / sizeof *(a))
