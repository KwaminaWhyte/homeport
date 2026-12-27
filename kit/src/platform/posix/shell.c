#include "internal.h"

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
    return ERROR_SUCCESS;
}
