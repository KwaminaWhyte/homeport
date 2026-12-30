#ifndef _WININET_
#define _WININET_

#include <windows.h>

RR95_EXTERN_C_BEGIN

/* Every call here that needs a connection reports ERROR_INTERNET_DISCONNECTED: programs behave as on a PC without a network. */
typedef LPVOID HINTERNET;
typedef WORD INTERNET_PORT;
typedef struct _INTERNET_BUFFERSA {
    DWORD dwStructSize;
    struct _INTERNET_BUFFERSA *Next;
    LPCSTR lpcszHeader;
    DWORD dwHeadersLength;
    DWORD dwHeadersTotal;
    LPVOID lpvBuffer;
    DWORD dwBufferLength;
    DWORD dwBufferTotal;
    DWORD dwOffsetLow;
    DWORD dwOffsetHigh;
} INTERNET_BUFFERSA, *LPINTERNET_BUFFERSA, INTERNET_BUFFERS, *LPINTERNET_BUFFERS;

#define INTERNET_OPEN_TYPE_PRECONFIG 0
#define INTERNET_OPEN_TYPE_DIRECT 1
#define INTERNET_OPEN_TYPE_PROXY 3
#define INTERNET_INVALID_PORT_NUMBER 0
#define INTERNET_DEFAULT_FTP_PORT 21
#define INTERNET_DEFAULT_HTTP_PORT 80
#define INTERNET_SERVICE_FTP 1
#define INTERNET_SERVICE_HTTP 3
#define INTERNET_FLAG_RELOAD 0x80000000
#define INTERNET_FLAG_PASSIVE 0x08000000
#define INTERNET_FLAG_NO_CACHE_WRITE 0x04000000
#define INTERNET_FLAG_DONT_CACHE INTERNET_FLAG_NO_CACHE_WRITE
#define FTP_TRANSFER_TYPE_UNKNOWN 0x00000000
#define FTP_TRANSFER_TYPE_ASCII 0x00000001
#define FTP_TRANSFER_TYPE_BINARY 0x00000002
#define IRF_ASYNC 0x00000001
#define IRF_SYNC 0x00000004
#define IRF_NO_WAIT 0x00000008
#define INTERNET_ERROR_BASE 12000
#define ERROR_INTERNET_TIMEOUT 12002
#define ERROR_INTERNET_CANNOT_CONNECT 12029
#define ERROR_INTERNET_DISCONNECTED 12163

HINTERNET WINAPI InternetOpenA(LPCSTR agent, DWORD access, LPCSTR proxy, LPCSTR bypass, DWORD flags);
HINTERNET WINAPI InternetConnectA(HINTERNET session, LPCSTR server, INTERNET_PORT port, LPCSTR user, LPCSTR password,
                                  DWORD service, DWORD flags, DWORD_PTR context);
HINTERNET WINAPI InternetOpenUrlA(HINTERNET session, LPCSTR url, LPCSTR headers, DWORD headers_length, DWORD flags,
                                  DWORD_PTR context);
HINTERNET WINAPI FtpOpenFileA(HINTERNET connection, LPCSTR file, DWORD access, DWORD flags, DWORD_PTR context);
BOOL WINAPI FtpSetCurrentDirectoryA(HINTERNET connection, LPCSTR directory);
BOOL WINAPI InternetCloseHandle(HINTERNET handle);
BOOL WINAPI InternetQueryDataAvailable(HINTERNET file, LPDWORD available, DWORD flags, DWORD_PTR context);
BOOL WINAPI InternetReadFile(HINTERNET file, LPVOID buffer, DWORD size, LPDWORD read);
BOOL WINAPI InternetGetLastResponseInfoA(LPDWORD error, LPSTR buffer, LPDWORD size);
#define InternetOpen InternetOpenA
#define InternetConnect InternetConnectA
#define InternetOpenUrl InternetOpenUrlA
#define FtpOpenFile FtpOpenFileA
#define FtpSetCurrentDirectory FtpSetCurrentDirectoryA
#define InternetGetLastResponseInfo InternetGetLastResponseInfoA


/* Requests, which never get as far as a server */
typedef int INTERNET_SCHEME;
#define INTERNET_SCHEME_UNKNOWN (-1)
#define INTERNET_SCHEME_DEFAULT 0
#define INTERNET_SCHEME_FTP 1
#define INTERNET_SCHEME_HTTP 3
#define INTERNET_SCHEME_HTTPS 4
#define INTERNET_DEFAULT_HTTPS_PORT 443
#define INTERNET_CONNECTION_OFFLINE 0x20
#define ERROR_INTERNET_INVALID_URL 12005
#define ERROR_INTERNET_UNRECOGNIZED_SCHEME 12006
typedef struct {
    DWORD dwStructSize;
    LPSTR lpszScheme;
    DWORD dwSchemeLength;
    INTERNET_SCHEME nScheme;
    LPSTR lpszHostName;
    DWORD dwHostNameLength;
    INTERNET_PORT nPort;
    LPSTR lpszUserName;
    DWORD dwUserNameLength;
    LPSTR lpszPassword;
    DWORD dwPasswordLength;
    LPSTR lpszUrlPath;
    DWORD dwUrlPathLength;
    LPSTR lpszExtraInfo;
    DWORD dwExtraInfoLength;
} URL_COMPONENTSA, *LPURL_COMPONENTSA, URL_COMPONENTS, *LPURL_COMPONENTS;
typedef void (CALLBACK *INTERNET_STATUS_CALLBACK)(HINTERNET handle, DWORD_PTR context, DWORD status, LPVOID information, DWORD length);
BOOL WINAPI InternetCrackUrlA(LPCSTR url, DWORD length, DWORD flags, LPURL_COMPONENTSA parts);
BOOL WINAPI InternetCanonicalizeUrlA(LPCSTR url, LPSTR out, LPDWORD size, DWORD flags);
BOOL WINAPI InternetSetOptionA(HINTERNET handle, DWORD option, LPVOID value, DWORD size);
BOOL WINAPI InternetQueryOptionA(HINTERNET handle, DWORD option, LPVOID value, LPDWORD size);
INTERNET_STATUS_CALLBACK WINAPI InternetSetStatusCallback(HINTERNET handle, INTERNET_STATUS_CALLBACK callback);
BOOL WINAPI InternetGetConnectedState(LPDWORD flags, DWORD reserved);
HINTERNET WINAPI HttpOpenRequestA(HINTERNET connection, LPCSTR verb, LPCSTR object, LPCSTR version, LPCSTR referrer, LPCSTR *accept, DWORD flags, DWORD_PTR context);
BOOL WINAPI HttpAddRequestHeadersA(HINTERNET request, LPCSTR headers, DWORD length, DWORD flags);
BOOL WINAPI HttpSendRequestA(HINTERNET request, LPCSTR headers, DWORD length, LPVOID body, DWORD body_length);
BOOL WINAPI HttpSendRequestExA(HINTERNET request, LPINTERNET_BUFFERSA in, LPINTERNET_BUFFERSA out, DWORD flags, DWORD_PTR context);
BOOL WINAPI HttpEndRequestA(HINTERNET request, LPINTERNET_BUFFERSA out, DWORD flags, DWORD_PTR context);
BOOL WINAPI HttpQueryInfoA(HINTERNET request, DWORD what, LPVOID out, LPDWORD size, LPDWORD index);
BOOL WINAPI InternetWriteFile(HINTERNET file, LPCVOID data, DWORD size, LPDWORD written);
DWORD WINAPI FtpGetFileSize(HINTERNET file, LPDWORD high);
#define InternetCrackUrl InternetCrackUrlA
#define InternetSetOption InternetSetOptionA
#define HttpOpenRequest HttpOpenRequestA
#define HttpSendRequest HttpSendRequestA
#define HttpQueryInfo HttpQueryInfoA

RR95_EXTERN_C_END

#ifdef __cplusplus
RR95_LONG_OUT(U) inline BOOL InternetQueryDataAvailable(HINTERNET file, U *available, DWORD flags, DWORD_PTR context)
{
    return InternetQueryDataAvailable(file, rr95_dword_out(available), flags, context);
}
RR95_LONG_OUT(U) inline BOOL InternetReadFile(HINTERNET file, LPVOID buffer, DWORD size, U *read)
{
    return InternetReadFile(file, buffer, size, rr95_dword_out(read));
}
RR95_LONG_OUT(U) inline BOOL InternetGetLastResponseInfoA(U *error, LPSTR buffer, U *size)
{
    return InternetGetLastResponseInfoA(rr95_dword_out(error), buffer, rr95_dword_out(size));
}
#endif

#endif
