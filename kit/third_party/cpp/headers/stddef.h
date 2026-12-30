// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
namespace std { typedef decltype(__nullptr) nullptr_t; }
using ::std::nullptr_t;
#define offsetof(t, m) __builtin_offsetof(t, m)
extern "C" unsigned long __cdecl __threadid(void);
