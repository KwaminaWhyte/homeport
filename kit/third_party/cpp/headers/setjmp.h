// Our own, for building the C++ library.
#pragma once
#include "vcruntime.h"
#ifdef _WIN64
typedef struct { double x[2]; } _JBTYPE;
#define _JBLEN 16
#else
typedef int _JBTYPE;
#define _JBLEN 16
#endif
typedef _JBTYPE jmp_buf[_JBLEN];
extern "C" int __cdecl _setjmp(jmp_buf);
extern "C" __declspec(noreturn) void __cdecl longjmp(jmp_buf, int);
#define setjmp _setjmp
