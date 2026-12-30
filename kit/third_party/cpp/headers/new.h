// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#include "vcruntime_new.h"
typedef int(__cdecl *_PNH)(size_t);
extern "C" _ACRTIMP _PNH __cdecl _set_new_handler(_PNH);
namespace std { typedef void(__cdecl *new_handler)(); }
