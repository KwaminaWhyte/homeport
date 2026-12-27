#ifndef __urlmon_h__
#define __urlmon_h__

#include <windows.h>
#include <objbase.h>

RR95_EXTERN_C_BEGIN

#define INET_E_RESOURCE_NOT_FOUND _HRESULT_TYPEDEF_(0x800C0005)
#define INET_E_DOWNLOAD_FAILURE _HRESULT_TYPEDEF_(0x800C0008)

/* Reports INET_E_DOWNLOAD_FAILURE, as wininet.h's calls report no network. */
HRESULT WINAPI URLDownloadToFileA(LPUNKNOWN caller, LPCSTR url, LPCSTR file, DWORD reserved, LPUNKNOWN callback);
#define URLDownloadToFile URLDownloadToFileA

RR95_EXTERN_C_END

#endif
