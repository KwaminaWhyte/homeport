#include "folder_names.h"
#include "kernel_files.h"

#include <stdio.h>
#include <string.h>

typedef struct RRFind {
    RRObject base;
    RRNames names;
    char folder[4096];
    char pattern[512];
    bool wide;
} RRFind;

static void find_destroy(RRObject *object)
{
    RRFind *find = (RRFind *)object;
    rr95_names_free(&find->names);
}

static bool find_next_entry(RRFind *find, struct stat *info, char *name, size_t size)
{
    const char *entry;
    while ((entry = rr95_names_next(&find->names))) {
        if (!rr95_wild_match(find->pattern, entry)) continue;
        char full[8192];
        snprintf(full, sizeof full, "%s/%s", find->folder, entry);
        if (stat(full, info)) continue;
        snprintf(name, size, "%s", entry);
        return true;
    }
    return false;
}

static void fill_find_data(const char *folder, const char *name, const struct stat *info, WIN32_FIND_DATAA *data)
{
    memset(data, 0, sizeof *data);
    char full[8192];
    snprintf(full, sizeof full, "%s/%s", folder, name);
    data->dwFileAttributes = rr95_attributes_of(full, info);
    rr95_filetime_from_unix(info->st_ctim.tv_sec, info->st_ctim.tv_nsec, &data->ftCreationTime);
    rr95_filetime_from_unix(info->st_atim.tv_sec, info->st_atim.tv_nsec, &data->ftLastAccessTime);
    rr95_filetime_from_unix(info->st_mtim.tv_sec, info->st_mtim.tv_nsec, &data->ftLastWriteTime);
    if (!S_ISDIR(info->st_mode)) {
        data->nFileSizeHigh = (DWORD)((uint64_t)info->st_size >> 32);
        data->nFileSizeLow = (DWORD)info->st_size;
    }
    if (!rr95_program_text(name, data->cFileName, sizeof data->cFileName)) {
        snprintf(data->cFileName, sizeof data->cFileName, "%s", name);
    }
}

static HANDLE find_first(const char *pattern_utf8, struct stat *info, char *name, size_t size, RRFind **out)
{
    UTF8_NAMES;
    char text[4096];
    snprintf(text, sizeof text, "%s", pattern_utf8);
    for (char *p = text; *p; ++p) {
        if (*p == '\\') *p = '/';
    }
    char *slash = strrchr(text, '/');
    char *mask = slash ? slash + 1 : text;
    char folder_part[4096];
    if (slash) {
        size_t length = (size_t)(slash - text);
        memcpy(folder_part, text, length);
        folder_part[length] = 0;
        if (!length || (length == 2 && folder_part[1] == ':')) strcat(folder_part, "/");
    } else {
        strcpy(folder_part, ".");
    }
    if (!*mask) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    RRFind *find = rr95_object_new(sizeof *find, RR_OBJECT_FIND, find_destroy);
    if (!find) return INVALID_HANDLE_VALUE;
    if (!rr95_native_path(folder_part, find->folder, sizeof find->folder)) {
        rr95_object_release(&find->base);
        SetLastError(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (strlen(mask) >= sizeof find->pattern) {
        rr95_object_release(&find->base);
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    memcpy(find->pattern, mask, strlen(mask) + 1);
    if (!rr95_names_read(&find->names, find->folder)) {
        int error = errno;
        rr95_object_release(&find->base);
        SetLastError(error == ENOENT || error == ENOTDIR ? ERROR_PATH_NOT_FOUND : rr95_error_from_errno(error));
        return INVALID_HANDLE_VALUE;
    }
    if (!find_next_entry(find, info, name, size)) {
        rr95_object_release(&find->base);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    *out = find;
    return find;
}

HANDLE WINAPI FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data)
{
    char utf8[4096];
    if (!pattern || !data || !rr95_native_utf8(pattern, utf8, sizeof utf8)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    struct stat info;
    char name[1024];
    RRFind *find = NULL;
    HANDLE handle = find_first(utf8, &info, name, sizeof name, &find);
    if (handle != INVALID_HANDLE_VALUE) fill_find_data(find->folder, name, &info, data);
    return handle;
}

BOOL WINAPI FindNextFileA(HANDLE handle, LPWIN32_FIND_DATAA data)
{
    RRFind *find = (RRFind *)rr95_object_from(handle, RR_OBJECT_FIND);
    if (!find || !data) {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    struct stat info;
    char name[1024];
    if (!find_next_entry(find, &info, name, sizeof name)) {
        SetLastError(ERROR_NO_MORE_FILES);
        return FALSE;
    }
    fill_find_data(find->folder, name, &info, data);
    return TRUE;
}

static void wide_find_data(const WIN32_FIND_DATAA *narrow, const char *name, WIN32_FIND_DATAW *data)
{
    memset(data, 0, sizeof *data);
    data->dwFileAttributes = narrow->dwFileAttributes;
    data->ftCreationTime = narrow->ftCreationTime;
    data->ftLastAccessTime = narrow->ftLastAccessTime;
    data->ftLastWriteTime = narrow->ftLastWriteTime;
    data->nFileSizeHigh = narrow->nFileSizeHigh;
    data->nFileSizeLow = narrow->nFileSizeLow;
    MultiByteToWideChar(CP_UTF8, 0, name, -1, data->cFileName, MAX_PATH);
}

HANDLE WINAPI FindFirstFileW(LPCWSTR pattern, LPWIN32_FIND_DATAW data)
{
    UTF8_NAMES;
    char utf8[4096];
    if (!pattern || !data || !WideCharToMultiByte(CP_UTF8, 0, pattern, -1, utf8, sizeof utf8, NULL, NULL)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    struct stat info;
    char name[1024];
    RRFind *find = NULL;
    HANDLE handle = find_first(utf8, &info, name, sizeof name, &find);
    if (handle != INVALID_HANDLE_VALUE) {
        WIN32_FIND_DATAA narrow;
        fill_find_data(find->folder, name, &info, &narrow);
        wide_find_data(&narrow, name, data);
        find->wide = true;
    }
    return handle;
}

BOOL WINAPI FindNextFileW(HANDLE handle, LPWIN32_FIND_DATAW data)
{
    RRFind *find = (RRFind *)rr95_object_from(handle, RR_OBJECT_FIND);
    if (!find || !data) {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    struct stat info;
    char name[1024];
    if (!find_next_entry(find, &info, name, sizeof name)) {
        SetLastError(ERROR_NO_MORE_FILES);
        return FALSE;
    }
    WIN32_FIND_DATAA narrow;
    fill_find_data(find->folder, name, &info, &narrow);
    wide_find_data(&narrow, name, data);
    return TRUE;
}

BOOL WINAPI FindClose(HANDLE handle)
{
    RRFind *find = (RRFind *)rr95_object_from(handle, RR_OBJECT_FIND);
    if (!find) {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    rr95_object_release(&find->base);
    return TRUE;
}
