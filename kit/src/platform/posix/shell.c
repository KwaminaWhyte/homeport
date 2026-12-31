#include "internal.h"
#include "places.h"

#include <shlobj.h>
#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "system_alloc.h"

static const char *home_folder(void)
{
    const char *home = getenv("HOME");
    if (home && *home) return home;
    struct passwd *entry = getpwuid(getuid());
    return entry && entry->pw_dir ? entry->pw_dir : "/tmp";
}

/* Shell folders always exist on Windows, so a missing XDG folder is made the way the XDG
 * specification asks: with its parents, private to the user. */
static void make_folders(const char *path)
{
    char partial[4096];
    snprintf(partial, sizeof partial, "%s", path);
    for (char *p = partial + 1; *p; ++p) {
        if (*p == '/') {
            *p = 0;
            mkdir(partial, 0700);
            *p = '/';
        }
    }
    mkdir(partial, 0700);
}

#ifdef __APPLE__
#define CONFIG_FALLBACK "Library/Application Support"
#define DATA_FALLBACK "Library/Application Support"
#else
#define CONFIG_FALLBACK ".config"
#define DATA_FALLBACK ".local/share"
#endif

/* The XDG base directories stand in for the Windows shell folders. */
static bool folder_for(int csidl, char *out, size_t size)
{
    const char *variable = NULL, *fallback = NULL;
    if ((csidl & 0xff) == CSIDL_PROFILE) {
        snprintf(out, size, "%s", home_folder());
        return true;
    }
    switch (csidl & 0xff) {
    case CSIDL_PERSONAL:
        variable = "XDG_DOCUMENTS_DIR";
        fallback = "Documents";
        break;
    case CSIDL_APPDATA:
        variable = "XDG_CONFIG_HOME";
        fallback = CONFIG_FALLBACK;
        break;
    case CSIDL_LOCAL_APPDATA:
    case CSIDL_COMMON_APPDATA:
        variable = "XDG_DATA_HOME";
        fallback = DATA_FALLBACK;
        break;
    case CSIDL_DESKTOP:
        variable = "XDG_DESKTOP_DIR";
        fallback = "Desktop";
        break;
    default:
        return false;
    }
    const char *value = getenv(variable);
    if (value && value[0] == '/') {
        snprintf(out, size, "%s", value);
    } else {
        snprintf(out, size, "%s/%s", home_folder(), fallback);
    }
    make_folders(out);
    return true;
}

HRESULT WINAPI SHGetFolderPathA(HWND hwnd, int folder, HANDLE token, DWORD flags, LPSTR path)
{
    (void)hwnd;
    (void)token;
    (void)flags;
    char native[4096];
    if (!path || !folder_for(folder, native, sizeof native) || !rr95_windows_path(native, path, MAX_PATH)) {
        if (path) path[0] = 0;
        return E_FAIL;
    }
    return S_OK;
}

HRESULT WINAPI SHGetFolderPathW(HWND hwnd, int folder, HANDLE token, DWORD flags, LPWSTR path)
{
    (void)hwnd;
    (void)token;
    (void)flags;
    char native[4000], windows[4096];
    if (!path || !folder_for(folder, native, sizeof native)) {
        if (path) path[0] = 0;
        return E_FAIL;
    }
    snprintf(windows, sizeof windows, "%c:%s", RR95_DRIVE_LETTER, native);
    for (char *p = windows; *p; ++p) {
        if (*p == '/') *p = '\\';
    }
    if (!MultiByteToWideChar(CP_UTF8, 0, windows, -1, path, MAX_PATH)) {
        path[0] = 0;
        return E_FAIL;
    }
    return S_OK;
}

BOOL WINAPI SHGetSpecialFolderPathA(HWND hwnd, LPSTR path, int folder, BOOL create)
{
    (void)create;
    if (!path) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    HRESULT result = SHGetFolderPathA(hwnd, folder, NULL, SHGFP_TYPE_CURRENT, path);
    return SUCCEEDED(result);
}

BOOL WINAPI SHGetSpecialFolderPathW(HWND hwnd, LPWSTR path, int folder, BOOL create)
{
    (void)create;
    if (!path) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    HRESULT result = SHGetFolderPathW(hwnd, folder, NULL, SHGFP_TYPE_CURRENT, path);
    return SUCCEEDED(result);
}

int WINAPI SHCreateDirectoryExA(HWND hwnd, LPCSTR path, LPSECURITY_ATTRIBUTES security)
{
    (void)hwnd, (void)security;
    if (!path || !*path) return ERROR_BAD_PATHNAME;
    char native[4096];
    if (!rr95_native_path_for_create(path, native, sizeof native)) {
        return (int)rr95_error_from_errno(errno);
    }
    struct stat info;
    if (!stat(native, &info)) {
        if (S_ISDIR(info.st_mode)) rr95_place_folder(native);
        return S_ISDIR(info.st_mode) ? ERROR_ALREADY_EXISTS : ERROR_FILE_EXISTS;
    }
    char partial[4096];
    snprintf(partial, sizeof partial, "%s", native);
    for (char *p = partial + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = 0;
        if (mkdir(partial, 0777) && errno != EEXIST) {
            int error = (int)rr95_error_from_errno(errno);
            *p = '/';
            return error;
        }
        *p = '/';
    }
    if (mkdir(partial, 0777)) {
        if (errno == EEXIST) {
            return !stat(partial, &info) && S_ISDIR(info.st_mode) ? ERROR_ALREADY_EXISTS : ERROR_FILE_EXISTS;
        }
        return (int)rr95_error_from_errno(errno);
    }
    rr95_place_folder(native);
    return ERROR_SUCCESS;
}

int WINAPI SHCreateDirectoryExW(HWND hwnd, LPCWSTR path, LPSECURITY_ATTRIBUTES security)
{
    UTF8_NAMES;
    if (!path || !*path) return ERROR_BAD_PATHNAME;
    char utf8[4096];
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof utf8, NULL, NULL)) return ERROR_BAD_PATHNAME;
    return SHCreateDirectoryExA(hwnd, utf8, security);
}


/* The known folder identifiers that have a folder here. Weak, so a program linking its own copy wins. */
RR95_WEAK const GUID FOLDERID_Desktop = {0xB4BFCC3A, 0xDB2C, 0x424C, {0xB0, 0x29, 0x7F, 0xE9, 0x9A, 0x87, 0xC6, 0x41}};
RR95_WEAK const GUID FOLDERID_Documents = {0xFDD39AD0, 0x238F, 0x46AF, {0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7}};
RR95_WEAK const GUID FOLDERID_RoamingAppData = {0x3EB685DB, 0x65F9, 0x4CF6, {0xA0, 0x3A, 0xE3, 0xEF, 0x65, 0x72, 0x9F, 0x3D}};
RR95_WEAK const GUID FOLDERID_LocalAppData = {0xF1B32785, 0x6FBA, 0x4FCF, {0x9D, 0x55, 0x7B, 0x8E, 0x7F, 0x15, 0x70, 0x91}};
RR95_WEAK const GUID FOLDERID_LocalAppDataLow = {0xA520A1A4, 0x1780, 0x4FF6, {0xBD, 0x18, 0x16, 0x73, 0x43, 0xC5, 0xAF, 0x16}};
RR95_WEAK const GUID FOLDERID_ProgramData = {0x62AB5D82, 0xFDC1, 0x4DC3, {0xA9, 0xDD, 0x07, 0x0D, 0x1D, 0x49, 0x5D, 0x97}};
RR95_WEAK const GUID FOLDERID_Profile = {0x5E6C858F, 0x0E22, 0x4760, {0x9A, 0xFE, 0xEA, 0x33, 0x17, 0xB6, 0x71, 0x73}};

static bool same_folder_id(const GUID *a, const GUID *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

/* The path is allocated with CoTaskMemAlloc for the caller to free with CoTaskMemFree, as Windows does. */
HRESULT WINAPI SHGetKnownFolderPath(REFKNOWNFOLDERID rfid, DWORD flags, HANDLE token, PWSTR *path)
{
    if (!path) return E_INVALIDARG;
    *path = NULL;
    if (!rfid) return E_INVALIDARG;
    int csidl;
    if (same_folder_id(rfid, &FOLDERID_Desktop)) csidl = CSIDL_DESKTOP;
    else if (same_folder_id(rfid, &FOLDERID_Documents)) csidl = CSIDL_PERSONAL;
    else if (same_folder_id(rfid, &FOLDERID_RoamingAppData)) csidl = CSIDL_APPDATA;
    else if (same_folder_id(rfid, &FOLDERID_LocalAppData)) csidl = CSIDL_LOCAL_APPDATA;
    else if (same_folder_id(rfid, &FOLDERID_LocalAppDataLow)) csidl = CSIDL_LOCAL_APPDATA;
    else if (same_folder_id(rfid, &FOLDERID_ProgramData)) csidl = CSIDL_COMMON_APPDATA;
    else if (same_folder_id(rfid, &FOLDERID_Profile)) csidl = CSIDL_PROFILE;
    else return E_INVALIDARG;
    if (flags & KF_FLAG_CREATE) csidl |= CSIDL_FLAG_CREATE;
    WCHAR buffer[MAX_PATH];
    HRESULT result = SHGetFolderPathW(NULL, csidl, token, SHGFP_TYPE_CURRENT, buffer);
    if (FAILED(result)) return result;
    size_t length = 0;
    while (buffer[length]) ++length;
    WCHAR *copy = CoTaskMemAlloc((length + 1) * sizeof(WCHAR));
    if (!copy) return E_OUTOFMEMORY;
    memcpy(copy, buffer, (length + 1) * sizeof(WCHAR));
    *path = copy;
    return S_OK;
}

/* The kit has no shell item lists (PIDLs), so no PIDL names a file system path. */
BOOL WINAPI SHGetPathFromIDListA(PCIDLIST_ABSOLUTE pidl, LPSTR path)
{
    if (path) path[0] = 0;
    SetLastError(pidl ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER);
    return FALSE;
}

BOOL WINAPI SHGetPathFromIDListW(PCIDLIST_ABSOLUTE pidl, LPWSTR path)
{
    if (path) path[0] = 0;
    SetLastError(pidl ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER);
    return FALSE;
}
