// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
extern "C" {
_ACRTIMP void *__cdecl bsearch(const void *, const void *, size_t, size_t, int(__cdecl *)(const void *, const void *));
_ACRTIMP void __cdecl qsort(void *, size_t, size_t, int(__cdecl *)(const void *, const void *));
}
