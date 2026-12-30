// Our own, for building the C++ library.
#pragma once
#include "ehdata.h"
extern "C" __declspec(dllimport) void **__cdecl __current_exception(void);
#define _pCurrentException (*reinterpret_cast<EHExceptionRecord **>(__current_exception()))
inline void _CallMemberFunction0(void *self, void *f) { reinterpret_cast<void(__thiscall *)(void *)>(f)(self); }
inline void _CallMemberFunction1(void *self, void *f, void *a) { reinterpret_cast<void(__thiscall *)(void *, void *)>(f)(self, a); }
inline void _CallMemberFunction2(void *self, void *f, void *a, int b) { reinterpret_cast<void(__thiscall *)(void *, void *, int)>(f)(self, a, b); }
