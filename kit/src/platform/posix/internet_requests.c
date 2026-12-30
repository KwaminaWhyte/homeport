/* The rest of WinINet: requests and what goes with them. There is never a connection (see internet.c), so a program only gets as far as
 * taking an address apart and setting options. */
#include "internal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <wininet.h>

static BOOL offline(void) { return SetLastError(ERROR_INTERNET_DISCONNECTED), FALSE; }

/* A part of the address goes to the program's own room, or, when it gave none and a length, stays where it is and is pointed at. */
static bool give(LPSTR *text, DWORD *size, const char *from, size_t length)
{
    if (!*text) {
        if (*size) *text = (LPSTR)(uintptr_t)from, *size = (DWORD)length;
        return true;
    }
    if (*size <= length) return *size = (DWORD)length + 1, SetLastError(ERROR_INSUFFICIENT_BUFFER), false;
    memcpy(*text, from, length);
    (*text)[length] = 0, *size = (DWORD)length;
    return true;
}

BOOL WINAPI InternetCrackUrlA(LPCSTR url, DWORD length, DWORD flags, LPURL_COMPONENTSA parts)
{
    static const struct { const char *name; INTERNET_SCHEME scheme; INTERNET_PORT port; } schemes[] = {{"http", INTERNET_SCHEME_HTTP, INTERNET_DEFAULT_HTTP_PORT},
        {"https", INTERNET_SCHEME_HTTPS, INTERNET_DEFAULT_HTTPS_PORT}, {"ftp", INTERNET_SCHEME_FTP, INTERNET_DEFAULT_FTP_PORT}};
    (void)flags;
    if (!url || !parts || parts->dwStructSize != sizeof *parts) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    size_t whole = length ? strnlen(url, length) : strlen(url), at = 0, scheme = 0;
    const char *end = url + whole;
    while (scheme < whole && url[scheme] != ':') ++scheme;
    if (whole - scheme < 3 || strncmp(url + scheme, "://", 3)) return SetLastError(ERROR_INTERNET_UNRECOGNIZED_SCHEME), FALSE;
    while (at < 3 && (strlen(schemes[at].name) != scheme || strncasecmp(url, schemes[at].name, scheme))) ++at;
    if (at == 3) return SetLastError(ERROR_INTERNET_UNRECOGNIZED_SCHEME), FALSE;
    const char *host = url + scheme + 3, *path = host, *user = host, *user_end = host, *password = host, *password_end = host;
    while (path < end && *path != '/' && *path != '?' && *path != '#') ++path;
    for (const char *p = host; p < path; ++p) {
        if (*p != '@') continue;
        password_end = user_end = p, host = p + 1;
        for (const char *colon = user; colon < p; ++colon) if (*colon == ':') { user_end = colon, password = colon + 1; break; }
        if (password == user) password = password_end;
        break;
    }
    const char *host_end = host, *extra = path;
    while (host_end < path && *host_end != ':') ++host_end;
    while (extra < end && *extra != '?' && *extra != '#') ++extra;
    if (host_end == host) return SetLastError(ERROR_INTERNET_INVALID_URL), FALSE;
    parts->nScheme = schemes[at].scheme, parts->nPort = host_end + 1 < path ? (INTERNET_PORT)strtoul(host_end + 1, NULL, 10) : schemes[at].port;
    if (!parts->lpszExtraInfo && !parts->dwExtraInfoLength) extra = end; /* it stays with the path when nobody asks for it */
    return give(&parts->lpszScheme, &parts->dwSchemeLength, url, scheme) && give(&parts->lpszHostName, &parts->dwHostNameLength, host, (size_t)(host_end - host)) &&
           give(&parts->lpszUserName, &parts->dwUserNameLength, user, (size_t)(user_end - user)) && give(&parts->lpszPassword, &parts->dwPasswordLength, password, (size_t)(password_end - password)) &&
           give(&parts->lpszUrlPath, &parts->dwUrlPathLength, path, (size_t)(extra - path)) && give(&parts->lpszExtraInfo, &parts->dwExtraInfoLength, extra, (size_t)(end - extra));
}

/* Letters that an address cannot hold are written as % and two digits. */
BOOL WINAPI InternetCanonicalizeUrlA(LPCSTR url, LPSTR out, LPDWORD size, DWORD flags)
{
    enum { NO_ENCODE = 0x20000000, DECODE = 0x10000000 };
    static const char digits[] = "0123456789ABCDEF";
    if (!url || !size || (!out && *size)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    char *text = malloc(strlen(url) * 3 + 1);
    size_t n = 0;
    if (!text) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    for (const char *p = url; *p; ++p) {
        unsigned code = 0;
        unsigned char letter = (unsigned char)*p;
        if (flags & DECODE && letter == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2]) && sscanf(p + 1, "%2x", &code) == 1) letter = (unsigned char)code, p += 2;
        if (!(flags & (NO_ENCODE | DECODE)) && (letter <= ' ' || letter >= 0x7f || strchr("\"<>\\^`{|}", letter))) text[n++] = '%', text[n++] = digits[letter >> 4], text[n++] = digits[letter & 15];
        else text[n++] = (char)letter;
    }
    text[n] = 0;
    bool fits = out && n < *size;
    if (fits) memcpy(out, text, n + 1);
    *size = (DWORD)(fits ? n : n + 1);
    free(text);
    return fits || (SetLastError(ERROR_INSUFFICIENT_BUFFER), FALSE);
}

/* Options such as how long to wait only matter with a connection. */
BOOL WINAPI InternetSetOptionA(HINTERNET handle, DWORD option, LPVOID value, DWORD size) { (void)handle, (void)option, (void)value, (void)size; return TRUE; }
BOOL WINAPI InternetQueryOptionA(HINTERNET handle, DWORD option, LPVOID value, LPDWORD size)
{
    (void)handle, (void)option, (void)value;
    if (size) *size = 0;
    return offline();
}
INTERNET_STATUS_CALLBACK WINAPI InternetSetStatusCallback(HINTERNET handle, INTERNET_STATUS_CALLBACK callback) /* there is nothing to tell it */
{
    static INTERNET_STATUS_CALLBACK now;
    INTERNET_STATUS_CALLBACK before = now;
    (void)handle;
    now = callback;
    return before;
}
BOOL WINAPI InternetGetConnectedState(LPDWORD flags, DWORD reserved)
{
    (void)reserved;
    if (flags) *flags = INTERNET_CONNECTION_OFFLINE;
    return offline();
}

HINTERNET WINAPI HttpOpenRequestA(HINTERNET connection, LPCSTR verb, LPCSTR object, LPCSTR version, LPCSTR referrer, LPCSTR *accept, DWORD flags, DWORD_PTR context)
{
    (void)connection, (void)verb, (void)object, (void)version, (void)referrer, (void)accept, (void)flags, (void)context;
    return offline(), NULL;
}
BOOL WINAPI HttpAddRequestHeadersA(HINTERNET request, LPCSTR headers, DWORD length, DWORD flags) { (void)request, (void)headers, (void)length, (void)flags; return offline(); }
BOOL WINAPI HttpSendRequestA(HINTERNET request, LPCSTR headers, DWORD length, LPVOID body, DWORD body_length)
{
    (void)request, (void)headers, (void)length, (void)body, (void)body_length;
    return offline();
}
BOOL WINAPI HttpSendRequestExA(HINTERNET request, LPINTERNET_BUFFERSA in, LPINTERNET_BUFFERSA out, DWORD flags, DWORD_PTR context)
{
    (void)request, (void)in, (void)out, (void)flags, (void)context;
    return offline();
}
BOOL WINAPI HttpEndRequestA(HINTERNET request, LPINTERNET_BUFFERSA out, DWORD flags, DWORD_PTR context) { (void)request, (void)out, (void)flags, (void)context; return offline(); }
BOOL WINAPI HttpQueryInfoA(HINTERNET request, DWORD what, LPVOID out, LPDWORD size, LPDWORD index)
{
    (void)request, (void)what, (void)out, (void)index;
    if (size) *size = 0;
    return offline();
}
BOOL WINAPI InternetWriteFile(HINTERNET file, LPCVOID data, DWORD size, LPDWORD written)
{
    (void)file, (void)data, (void)size;
    if (written) *written = 0;
    return offline();
}
DWORD WINAPI FtpGetFileSize(HINTERNET file, LPDWORD high)
{
    (void)file;
    if (high) *high = 0;
    return offline(), (DWORD)-1;
}
