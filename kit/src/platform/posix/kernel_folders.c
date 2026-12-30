#include "kernel_files.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system_alloc.h"

static bool current_windows_directory(char *out, size_t size)
{
    char native[4096];
    return getcwd(native, sizeof native) && rr95_windows_path(native, out, size);
}

DWORD WINAPI GetFullPathNameA(LPCSTR path, DWORD size, LPSTR buffer, LPSTR *file_part)
{
    if (!path || !*path) {
        SetLastError(ERROR_INVALID_NAME);
        return 0;
    }
    char work[8192];
    char text[4096];
    snprintf(text, sizeof text, "%s", path);
    for (char *p = text; *p; ++p) {
        if (*p == '/') *p = '\\';
    }
    bool drive = ((text[0] | 0x20) >= 'a' && (text[0] | 0x20) <= 'z') && text[1] == ':';
    if (drive && text[2] == '\\') {
        snprintf(work, sizeof work, "%c:%s", text[0] & ~0x20, text + 2);
    } else if (text[0] == '\\' && text[1] != '\\') {
        snprintf(work, sizeof work, "%c:%s", RR95_DRIVE_LETTER, text);
    } else if (text[0] == '\\' && text[1] == '\\') {
        snprintf(work, sizeof work, "%s", text);
    } else {
        char current[4096];
        if (!current_windows_directory(current, sizeof current)) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            return 0;
        }
        const char *rest = drive ? text + 2 : text;
        size_t length = strlen(current);
        snprintf(work, sizeof work, "%s%s%s", current, length && kit_ends_in_slash(current) ? "" : "\\", rest);
    }
    char result[4096];
    size_t used = 0;
    const char *p = work;
    size_t root = 0;
    if (p[0] && p[1] == ':') {
        result[used++] = p[0];
        result[used++] = ':';
        p += 2;
        root = used;
    }
    while (*p) {
        while (*p == '\\') ++p;
        if (!*p) break;
        size_t count = 0;
        while (p[count] && p[count] != '\\') count += (size_t)kit_letter_size(p + count, 2);
        if (count == 1 && p[0] == '.') {
        } else if (count == 2 && p[0] == '.' && p[1] == '.') {
            result[used] = 0;
            const char *last = kit_last_slash(result + root, "\\");
            used = last ? (size_t)(last - result) : root;
        } else {
            if (used + count + 2 >= sizeof result) {
                SetLastError(ERROR_FILENAME_EXCED_RANGE);
                return 0;
            }
            result[used++] = '\\';
            memcpy(result + used, p, count);
            used += count;
        }
        p += count;
    }
    bool trailing = kit_ends_in_slash(text);
    if (used == root || trailing) result[used++] = '\\';
    result[used] = 0;
    if (used + 1 > size) return (DWORD)(used + 1);
    memcpy(buffer, result, used + 1);
    if (file_part) {
        char *last = kit_last_slash(buffer, "\\");
        *file_part = last && last[1] ? last + 1 : NULL;
    }
    return (DWORD)used;
}

DWORD WINAPI GetCurrentDirectoryA(DWORD size, LPSTR buffer)
{
    char current[4096];
    if (!current_windows_directory(current, sizeof current)) {
        rr95_set_errno_error(errno);
        return 0;
    }
    size_t length = strlen(current);
    if (!buffer || length + 1 > size) return (DWORD)(length + 1);
    memcpy(buffer, current, length + 1);
    return (DWORD)length;
}

BOOL WINAPI SetCurrentDirectoryA(LPCSTR path)
{
    NATIVE_OR_FAIL(path, native, FALSE);
    if (chdir(native)) {
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI GetTempPathA(DWORD size, LPSTR buffer)
{
    const char *folder = getenv("TMPDIR");
    char text[4096];
    if (!rr95_windows_path(folder && *folder ? folder : "/tmp", text, sizeof text - 1)) return 0;
    size_t length = strlen(text);
    if (!kit_ends_in_slash(text)) {
        text[length++] = '\\';
        text[length] = 0;
    }
    if (!buffer || length + 1 > size) return (DWORD)(length + 1);
    memcpy(buffer, text, length + 1);
    return (DWORD)length;
}

UINT WINAPI GetTempFileNameA(LPCSTR path, LPCSTR prefix, UINT unique, LPSTR buffer)
{
    static unsigned counter;
    UINT value = unique ? unique : (UINT)(GetTickCount() + ++counter) & 0xffff;
    /* Another program or an old file can hold a name, so try each of the 65535 in turn as Windows does. */
    for (unsigned tries = 0; tries < 0xffff; ++tries, value = (value + 1) & 0xffff) {
        if (!value) value = 1;
        snprintf(buffer, MAX_PATH, "%s%s%.3s%04X.tmp", path,
                 strlen(path) && path[strlen(path) - 1] == '\\' ? "" : "\\", prefix ? prefix : "", value);
        if (unique) return value;
        HANDLE file = CreateFileA(buffer, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            return value;
        }
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    }
    return 0;
}

UINT WINAPI GetDriveTypeA(LPCSTR root)
{
    if (!root || ((root[0] | 0x20) == (RR95_DRIVE_LETTER | 0x20) && root[1] == ':')) return DRIVE_FIXED;
    if (root[0] == '\\' || root[0] == '/') return DRIVE_FIXED;
    return DRIVE_NO_ROOT_DIR;
}

DWORD WINAPI GetLogicalDrives(void)
{
    return 1u << (RR95_DRIVE_LETTER - 'A');
}

DWORD WINAPI GetLogicalDriveStringsA(DWORD size, LPSTR buffer)
{
    if (size < 5) return 5;
    buffer[0] = RR95_DRIVE_LETTER;
    memcpy(buffer + 1, ":\\\0", 4);
    return 4;
}

BOOL WINAPI GetVolumeInformationA(LPCSTR root, LPSTR name, DWORD name_size, LPDWORD serial, LPDWORD max_component,
                                  LPDWORD flags, LPSTR fs_name, DWORD fs_name_size)
{
    (void)root;
    if (name && name_size) name[0] = 0;
    if (serial) *serial = 0x52523935;
    if (max_component) *max_component = 255;
    if (flags) *flags = 0;
    if (fs_name && fs_name_size) snprintf(fs_name, fs_name_size, "%s", "posix");
    return TRUE;
}

BOOL WINAPI GetDiskFreeSpaceA(LPCSTR root, LPDWORD sectors_per_cluster, LPDWORD bytes_per_sector,
                              LPDWORD free_clusters, LPDWORD total_clusters)
{
    (void)root;
    if (sectors_per_cluster) *sectors_per_cluster = 8;
    if (bytes_per_sector) *bytes_per_sector = 512;
    if (free_clusters) *free_clusters = 0x00ffffff;
    if (total_clusters) *total_clusters = 0x00ffffff;
    return TRUE;
}

UINT WINAPI GetWindowsDirectoryA(LPSTR buffer, UINT size)
{
    return GetTempPathA(size, buffer);
}

UINT WINAPI GetSystemDirectoryA(LPSTR buffer, UINT size)
{
    return GetTempPathA(size, buffer);
}
