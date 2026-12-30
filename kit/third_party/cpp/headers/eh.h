// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
extern "C" {
typedef void(__cdecl *terminate_handler)(void);
_ACRTIMP __declspec(noreturn) void __cdecl terminate(void) noexcept(false);
_ACRTIMP terminate_handler __cdecl set_terminate(terminate_handler) noexcept;
_ACRTIMP terminate_handler __cdecl _get_terminate(void);
}
typedef void(__cdecl *unexpected_handler)(void);
__declspec(noreturn) __declspec(dllimport) void __cdecl unexpected(void) noexcept(false);
__declspec(dllimport) unexpected_handler __cdecl set_unexpected(unexpected_handler) noexcept;
