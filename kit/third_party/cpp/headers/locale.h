// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#define LC_ALL 0
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 3
#define LC_NUMERIC 4
#define LC_TIME 5
#define LC_MIN LC_ALL
#define LC_MAX LC_TIME
struct lconv {
    char *decimal_point, *thousands_sep, *grouping, *int_curr_symbol, *currency_symbol, *mon_decimal_point, *mon_thousands_sep, *mon_grouping, *positive_sign, *negative_sign;
    char int_frac_digits, frac_digits, p_cs_precedes, p_sep_by_space, n_cs_precedes, n_sep_by_space, p_sign_posn, n_sign_posn;
    wchar_t *_W_decimal_point, *_W_thousands_sep, *_W_int_curr_symbol, *_W_currency_symbol, *_W_mon_decimal_point, *_W_mon_thousands_sep, *_W_positive_sign, *_W_negative_sign;
};
extern "C" {
_ACRTIMP struct lconv *__cdecl localeconv(void);
_ACRTIMP char *__cdecl setlocale(int, const char *);
_ACRTIMP wchar_t *__cdecl _wsetlocale(int, const wchar_t *);
_ACRTIMP void __cdecl _lock_locales(void);
_ACRTIMP void __cdecl _unlock_locales(void);
_ACRTIMP unsigned int __cdecl ___lc_codepage_func(void);
_ACRTIMP unsigned int __cdecl ___lc_collate_cp_func(void);
_ACRTIMP wchar_t **__cdecl ___lc_locale_name_func(void);
_ACRTIMP char *__cdecl _Getdays(void);
_ACRTIMP char *__cdecl _Getmonths(void);
_ACRTIMP void *__cdecl _Gettnames(void);
_ACRTIMP wchar_t *__cdecl _W_Getdays(void);
_ACRTIMP wchar_t *__cdecl _W_Getmonths(void);
_ACRTIMP void *__cdecl _W_Gettnames(void);
_ACRTIMP size_t __cdecl _Strftime(char *, size_t, const char *, const struct tm *, void *);
_ACRTIMP size_t __cdecl _Wcsftime(wchar_t *, size_t, const wchar_t *, const struct tm *, void *);
_ACRTIMP int __cdecl _configthreadlocale(int);
}
