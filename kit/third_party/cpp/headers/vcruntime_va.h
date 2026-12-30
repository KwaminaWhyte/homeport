// Our own, for building the C++ library.
#pragma once
#include "vcruntime.h"
typedef __builtin_va_list va_list;
#define va_start(l, x) __builtin_va_start(l, x)
#define va_arg(l, t) __builtin_va_arg(l, t)
#define va_end(l) __builtin_va_end(l)
#define va_copy(d, s) __builtin_va_copy(d, s)
