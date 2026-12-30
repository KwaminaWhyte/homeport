/* The 16-bit character forms of the file and environment calls that only have 8-bit versions
 * in kernel_files.c and kernel_misc.c. Paths are converted through UTF-8, as kernel_files.c does. */
#include "internal.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool wide_to_utf8(const WCHAR *wide, char *out, size_t size)
{
    if (!wide || !out || !size) return false;
    return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)size, NULL, NULL) > 0;
}

/* Text made by the A calls is Western code page bytes when it fits, and UTF-8 when it does not. A program of another page
 * gets UTF-8 here always. */
static int from_program_text(const char *text, WCHAR *out, int room)
{
    int made = MultiByteToWideChar(rr95_program_page(), MB_ERR_INVALID_CHARS, text, -1, out, room);
    if (!made) made = MultiByteToWideChar(CP_ACP, 0, text, -1, out, room);
    return made;
}

DWORD WINAPI GetFullPathNameW(LPCWSTR path, DWORD size, LPWSTR buffer, LPWSTR *file_part)
{
    UTF8_NAMES;
    char narrow[4096], result[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_INVALID_NAME);
        return 0;
    }
    char *part = NULL;
    DWORD length = GetFullPathNameA(narrow, sizeof result, result, &part);
    if (!length) return 0;
    WCHAR wide[4096];
    int needed = from_program_text(result, wide, 4096);
    if (needed <= 0) return 0;
    if (!buffer || size < (DWORD)needed) return (DWORD)needed;
    for (DWORD i = 0; i < (DWORD)needed; ++i) buffer[i] = wide[i];
    if (file_part) {
        if (!part) {
            *file_part = NULL;
        } else {
            WCHAR *last = NULL;
            for (DWORD i = 0; i < (DWORD)needed; ++i) {
                if (buffer[i] == '\\') last = buffer + i;
            }
            *file_part = last && last[1] ? last + 1 : NULL;
        }
    }
    return (DWORD)(needed - 1);
}

DWORD WINAPI GetCurrentDirectoryW(DWORD size, LPWSTR buffer)
{
    UTF8_NAMES;
    char current[4096];
    if (!GetCurrentDirectoryA(sizeof current, current)) return 0;
    WCHAR wide[4096];
    int needed = from_program_text(current, wide, 4096);
    if (needed <= 0) return 0;
    if (!buffer || size < (DWORD)needed) return (DWORD)needed;
    for (DWORD i = 0; i < (DWORD)needed; ++i) buffer[i] = wide[i];
    return (DWORD)(needed - 1);
}

BOOL WINAPI SetCurrentDirectoryW(LPCWSTR path)
{
    UTF8_NAMES;
    char narrow[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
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
    UTF8_NAMES;
    char narrow[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return RemoveDirectoryA(narrow);
}

BOOL WINAPI CopyFileW(LPCWSTR from, LPCWSTR to, BOOL fail_if_exists)
{
    UTF8_NAMES;
    char source[4096], target[4096];
    if (!wide_to_utf8(from, source, sizeof source) || !wide_to_utf8(to, target, sizeof target)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return CopyFileA(source, target, fail_if_exists);
}

BOOL WINAPI GetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID info)
{
    UTF8_NAMES;
    char narrow[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return GetFileAttributesExA(narrow, level, info);
}

BOOL WINAPI SetFileAttributesW(LPCWSTR path, DWORD attributes)
{
    UTF8_NAMES;
    char narrow[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return SetFileAttributesA(narrow, attributes);
}

UINT WINAPI GetDriveTypeW(LPCWSTR root)
{
    UTF8_NAMES;
    if (!root) return GetDriveTypeA(NULL);
    char narrow[4096];
    if (!wide_to_utf8(root, narrow, sizeof narrow)) return DRIVE_UNKNOWN;
    return GetDriveTypeA(narrow);
}

static bool windows_wide_path(const char *native, WCHAR *out, size_t room)
{
    WCHAR wide[4096];
    int count = MultiByteToWideChar(CP_UTF8, 0, native, -1, wide, 4096);
    if (count <= 0) return false;
    size_t length = (size_t)count - 1, at = 0;
    bool absolute = length && wide[0] == '/';
    if (absolute) {
        if (room < 3) return false;
        out[at++] = RR95_DRIVE_LETTER;
        out[at++] = ':';
    }
    if (at + length + 2 > room) return false;
    for (size_t i = 0; i < length; ++i) out[at++] = wide[i] == '/' ? '\\' : wide[i];
    if (!at || out[at - 1] != '\\') out[at++] = '\\';
    out[at] = 0;
    return true;
}

DWORD WINAPI GetTempPathW(DWORD size, LPWSTR buffer)
{
    const char *folder = getenv("TMPDIR");
    WCHAR text[4096];
    if (!windows_wide_path(folder && *folder ? folder : "/tmp", text, 4096)) return 0;
    size_t length = 0;
    while (text[length]) ++length;
    if (!buffer || length + 1 > size) return (DWORD)(length + 1);
    for (size_t i = 0; i <= length; ++i) buffer[i] = text[i];
    return (DWORD)length;
}

UINT WINAPI GetWindowsDirectoryW(LPWSTR buffer, UINT size)
{
    return GetTempPathW(size, buffer);
}

UINT WINAPI GetSystemDirectoryW(LPWSTR buffer, UINT size)
{
    return GetTempPathW(size, buffer);
}

UINT WINAPI GetSystemWindowsDirectoryW(LPWSTR buffer, UINT size)
{
    return GetTempPathW(size, buffer);
}

DWORD WINAPI GetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD size)
{
    UTF8_NAMES;
    char name[4096];
    DWORD count = GetModuleFileNameA(module, name, sizeof name);
    if (!count) return 0;
    if (!buffer || !size) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    WCHAR wide[4096];
    int made = from_program_text(name, wide, 4096);
    if (made <= 0) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return 0;
    }
    DWORD length = (DWORD)(made - 1);
    if (length >= size) {
        for (DWORD i = 0; i + 1 < size; ++i) buffer[i] = wide[i];
        buffer[size - 1] = 0;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return size;
    }
    for (DWORD i = 0; i <= length; ++i) buffer[i] = wide[i];
    return length;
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
    const char *own = kit_environment_name(narrow), *value = own ? getenv(own) : NULL;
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
    UTF8_NAMES;
    char narrow_name[1024], narrow_value[32768];
    if (!name) return FALSE;
    if (!wide_to_utf8(name, narrow_name, sizeof narrow_name)) return FALSE;
    if (!value) return SetEnvironmentVariableA(narrow_name, NULL);
    if (!wide_to_utf8(value, narrow_value, sizeof narrow_value)) return FALSE;
    return SetEnvironmentVariableA(narrow_name, narrow_value);
}

/* Environment expansion in 16-bit text, with the same rules as ExpandEnvironmentStringsA:
 * names are looked up as UTF-8, unknown or unterminated sequences are left alone, and the
 * return value counts the ending zero (whether or not the buffer was large enough). */
DWORD WINAPI ExpandEnvironmentStringsW(LPCWSTR source, LPWSTR destination, DWORD size)
{
    if (!source) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    WCHAR result[8192];
    size_t used = 0;
    for (const WCHAR *p = source; *p && used + 1 < sizeof result / sizeof *result;) {
        const WCHAR *end = NULL;
        if (*p == '%') {
            for (const WCHAR *q = p + 1; *q; ++q) {
                if (*q == '%') {
                    end = q;
                    break;
                }
            }
        }
        if (end && end > p + 1) {
            size_t count = (size_t)(end - p - 1);
            WCHAR name[256];
            if (count < sizeof name / sizeof *name) {
                for (size_t i = 0; i < count; ++i) name[i] = p[1 + i];
                name[count] = 0;
                char narrow[1024];
                if (WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, sizeof narrow, NULL, NULL)) {
                    const char *value = getenv(narrow);
                    WCHAR wide[4096];
                    int made = value ? MultiByteToWideChar(CP_UTF8, 0, value, -1, wide, (int)(sizeof wide / sizeof *wide)) : 0;
                    if (made > 0) {
                        for (int i = 0; i + 1 < made && used + 1 < sizeof result / sizeof *result; ++i) result[used++] = wide[i];
                        p = end + 1;
                        continue;
                    }
                }
            }
        }
        result[used++] = *p++;
    }
    result[used] = 0;
    if (!destination || used + 1 > size) return (DWORD)(used + 1);
    for (size_t i = 0; i <= used; ++i) destination[i] = result[i];
    return (DWORD)(used + 1);
}

/* The same texts as FormatMessageA's; source tables and insert arguments are not available in the kit. */
DWORD WINAPI FormatMessageW(DWORD flags, LPCVOID source, DWORD id, DWORD language, LPWSTR buffer, DWORD size,
                            va_list *args)
{
    (void)source;
    (void)language;
    (void)args;
    if (!buffer) return SetLastError(ERROR_INVALID_PARAMETER), 0; /* also when it is only the place for an answer */
    char text[512];
    if (!kit_message(flags, id, text, sizeof text)) return 0;
    WCHAR wide[512];
    size_t length = 0;
    for (const char *p = text; *p && length + 1 < sizeof wide / sizeof *wide; ++p) wide[length++] = (unsigned char)*p;
    wide[length] = 0;
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) {
        LPWSTR copy = LocalAlloc(LMEM_FIXED, (length + 1) * sizeof(WCHAR));
        if (!copy) return 0;
        memcpy(copy, wide, (length + 1) * sizeof(WCHAR));
        *(LPWSTR *)buffer = copy;
        return (DWORD)length;
    }
    if (length + 1 > size) return SetLastError(ERROR_INSUFFICIENT_BUFFER), 0;
    memcpy(buffer, wide, (length + 1) * sizeof(WCHAR));
    return (DWORD)length;
}

/* The extended character type calls. The kit's character tables cover CT_CTYPE1 (nls_types.c). */
BOOL WINAPI GetStringTypeExA(LCID locale, DWORD info, LPCSTR text, int count, LPWORD types)
{
    if (!text || !types) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return GetStringTypeA(locale, info, text, count, types);
}

BOOL WINAPI GetStringTypeExW(LCID locale, DWORD info, LPCWSTR text, int count, LPWORD types)
{
    (void)locale;
    if (!text || !types) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return GetStringTypeW(info, text, count, types);
}

/* The wide path-name calls resolve the same way as the 8-bit ones: every existing component is matched
 * on disk, keeping the name it was stored with. */
static DWORD widen_path_name(const char *text, LPWSTR buffer, DWORD size)
{
    WCHAR wide[4096];
    int made = from_program_text(text, wide, (int)(sizeof wide / sizeof *wide));
    if (made <= 0) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return 0;
    }
    DWORD length = (DWORD)(made - 1);
    if (!buffer || size <= length) return length + 1;
    for (DWORD i = 0; i <= length; ++i) buffer[i] = wide[i];
    return length;
}

DWORD WINAPI GetLongPathNameW(LPCWSTR path, LPWSTR buffer, DWORD size)
{
    UTF8_NAMES;
    char narrow[4096], result[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(path ? ERROR_PATH_NOT_FOUND : ERROR_INVALID_PARAMETER);
        return 0;
    }
    DWORD length = GetLongPathNameA(narrow, result, sizeof result);
    if (!length) return 0;
    if (length >= sizeof result) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    return widen_path_name(result, buffer, size);
}

DWORD WINAPI GetShortPathNameW(LPCWSTR path, LPWSTR buffer, DWORD size)
{
    UTF8_NAMES;
    char narrow[4096], result[4096];
    if (!wide_to_utf8(path, narrow, sizeof narrow)) {
        SetLastError(path ? ERROR_PATH_NOT_FOUND : ERROR_INVALID_PARAMETER);
        return 0;
    }
    DWORD length = GetShortPathNameA(narrow, result, sizeof result);
    if (!length) return 0;
    if (length >= sizeof result) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    return widen_path_name(result, buffer, size);
}

/* GetTempFileName with wide names. The host file systems have no 8.3 names, so the file name is the prefix
 * (up to three characters) and four hexadecimal digits with .tmp, and a unique value of zero makes the file. */
UINT WINAPI GetTempFileNameW(LPCWSTR path, LPCWSTR prefix, UINT unique, LPWSTR buffer)
{
    if (!path || !buffer) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    size_t path_length = 0;
    while (path[path_length]) ++path_length;
    if (!path_length || path_length + 1 + 3 + 8 + 1 > MAX_PATH) {
        SetLastError(path_length ? ERROR_FILENAME_EXCED_RANGE : ERROR_INVALID_PARAMETER);
        return 0;
    }
    WCHAR base[MAX_PATH];
    size_t used = 0;
    for (size_t i = 0; i < path_length; ++i) base[used++] = path[i];
    if (base[used - 1] != '\\' && base[used - 1] != '/') base[used++] = '\\';
    if (prefix) {
        for (size_t i = 0; i < 3 && prefix[i]; ++i) base[used++] = prefix[i];
    }
    static const WCHAR digits[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    static unsigned counter;
    UINT value = unique ? unique : (UINT)(GetTickCount() + ++counter) & 0xffff;
    for (unsigned tries = 0; tries < 0xffff; ++tries, value = (value + 1) & 0xffff) {
        if (!value) value = 1;
        WCHAR current[MAX_PATH];
        size_t at = used;
        for (size_t i = 0; i < used; ++i) current[i] = base[i];
        current[at++] = digits[(value >> 12) & 15];
        current[at++] = digits[(value >> 8) & 15];
        current[at++] = digits[(value >> 4) & 15];
        current[at++] = digits[value & 15];
        current[at++] = '.';
        current[at++] = 't';
        current[at++] = 'm';
        current[at++] = 'p';
        current[at] = 0;
        if (unique) {
            for (size_t i = 0; i <= at; ++i) buffer[i] = current[i];
            return value;
        }
        HANDLE file = CreateFileW(current, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            for (size_t i = 0; i <= at; ++i) buffer[i] = current[i];
            return value;
        }
        DWORD error = GetLastError();
        if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS) return 0;
    }
    return 0;
}
