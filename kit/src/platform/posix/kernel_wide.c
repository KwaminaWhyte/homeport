/* The 16-bit character forms of the file and environment calls that only have 8-bit versions
 * in kernel_files.c and kernel_misc.c. */
#include "internal.h"

#include <stddef.h>
#include <stdlib.h>

static bool wide_to_acp(const WCHAR *wide, char *out, size_t size)
{
    if (!wide || !out || !size) return false;
    return WideCharToMultiByte(CP_ACP, 0, wide, -1, out, (int)size, NULL, NULL) > 0;
}

static bool wide_to_utf8(const WCHAR *wide, char *out, size_t size)
{
    if (!wide || !out || !size) return false;
    return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)size, NULL, NULL) > 0;
}

DWORD WINAPI GetFullPathNameW(LPCWSTR path, DWORD size, LPWSTR buffer, LPWSTR *file_part)
{
    char narrow[4096], result[4096];
    if (!wide_to_acp(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_INVALID_NAME);
        return 0;
    }
    char *part = NULL;
    DWORD length = GetFullPathNameA(narrow, sizeof result, result, &part);
    if (!length) return 0;
    int needed = MultiByteToWideChar(CP_ACP, 0, result, -1, NULL, 0);
    if (!needed) return 0;
    if (!buffer || size < (DWORD)needed) return (DWORD)needed;
    if (!MultiByteToWideChar(CP_ACP, 0, result, -1, buffer, (int)size)) return 0;
    if (file_part) {
        if (!part) {
            *file_part = NULL;
        } else {
            int prefix = MultiByteToWideChar(CP_ACP, 0, result, (int)(part - result), NULL, 0);
            *file_part = buffer + prefix;
        }
    }
    return (DWORD)(needed - 1);
}

DWORD WINAPI GetCurrentDirectoryW(DWORD size, LPWSTR buffer)
{
    char current[4096];
    if (!GetCurrentDirectoryA(sizeof current, current)) return 0;
    int needed = MultiByteToWideChar(CP_ACP, 0, current, -1, NULL, 0);
    if (!needed) return 0;
    if (!buffer || size < (DWORD)needed) return (DWORD)needed;
    if (!MultiByteToWideChar(CP_ACP, 0, current, -1, buffer, (int)size)) return 0;
    return (DWORD)(needed - 1);
}

BOOL WINAPI SetCurrentDirectoryW(LPCWSTR path)
{
    char narrow[4096];
    if (!wide_to_acp(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return SetCurrentDirectoryA(narrow);
}

BOOL WINAPI MoveFileW(LPCWSTR from, LPCWSTR to)
{
    return MoveFileExW(from, to, MOVEFILE_COPY_ALLOWED);
}

BOOL WINAPI RemoveDirectoryW(LPCWSTR path)
{
    char narrow[4096];
    if (!wide_to_acp(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return RemoveDirectoryA(narrow);
}

UINT WINAPI GetDriveTypeW(LPCWSTR root)
{
    if (!root) return GetDriveTypeA(NULL);
    char narrow[4096];
    if (!wide_to_acp(root, narrow, sizeof narrow)) return DRIVE_UNKNOWN;
    return GetDriveTypeA(narrow);
}

DWORD WINAPI GetEnvironmentVariableW(LPCWSTR name, LPWSTR buffer, DWORD size)
{
    char narrow[1024];
    if (!name) {
        SetLastError(ERROR_ENVVAR_NOT_FOUND);
        return 0;
    }
    if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, sizeof narrow, NULL, NULL)) {
        SetLastError(ERROR_ENVVAR_NOT_FOUND);
        return 0;
    }
    const char *value = getenv(narrow);
    if (!value) {
        SetLastError(ERROR_ENVVAR_NOT_FOUND);
        return 0;
    }
    int needed = MultiByteToWideChar(CP_UTF8, 0, value, -1, NULL, 0);
    if (!needed) return 0;
    if (!buffer || size < (DWORD)needed) return (DWORD)needed;
    if (!MultiByteToWideChar(CP_UTF8, 0, value, -1, buffer, (int)size)) return 0;
    return (DWORD)(needed - 1);
}

BOOL WINAPI SetEnvironmentVariableW(LPCWSTR name, LPCWSTR value)
{
    char narrow_name[1024], narrow_value[32768];
    if (!name) return FALSE;
    if (!wide_to_utf8(name, narrow_name, sizeof narrow_name)) return FALSE;
    if (!value) return SetEnvironmentVariableA(narrow_name, NULL);
    if (!wide_to_utf8(value, narrow_value, sizeof narrow_value)) return FALSE;
    return SetEnvironmentVariableA(narrow_name, narrow_value);
}
