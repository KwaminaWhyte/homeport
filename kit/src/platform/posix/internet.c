/* Downloads. The kit does not open connections for a game: these answer as a Windows machine that is offline. */
#include "internal.h"

#include <urlmon.h>
#include <wininet.h>

#ifndef ERROR_INTERNET_DISCONNECTED
#define ERROR_INTERNET_DISCONNECTED 12163
#endif

static char session;

static bool offline(void)
{
    SetLastError(ERROR_INTERNET_DISCONNECTED);
    return false;
}

HINTERNET WINAPI InternetOpenA(LPCSTR agent, DWORD access, LPCSTR proxy, LPCSTR bypass, DWORD flags)
{
    (void)agent, (void)access, (void)proxy, (void)bypass, (void)flags;
    return (HINTERNET)&session;
}
HINTERNET WINAPI InternetConnectA(HINTERNET handle, LPCSTR server, INTERNET_PORT port, LPCSTR user, LPCSTR password,
                                  DWORD service, DWORD flags, DWORD_PTR context)
{
    (void)handle, (void)server, (void)port, (void)user, (void)password, (void)service, (void)flags, (void)context;
    return offline(), NULL;
}
HINTERNET WINAPI InternetOpenUrlA(HINTERNET handle, LPCSTR url, LPCSTR headers, DWORD length, DWORD flags, DWORD_PTR context)
{
    (void)handle, (void)url, (void)headers, (void)length, (void)flags, (void)context;
    return offline(), NULL;
}
HINTERNET WINAPI FtpOpenFileA(HINTERNET connection, LPCSTR file, DWORD access, DWORD flags, DWORD_PTR context)
{
    (void)connection, (void)file, (void)access, (void)flags, (void)context;
    return offline(), NULL;
}
BOOL WINAPI FtpSetCurrentDirectoryA(HINTERNET connection, LPCSTR directory)
{
    (void)connection, (void)directory;
    return offline();
}
BOOL WINAPI InternetCloseHandle(HINTERNET handle)
{
    if (handle == (HINTERNET)&session) return TRUE;
    SetLastError(ERROR_INVALID_HANDLE);
    return FALSE;
}
BOOL WINAPI InternetQueryDataAvailable(HINTERNET file, LPDWORD available, DWORD flags, DWORD_PTR context)
{
    (void)file, (void)flags, (void)context;
    if (available) *available = 0;
    return offline();
}
BOOL WINAPI InternetReadFile(HINTERNET file, LPVOID buffer, DWORD size, LPDWORD read)
{
    (void)file, (void)buffer, (void)size;
    if (read) *read = 0;
    return offline();
}
BOOL WINAPI InternetGetLastResponseInfoA(LPDWORD error, LPSTR buffer, LPDWORD size)
{
    if (error) *error = 0;
    if (buffer && size && *size) *buffer = 0;
    if (size) *size = 0;
    return TRUE;
}

HRESULT WINAPI URLDownloadToFileA(LPUNKNOWN caller, LPCSTR url, LPCSTR file, DWORD reserved, LPUNKNOWN callback)
{
    (void)caller, (void)url, (void)file, (void)reserved, (void)callback;
    return INET_E_DOWNLOAD_FAILURE;
}
