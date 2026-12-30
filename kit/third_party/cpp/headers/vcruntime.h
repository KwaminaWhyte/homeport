// Our own, for building the C++ library.
#pragma once
#define _VCRUNTIME_H
#define _CRTIMP __declspec(dllimport)
#define _ACRTIMP __declspec(dllimport)
#define _DCRTIMP __declspec(dllimport)
#define _VCRTIMP __declspec(dllimport)
#define _ACRTIMP_ALT __declspec(dllimport)
#define _CRTDECL __cdecl
#define _CRT_BEGIN_C_HEADER extern "C" {
#define _CRT_END_C_HEADER }
#define _CRT_STRINGIZE_(x) #x
#define _CRT_STRINGIZE(x) _CRT_STRINGIZE_(x)
#define _CRT_WIDE_(x) L ## x
#define _CRT_WIDE(x) _CRT_WIDE_(x)
#define _CRT_CONCATENATE_(a, b) a ## b
#define _CRT_CONCATENATE(a, b) _CRT_CONCATENATE_(a, b)
#define _CRT_UNPARENTHESIZE_(...) __VA_ARGS__
#define _CRT_UNPARENTHESIZE(...) _CRT_UNPARENTHESIZE_ __VA_ARGS__
#define _VCRT_ALLOCATOR __declspec(allocator)
#define _CRTALLOCATOR __declspec(allocator)
#define _CRTRESTRICT __declspec(restrict)
#define _CRTNOALIAS __declspec(noalias)
#define _CRT_DEPRECATE_TEXT(t)
#define _CRT_INSECURE_DEPRECATE_MEMORY(t)
#define _CRT_NONSTDC_DEPRECATE(t)
#define _CONST_RETURN const
#define _CRT_CONST_RETURN const
#define _CRT_GUARDOVERFLOW
#define _VCRT_NOALIAS __declspec(noalias)
#define _VCRT_RESTRICT __declspec(restrict)
#define _UNALIGNED __unaligned
#define _CRT_ALIGN(x) __declspec(align(x))
#ifdef CRTDLL2 // the library itself is built
#define _CRTIMP2 __declspec(dllexport)
#else
#define _CRTIMP2 __declspec(dllimport)
#endif
#define _MRTIMP2 _CRTIMP2
// Microsoft keeps some in libraries beside the main one. Here all is in one.
#define _CRT_SATELLITE_1 _CRTIMP2
#define _CRT_SATELLITE_2 _CRTIMP2
#define _CRT_SATELLITE_ATOMIC_WAIT _CRTIMP2
#define _CRT_SATELLITE_CODECVT_IDS _CRTIMP2
#define _CRT_SATELLITE_CODECVT_IDS_NOIMPORT
#define _PGLOBAL
#define _DEPRECATE_TEXT(t)
#define __CLR_OR_THIS_CALL
#define __CLRCALL_OR_CDECL __cdecl
#define __CLRCALL_PURE_OR_CDECL __cdecl
#define __CRTDECL __cdecl
#define __PURE_APPDOMAIN_GLOBAL
#define _MSVC_CONSTEXPR [[msvc::constexpr]]
#define _RELIABILITY_CONTRACT
#define _CRT_UNUSED(x) (void)x
#ifndef _HAS_EXCEPTIONS
#define _HAS_EXCEPTIONS 1
#endif
#define _HAS_NODISCARD 1
#define _NODISCARD [[nodiscard]]
#if _MSVC_LANG > 202002L
#define _HAS_CXX23 1
#endif
#if _MSVC_LANG > 201703L
#define _HAS_CXX20 1
#endif
#if _MSVC_LANG > 201402L
#define _HAS_CXX17 1
#endif
#ifndef _HAS_CXX23
#define _HAS_CXX23 0
#endif
#ifndef _HAS_CXX20
#define _HAS_CXX20 0
#endif
#ifndef _HAS_CXX17
#define _HAS_CXX17 0
#endif
#define _HAS_CXX26 0
#ifndef NULL
#define NULL 0
#endif
#include "sal.h"
#ifdef _WIN64
typedef unsigned long long size_t;
typedef long long ptrdiff_t;
typedef long long intptr_t;
typedef unsigned long long uintptr_t;
#else
typedef unsigned int size_t;
typedef int ptrdiff_t;
typedef int intptr_t;
typedef unsigned int uintptr_t;
#endif
typedef bool __vcrt_bool;
#define _CRT_SIZE_MAX ((size_t)-1)
extern "C" void __cdecl __security_init_cookie(void);
