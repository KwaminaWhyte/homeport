#ifndef _DELAYIMP_H
#define _DELAYIMP_H

#include <windows.h>

typedef struct DelayLoadProc {
    BOOL fImportByName;
    union {
        LPCSTR szProcName;
        DWORD dwOrdinal;
    };
} DelayLoadProc;
typedef struct DelayLoadInfo {
    DWORD cb;
    LPCVOID pidd;
    FARPROC *ppfn;
    LPCSTR szDll;
    DelayLoadProc dlp;
    HMODULE hmodCur;
    FARPROC pfnCur;
    DWORD dwLastError;
} DelayLoadInfo, *PDelayLoadInfo;
#define FACILITY_VISUALCPP ((LONG)0x6d)
#define VcppException(severity, error) ((severity) | (FACILITY_VISUALCPP << 16) | (error))

#endif
