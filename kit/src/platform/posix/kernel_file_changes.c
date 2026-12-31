#include "kernel_files.h"
#include "places.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system_alloc.h"

BOOL WINAPI DeleteFileA(LPCSTR path)
{
    NATIVE_OR_FAIL(path, native, FALSE);
    struct stat info;
    if (!stat(native, &info) && S_ISDIR(info.st_mode)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (access(native, W_OK) && errno == EACCES) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (!rr95_share_permits(native, RR95_ACCESS_DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)) {
        SetLastError(ERROR_SHARING_VIOLATION);
        return FALSE;
    }
    if (unlink(native)) {
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI DeleteFileW(LPCWSTR path)
{
    UTF8_NAMES;
    char utf8[4096];
    if (!path || !WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof utf8, NULL, NULL)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return DeleteFileA(utf8);
}

static bool copy_native(const char *from, const char *to, bool fail_if_exists)
{
    int in = open(from, O_RDONLY | O_CLOEXEC);
    if (in < 0) {
        rr95_set_path_error(from, errno);
        return false;
    }
    struct stat info;
    fstat(in, &info);
    int out = open(to, O_WRONLY | O_CREAT | O_CLOEXEC | (fail_if_exists ? O_EXCL : O_TRUNC), info.st_mode & 0777);
    if (out < 0) {
        int error = errno;
        close(in);
        if (error == EEXIST) SetLastError(ERROR_FILE_EXISTS);
        else rr95_set_path_error(to, error);
        return false;
    }
    char buffer[65536];
    bool ok = true;
    for (;;) {
        ssize_t got = read(in, buffer, sizeof buffer);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) {
            ok = got == 0;
            break;
        }
        for (ssize_t done = 0; done < got;) {
            ssize_t put = write(out, buffer + done, (size_t)(got - done));
            if (put < 0 && errno == EINTR) continue;
            if (put <= 0) {
                ok = false;
                break;
            }
            done += put;
        }
        if (!ok) break;
    }
    if (!ok) rr95_set_errno_error(errno);
    close(in);
    if (close(out)) ok = false;
    if (ok) rr95_place_file(to);
    return ok;
}

BOOL WINAPI CopyFileA(LPCSTR from, LPCSTR to, BOOL fail_if_exists)
{
    NATIVE_OR_FAIL(from, native_from, FALSE);
    NATIVE_OR_FAIL(to, native_to, FALSE);
    return copy_native(native_from, native_to, fail_if_exists != FALSE);
}

static BOOL move_native(const char *from, const char *to, DWORD flags)
{
    struct stat info;
    if (stat(from, &info)) {
        rr95_set_path_error(from, errno);
        return FALSE;
    }
    struct stat existing;
    bool target_exists = !stat(to, &existing);
    if ((flags & MOVEFILE_REPLACE_EXISTING) &&
        (S_ISDIR(info.st_mode) || (target_exists && S_ISDIR(existing.st_mode)))) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (target_exists && (flags & MOVEFILE_REPLACE_EXISTING) && access(to, W_OK) && errno == EACCES) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (!rr95_share_permits(from, RR95_ACCESS_DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE) ||
        (target_exists && !rr95_share_permits(to, RR95_ACCESS_DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE))) {
        SetLastError(ERROR_SHARING_VIOLATION);
        return FALSE;
    }
    if (!(flags & MOVEFILE_REPLACE_EXISTING)) {
        if (!link(from, to)) {
            unlink(from);
            rr95_place_file(to);
            return TRUE;
        }
        if (errno == EEXIST) {
            SetLastError(ERROR_ALREADY_EXISTS);
            return FALSE;
        }
        struct stat target;
        if (!lstat(to, &target)) {
            SetLastError(ERROR_ALREADY_EXISTS);
            return FALSE;
        }
    }
    if (!rename(from, to)) {
        if (!S_ISDIR(info.st_mode)) rr95_place_file(to);
        return TRUE;
    }
    if (errno == EXDEV && (flags & MOVEFILE_COPY_ALLOWED) && !S_ISDIR(info.st_mode)) {
        if (!copy_native(from, to, !(flags & MOVEFILE_REPLACE_EXISTING))) return FALSE;
        unlink(from);
        return TRUE;
    }
    rr95_set_path_error(to, errno);
    return FALSE;
}

BOOL WINAPI MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
{
    NATIVE_OR_FAIL(from, native_from, FALSE);
    NATIVE_OR_FAIL(to, native_to, FALSE);
    return move_native(native_from, native_to, flags);
}

BOOL WINAPI MoveFileA(LPCSTR from, LPCSTR to)
{
    return MoveFileExA(from, to, MOVEFILE_COPY_ALLOWED);
}

BOOL WINAPI MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags)
{
    UTF8_NAMES;
    char native_from[4096], native_to[4096];
    if (!rr95_narrow_path(from, native_from, sizeof native_from) || !rr95_narrow_path(to, native_to, sizeof native_to)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return move_native(native_from, native_to, flags);
}

/* The new file takes the place, the name and the attributes of the old one, which goes or becomes the backup. */
static BOOL replace_native(const char *old, const char *new, const char *backup)
{
    struct stat was, is, kept;
    if (stat(old, &was) || stat(new, &is)) {
        SetLastError(errno == ENOENT ? ERROR_FILE_NOT_FOUND : rr95_error_from_errno(errno));
        return FALSE;
    }
    const bool same = was.st_dev == is.st_dev && was.st_ino == is.st_ino;
    if (S_ISDIR(was.st_mode) || S_ISDIR(is.st_mode) || same || (access(old, W_OK) && errno == EACCES)) {
        SetLastError(same ? ERROR_SHARING_VIOLATION : ERROR_ACCESS_DENIED);
        return FALSE;
    }
    const DWORD all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    if (!rr95_share_permits(old, RR95_ACCESS_DELETE, all) || !rr95_share_permits(new, RR95_ACCESS_DELETE, all) ||
        (backup && !stat(backup, &kept) && !rr95_share_permits(backup, RR95_ACCESS_DELETE, all))) {
        SetLastError(ERROR_SHARING_VIOLATION);
        return FALSE;
    }
    const uint32_t stored = rr95_attributes_of(old, &was) & STORED_ATTRIBUTES;
    if (backup && rename(old, backup)) {
        SetLastError(1175); /* ERROR_UNABLE_TO_REMOVE_REPLACED: both files keep their names */
        return FALSE;
    }
    if (rename(new, old)) {
        const bool back = !backup || !rename(backup, old);
        SetLastError(back ? 1176 : 1177); /* ERROR_UNABLE_TO_MOVE_REPLACEMENT, and _2: the old one has the backup's name */
        return FALSE;
    }
    chmod(old, was.st_mode & 07777);
    rr95_host_set_attribute(old, ATTRIBUTE_XATTR, &stored, sizeof stored);
    return TRUE;
}

BOOL WINAPI ReplaceFileA(LPCSTR old, LPCSTR new, LPCSTR backup, DWORD flags, LPVOID exclude, LPVOID reserved)
{
    (void)flags, (void)exclude, (void)reserved;
    NATIVE_OR_FAIL(old, native_old, FALSE);
    NATIVE_OR_FAIL(new, native_new, FALSE);
    if (!backup) return replace_native(native_old, native_new, NULL);
    NATIVE_OR_FAIL(backup, native_backup, FALSE);
    return replace_native(native_old, native_new, native_backup);
}

BOOL WINAPI ReplaceFileW(LPCWSTR old, LPCWSTR new, LPCWSTR backup, DWORD flags, LPVOID exclude, LPVOID reserved)
{
    UTF8_NAMES;
    (void)flags, (void)exclude, (void)reserved;
    char native_old[4096], native_new[4096], native_backup[4096];
    if (!rr95_narrow_path(old, native_old, sizeof native_old) || !rr95_narrow_path(new, native_new, sizeof native_new) ||
        (backup && !rr95_narrow_path(backup, native_backup, sizeof native_backup))) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    return replace_native(native_old, native_new, backup ? native_backup : NULL);
}

BOOL WINAPI CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES security)
{
    (void)security;
    NATIVE_OR_FAIL(path, native, FALSE);
    if (mkdir(native, 0777)) {
        if (errno == EEXIST) rr95_place_folder(native);
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    rr95_place_folder(native);
    return TRUE;
}

BOOL WINAPI CreateDirectoryW(LPCWSTR path, LPSECURITY_ATTRIBUTES security)
{
    UTF8_NAMES;
    (void)security;
    char native[4096];
    if (!rr95_narrow_path(path, native, sizeof native)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    if (mkdir(native, 0777)) {
        if (errno == EEXIST) rr95_place_folder(native);
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    rr95_place_folder(native);
    return TRUE;
}

BOOL WINAPI RemoveDirectoryA(LPCSTR path)
{
    NATIVE_OR_FAIL(path, native, FALSE);
    if (!rr95_share_permits(native, RR95_ACCESS_DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)) {
        SetLastError(ERROR_SHARING_VIOLATION);
        return FALSE;
    }
    struct stat info; /* a link to a folder goes, and not what it leads to */
    const bool link = !lstat(native, &info) && S_ISLNK(info.st_mode) && !stat(native, &info) && S_ISDIR(info.st_mode);
    if (link ? unlink(native) : rmdir(native)) {
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    return TRUE;
}

static DWORD native_attributes(const char *native)
{
    struct stat info;
    if (stat(native, &info)) {
        rr95_set_path_error(native, errno);
        return INVALID_FILE_ATTRIBUTES;
    }
    return rr95_attributes_of(native, &info);
}

DWORD WINAPI GetFileAttributesA(LPCSTR path)
{
    NATIVE_OR_FAIL(path, native, INVALID_FILE_ATTRIBUTES);
    return native_attributes(native);
}

DWORD WINAPI GetFileAttributesW(LPCWSTR path)
{
    UTF8_NAMES;
    char native[4096];
    if (!rr95_narrow_path(path, native, sizeof native)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return INVALID_FILE_ATTRIBUTES;
    }
    return native_attributes(native);
}

BOOL WINAPI GetFileAttributesExA(LPCSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID out)
{
    NATIVE_OR_FAIL(path, native, FALSE);
    if (level != GetFileExInfoStandard || !out) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    struct stat info;
    if (stat(native, &info)) {
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    WIN32_FILE_ATTRIBUTE_DATA *data = out;
    data->dwFileAttributes = rr95_attributes_of(native, &info);
    rr95_filetime_from_unix(info.st_ctim.tv_sec, info.st_ctim.tv_nsec, &data->ftCreationTime);
    rr95_filetime_from_unix(info.st_atim.tv_sec, info.st_atim.tv_nsec, &data->ftLastAccessTime);
    rr95_filetime_from_unix(info.st_mtim.tv_sec, info.st_mtim.tv_nsec, &data->ftLastWriteTime);
    data->nFileSizeHigh = S_ISDIR(info.st_mode) ? 0 : (DWORD)((uint64_t)info.st_size >> 32);
    data->nFileSizeLow = S_ISDIR(info.st_mode) ? 0 : (DWORD)info.st_size;
    return TRUE;
}

BOOL WINAPI SetFileAttributesA(LPCSTR path, DWORD attributes)
{
    NATIVE_OR_FAIL(path, native, FALSE);
    struct stat info;
    if (stat(native, &info)) {
        rr95_set_path_error(native, errno);
        return FALSE;
    }
    mode_t mode = info.st_mode & 07777;
    mode_t final = attributes & FILE_ATTRIBUTE_READONLY ? mode & ~(mode_t)0222 : mode | S_IWUSR;
    if (chmod(native, mode | S_IWUSR)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    uint32_t stored = attributes & STORED_ATTRIBUTES;
    rr95_host_set_attribute(native, ATTRIBUTE_XATTR, &stored, sizeof stored);
    if (chmod(native, final)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    return TRUE;
}
