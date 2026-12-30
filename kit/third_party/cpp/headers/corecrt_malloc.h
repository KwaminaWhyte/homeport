// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
extern "C" {
_ACRTIMP void *__cdecl malloc(size_t);
_ACRTIMP void *__cdecl calloc(size_t, size_t);
_ACRTIMP void *__cdecl realloc(void *, size_t);
_ACRTIMP void __cdecl free(void *);
_ACRTIMP void *__cdecl _aligned_malloc(size_t, size_t);
_ACRTIMP void __cdecl _aligned_free(void *);
_ACRTIMP int __cdecl _callnewh(size_t);
}
