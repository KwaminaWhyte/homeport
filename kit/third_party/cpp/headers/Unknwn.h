// Our own, for building the C++ library.
#pragma once
#include "Windows.h"
struct IUnknown { virtual HRESULT __stdcall QueryInterface(const void *, void **) = 0; virtual ULONG __stdcall AddRef() = 0; virtual ULONG __stdcall Release() = 0; };
