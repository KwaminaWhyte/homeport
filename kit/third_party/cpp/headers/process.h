// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
typedef unsigned(__stdcall *_beginthreadex_proc_type)(void *);
extern "C" _ACRTIMP uintptr_t __cdecl _beginthreadex(void *, unsigned, _beginthreadex_proc_type, void *, unsigned, unsigned *);
extern "C" _ACRTIMP void __cdecl _endthreadex(unsigned);
