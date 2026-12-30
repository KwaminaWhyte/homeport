// Our own, for building the C++ library.
#pragma once
// What the compiler writes for a C++ exception, as LLVM's MicrosoftCXXABI.cpp writes it too.
#include "Windows.h"
struct PMD { int mdisp, pdisp, vdisp; }; // where a base lies: straight on, and through a table of virtual bases
#ifdef _WIN64
#define _EH_RELATIVE_TYPEINFO 1
#define KIT_EH(T) int
#else
#define _EH_RELATIVE_TYPEINFO 0
#define KIT_EH(T) T
#endif
typedef const struct _s_CatchableType { unsigned int properties; KIT_EH(void *) pType; PMD thisDisplacement; int sizeOrOffset; KIT_EH(void *) copyFunction; } CatchableType;
typedef const struct _s_CatchableTypeArray { int nCatchableTypes; KIT_EH(CatchableType *) arrayOfCatchableTypes[1]; } CatchableTypeArray;
typedef const struct _s_ThrowInfo { unsigned int attributes; KIT_EH(void *) pmfnUnwind; KIT_EH(void *) pForwardCompat; KIT_EH(CatchableTypeArray *) pCatchableTypeArray; } ThrowInfo;
struct WINRTEXCEPTIONINFO { void *description, *restrictedErrorString, *restrictedErrorReference, *capabilitySid; long hr; void *restrictedInfo; ThrowInfo *throwInfo; };
#define CT_IsSimpleType 1
#define CT_HasVirtualBase 4
#define CT_IsWinRTHandle 8
#define TI_IsPure 8
#define TI_IsWinRT 16
#define EH_EXCEPTION_NUMBER 0xE06D7363
#define EH_MAGIC_NUMBER1 0x19930520
#define EH_PURE_MAGIC_NUMBER1 0x01994000
struct EHParameters { ULONG_PTR magicNumber; void *pExceptionObject; ThrowInfo *pThrowInfo;
#ifdef _WIN64
    void *pThrowImageBase;
#endif
};
#define EH_EXCEPTION_PARAMETERS (sizeof(EHParameters) / sizeof(void *))
struct EHExceptionRecord { unsigned long ExceptionCode, ExceptionFlags; EHExceptionRecord *ExceptionRecord; void *ExceptionAddress; unsigned long NumberParameters; EHParameters params; };
#define PER_IS_MSVC_PURE_OR_NATIVE_EH(r) ((r)->ExceptionCode == EH_EXCEPTION_NUMBER && (r)->NumberParameters == EH_EXCEPTION_PARAMETERS && ((r)->params.magicNumber - EH_MAGIC_NUMBER1 <= 2 || (r)->params.magicNumber == EH_PURE_MAGIC_NUMBER1))
