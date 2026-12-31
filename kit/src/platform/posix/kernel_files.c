#include "console.h"
#include "file_locks.h"
#include "kernel_files.h"
#include "pipes.h"
#include "places.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>

DWORD rr95_error_from_errno(int error)
{
    switch (error) {
    case 0: return ERROR_SUCCESS;
    case ENOENT: return ERROR_FILE_NOT_FOUND;
    case ENOTDIR: return ERROR_PATH_NOT_FOUND;
    case EACCES:
    case EPERM:
    case EROFS:
    case EISDIR: return ERROR_ACCESS_DENIED;
    case EEXIST: return ERROR_ALREADY_EXISTS;
    case ENOSPC: return ERROR_DISK_FULL;
    case EMFILE:
    case ENFILE: return ERROR_TOO_MANY_OPEN_FILES;
    case ENAMETOOLONG: return ERROR_FILENAME_EXCED_RANGE;
    case ENOTEMPTY: return ERROR_DIR_NOT_EMPTY;
    case EBUSY: return ERROR_BUSY;
    case ENOMEM: return ERROR_NOT_ENOUGH_MEMORY;
    case EINVAL: return ERROR_INVALID_PARAMETER;
    case EBADF: return ERROR_INVALID_HANDLE;
    case EXDEV: return ERROR_NOT_SAME_DEVICE;
    case EAGAIN: return ERROR_SHARING_VIOLATION;
    default: return ERROR_GEN_FAILURE;
    }
}

void rr95_set_errno_error(int error)
{
    SetLastError(rr95_error_from_errno(error));
}

static void set_missing_error(const char *native)
{
    char parent[4096];
    snprintf(parent, sizeof parent, "%s", native);
    char *slash = strrchr(parent, '/');
    if (slash && slash != parent) {
        *slash = 0;
        struct stat info;
        if (stat(parent, &info) || !S_ISDIR(info.st_mode)) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            return;
        }
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
}

void rr95_set_path_error(const char *native, int error)
{
    if (error == ENOENT) set_missing_error(native);
    else rr95_set_errno_error(error);
}

void rr95_filetime_from_unix(int64_t seconds, long nanoseconds, FILETIME *out)
{
    uint64_t ticks = (uint64_t)(seconds + 11644473600LL) * 10000000u + (uint64_t)nanoseconds / 100u;
    out->dwLowDateTime = (DWORD)ticks;
    out->dwHighDateTime = (DWORD)(ticks >> 32);
}

int64_t rr95_unix_from_filetime(const FILETIME *time)
{
    uint64_t ticks = ((uint64_t)time->dwHighDateTime << 32) | time->dwLowDateTime;
    return (int64_t)(ticks / 10000000u) - 11644473600LL;
}

DWORD rr95_attributes_of(const char *native, const struct stat *info)
{
    DWORD attributes = 0;
    if (S_ISDIR(info->st_mode)) attributes |= FILE_ATTRIBUTE_DIRECTORY;
    if (access(native, W_OK) && errno == EACCES) attributes |= FILE_ATTRIBUTE_READONLY;
    uint32_t stored;
    if (rr95_host_get_attribute(native, ATTRIBUTE_XATTR, &stored, sizeof stored) == (ssize_t)sizeof stored) {
        attributes |= stored & STORED_ATTRIBUTES;
    } else if (!S_ISDIR(info->st_mode)) {
        attributes |= FILE_ATTRIBUTE_ARCHIVE;
    }
    return attributes ? attributes : FILE_ATTRIBUTE_NORMAL;
}

/* Windows share modes between this process's open handles: a handle's share mode limits what
 * later opens, renames and deletes of the same file may do, and the other way round. */
static pthread_mutex_t share_mutex = PTHREAD_MUTEX_INITIALIZER;
static RRFile *open_files;

static unsigned access_bits(DWORD desired)
{
    unsigned bits = 0;
    if (desired & (GENERIC_READ | GENERIC_ALL | GENERIC_EXECUTE | FILE_READ_DATA | FILE_EXECUTE)) {
        bits |= RR95_ACCESS_READ;
    }
    if (desired & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA)) bits |= RR95_ACCESS_WRITE;
    if (desired & (GENERIC_ALL | DELETE)) bits |= RR95_ACCESS_DELETE;
    return bits;
}

static bool share_conflict(dev_t device, ino_t inode, unsigned access, DWORD share)
{
    for (RRFile *file = open_files; file; file = file->next_open) {
        if (file->device != device || file->inode != inode) continue;
        if (((access & RR95_ACCESS_READ) && !(file->share & FILE_SHARE_READ)) ||
            ((access & RR95_ACCESS_WRITE) && !(file->share & FILE_SHARE_WRITE)) ||
            ((access & RR95_ACCESS_DELETE) && !(file->share & FILE_SHARE_DELETE)) ||
            ((file->access & RR95_ACCESS_READ) && !(share & FILE_SHARE_READ)) ||
            ((file->access & RR95_ACCESS_WRITE) && !(share & FILE_SHARE_WRITE)) ||
            ((file->access & RR95_ACCESS_DELETE) && !(share & FILE_SHARE_DELETE))) {
            return true;
        }
    }
    return false;
}

bool rr95_share_permits(const char *native, unsigned access, DWORD share)
{
    struct stat info;
    if (!native || stat(native, &info)) return true;
    pthread_mutex_lock(&share_mutex);
    bool conflict = share_conflict(info.st_dev, info.st_ino, access, share);
    pthread_mutex_unlock(&share_mutex);
    return !conflict;
}

static void file_destroy(RRObject *object)
{
    RRFile *file = (RRFile *)object;
    pthread_mutex_lock(&share_mutex);
    for (RRFile **link = &open_files; *link; link = &(*link)->next_open) {
        if (*link == file) {
            *link = file->next_open;
            break;
        }
    }
    pthread_mutex_unlock(&share_mutex);
    rr95_unlock_file_ranges(file);
    if (file->fd >= 0) close(file->fd);
    if (file->delete_on_close) unlink(file->path);
}

/* Lists a new handle under share_mutex, after its descriptor is open. */
static void list_open_file(RRFile *file, DWORD desired, DWORD share)
{
    struct stat info;
    if (fstat(file->fd, &info)) return;
    file->device = info.st_dev;
    file->inode = info.st_ino;
    file->access = access_bits(desired);
    file->share = share;
    file->next_open = open_files;
    open_files = file;
}

RRFile *rr95_file_from(HANDLE handle)
{
    RRFile *file = (RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    if (!file) SetLastError(ERROR_INVALID_HANDLE);
    return file;
}

int rr95_file_descriptor(HANDLE handle)
{
    RRFile *file = (RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    return file ? file->fd : -1;
}

/* A handle for a file that a C library opened. It shares the place in the file, and is closed by itself. */
HANDLE rr95_descriptor_handle(int descriptor)
{
    const int fd = fcntl(descriptor, F_DUPFD_CLOEXEC, 3); /* not one of the standard ones, when they are closed */
    RRFile *file = fd < 0 ? NULL : rr95_object_new(sizeof *file, RR_OBJECT_FILE, file_destroy);
    if (!file) {
        if (fd >= 0) close(fd);
        return SetLastError(ERROR_INVALID_HANDLE), INVALID_HANDLE_VALUE;
    }
    file->fd = fd;
    if (fcntl(fd, F_GETPATH, file->path)) file->path[0] = 0;
    return file;
}

static HANDLE open_file(const char *native, DWORD desired, DWORD disposition, DWORD flags, DWORD share);

static HANDLE create_file(const char *native, DWORD desired, DWORD disposition, DWORD flags, DWORD share)
{
    pthread_mutex_lock(&share_mutex);
    struct stat info;
    unsigned wanted = access_bits(desired);
    if (disposition == CREATE_ALWAYS || disposition == TRUNCATE_EXISTING) wanted |= RR95_ACCESS_WRITE;
    if (!stat(native, &info) && share_conflict(info.st_dev, info.st_ino, wanted, share)) {
        pthread_mutex_unlock(&share_mutex);
        SetLastError(ERROR_SHARING_VIOLATION);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE handle = open_file(native, desired, disposition, flags, share);
    pthread_mutex_unlock(&share_mutex);
    return handle;
}

static HANDLE open_file(const char *native, DWORD desired, DWORD disposition, DWORD flags, DWORD share)
{
    struct stat info;
    bool existed = stat(native, &info) == 0;
    if (existed && S_ISDIR(info.st_mode)) {
        if (!(flags & FILE_FLAG_BACKUP_SEMANTICS) || disposition == CREATE_NEW || disposition == CREATE_ALWAYS ||
            disposition == TRUNCATE_EXISTING) {
            SetLastError(ERROR_ACCESS_DENIED);
            return INVALID_HANDLE_VALUE;
        }
        bool writes = desired & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA);
        if (writes && access(native, W_OK)) {
            rr95_set_errno_error(errno);
            return INVALID_HANDLE_VALUE;
        }
        int fd = open(native, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd < 0) {
            rr95_set_errno_error(errno);
            return INVALID_HANDLE_VALUE;
        }
        RRFile *file = rr95_object_new(sizeof *file, RR_OBJECT_FILE, file_destroy);
        if (!file) {
            close(fd);
            return INVALID_HANDLE_VALUE;
        }
        file->fd = fd;
        file->directory = true;
        snprintf(file->path, sizeof file->path, "%s", native);
        list_open_file(file, desired, share);
        SetLastError(ERROR_SUCCESS);
        return file;
    }
    bool reads = desired & (GENERIC_READ | GENERIC_ALL | FILE_READ_DATA);
    bool writes = desired & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA | DELETE);
    int mode = reads && writes ? O_RDWR : writes ? O_WRONLY : O_RDONLY;
    if ((desired & FILE_APPEND_DATA) && !(desired & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA))) mode |= O_APPEND;
    switch (disposition) {
    case CREATE_NEW: mode |= O_CREAT | O_EXCL; break;
    case CREATE_ALWAYS: mode |= O_CREAT | O_TRUNC; break;
    case OPEN_EXISTING: break;
    case OPEN_ALWAYS: mode |= O_CREAT; break;
    case TRUNCATE_EXISTING: mode |= O_TRUNC; break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    if ((mode & (O_CREAT | O_TRUNC)) && (mode & O_ACCMODE) == O_RDONLY) mode = (mode & ~O_ACCMODE) | O_RDWR;
    int fd = open(native, mode | O_CLOEXEC, 0666);
    if (fd < 0) {
        int error = errno;
        if (error == EEXIST) SetLastError(ERROR_FILE_EXISTS);
        else rr95_set_path_error(native, error);
        return INVALID_HANDLE_VALUE;
    }
    RRFile *file = rr95_object_new(sizeof *file, RR_OBJECT_FILE, file_destroy);
    if (!file) {
        close(fd);
        return INVALID_HANDLE_VALUE;
    }
    file->fd = fd;
    file->delete_on_close = (flags & FILE_FLAG_DELETE_ON_CLOSE) != 0;
    snprintf(file->path, sizeof file->path, "%s", native);
    list_open_file(file, desired | (file->delete_on_close ? DELETE : 0), share);
    if (((mode & O_ACCMODE) != O_RDONLY) && !file->delete_on_close) rr95_place_file(native);
    SetLastError(existed && (disposition == CREATE_ALWAYS || disposition == OPEN_ALWAYS) ? ERROR_ALREADY_EXISTS
                                                                                       : ERROR_SUCCESS);
    return file;
}

HANDLE WINAPI rr95_native_CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                      DWORD disposition, DWORD flags, HANDLE template_file);
HANDLE WINAPI rr95_native_CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                      DWORD disposition, DWORD flags, HANDLE template_file)
{
    (void)security;
    (void)template_file;
    char native[4096];
    const int console = path ? kit_console_named(path) : 0;
    if (console) return kit_console_handle(console);
    if (!path || !rr95_native_path(path, native, sizeof native)) {
        SetLastError(path ? ERROR_PATH_NOT_FOUND : ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    return create_file(native, access, disposition, flags, share);
}

RR95_WEAK HANDLE WINAPI CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                    DWORD disposition, DWORD flags, HANDLE template_file)
{
    return rr95_native_CreateFileA(path, access, share, security, disposition, flags, template_file);
}

bool rr95_narrow_path(LPCWSTR wide, char *out, size_t size)
{
    char utf8[4096];
    if (!wide || !WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof utf8, NULL, NULL)) return false;
    return rr95_native_path(utf8, out, size);
}

HANDLE WINAPI CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                          DWORD flags, HANDLE template_file)
{
    UTF8_NAMES;
    (void)security;
    (void)template_file;
    char native[4096];
    const int console = path && WideCharToMultiByte(CP_UTF8, 0, path, -1, native, sizeof native, NULL, NULL) ? kit_console_named(native) : 0;
    if (console) return kit_console_handle(console);
    if (!rr95_narrow_path(path, native, sizeof native)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return create_file(native, access, disposition, flags, share);
}

BOOL WINAPI ReadFile(HANDLE handle, LPVOID buffer, DWORD bytes, LPDWORD read_count, LPOVERLAPPED overlapped)
{
    RRFile *file = rr95_file_from(handle);
    if (read_count) *read_count = 0;
    if (!file) return FALSE;
    if (file->directory) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (rr95_descriptor_is_pipe(file->fd)) {
        DWORD moved = 0;
        const BOOL good = rr95_pipe_read(file->fd, buffer, bytes, &moved);
        if (read_count) *read_count = moved;
        if (overlapped) overlapped->Internal = 0, overlapped->InternalHigh = moved;
        if (good && overlapped && overlapped->hEvent) SetEvent(overlapped->hEvent);
        return good;
    }
    size_t done = 0;
    off_t offset = overlapped ? (off_t)(((uint64_t)overlapped->OffsetHigh << 32) | overlapped->Offset) : 0;
    while (done < bytes) {
        ssize_t got = overlapped ? pread(file->fd, (char *)buffer + done, bytes - done, offset + (off_t)done)
                                 : read(file->fd, (char *)buffer + done, bytes - done);
        if (got < 0) {
            if (errno == EINTR) continue;
            rr95_set_errno_error(errno);
            if (read_count) *read_count = (DWORD)done;
            return FALSE;
        }
        if (!got) break;
        done += (size_t)got;
        if (file->console) break; /* a line at a time */
    }
    if (read_count) *read_count = (DWORD)done;
    if (overlapped) {
        overlapped->Internal = 0;
        overlapped->InternalHigh = done;
        if (overlapped->hEvent) SetEvent(overlapped->hEvent);
    }
    return TRUE;
}

BOOL WINAPI WriteFile(HANDLE handle, LPCVOID buffer, DWORD bytes, LPDWORD written, LPOVERLAPPED overlapped)
{
    RRFile *file = rr95_file_from(handle);
    if (written) *written = 0;
    if (!file) return FALSE;
    if (file->console || rr95_descriptor_is_pipe(file->fd)) overlapped = NULL; /* it has no places, and write waits for room */
    size_t done = 0;
    off_t offset = overlapped ? (off_t)(((uint64_t)overlapped->OffsetHigh << 32) | overlapped->Offset) : 0;
    while (done < bytes) {
        ssize_t put = overlapped ? pwrite(file->fd, (const char *)buffer + done, bytes - done, offset + (off_t)done)
                                 : write(file->fd, (const char *)buffer + done, bytes - done);
        if (put < 0) {
            if (errno == EINTR) continue;
            if (errno == EPIPE) SetLastError(ERROR_BROKEN_PIPE);
            else rr95_set_errno_error(errno);
            if (written) *written = (DWORD)done;
            return FALSE;
        }
        done += (size_t)put;
    }
    if (written) *written = (DWORD)done;
    if (file->console) kit_console_shows(buffer, bytes);
    if (overlapped && overlapped->hEvent) SetEvent(overlapped->hEvent);
    return TRUE;
}

BOOL WINAPI FlushFileBuffers(HANDLE handle)
{
    RRFile *file = rr95_file_from(handle);
    if (!file) return FALSE;
    if (fsync(file->fd) && errno != EINVAL) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI GetFileSize(HANDLE handle, LPDWORD high)
{
    RRFile *file = rr95_file_from(handle);
    struct stat info;
    if (!file || fstat(file->fd, &info)) {
        if (file) rr95_set_errno_error(errno);
        return INVALID_FILE_SIZE;
    }
    if (high) *high = (DWORD)((uint64_t)info.st_size >> 32);
    SetLastError(ERROR_SUCCESS);
    return (DWORD)info.st_size;
}

BOOL WINAPI GetFileSizeEx(HANDLE handle, PLARGE_INTEGER size)
{
    RRFile *file = rr95_file_from(handle);
    struct stat info;
    if (!file || !size) return FALSE;
    if (fstat(file->fd, &info)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    size->QuadPart = (LONGLONG)info.st_size;
    return TRUE;
}

DWORD WINAPI SetFilePointer(HANDLE handle, LONG distance, PLONG distance_high, DWORD method)
{
    RRFile *file = rr95_file_from(handle);
    if (!file) return INVALID_SET_FILE_POINTER;
    int64_t move = distance_high ? (int64_t)(((uint64_t)(uint32_t)*distance_high << 32) | (uint32_t)distance)
                                 : (int64_t)distance;
    int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
    off_t position = lseek(file->fd, (off_t)move, whence);
    if (position < 0) {
        rr95_set_errno_error(errno == EINVAL ? EINVAL : errno);
        SetLastError(ERROR_NEGATIVE_SEEK);
        return INVALID_SET_FILE_POINTER;
    }
    if (distance_high) *distance_high = (LONG)((uint64_t)position >> 32);
    SetLastError(ERROR_SUCCESS);
    return (DWORD)position;
}

BOOL WINAPI SetFilePointerEx(HANDLE handle, LARGE_INTEGER distance, PLARGE_INTEGER position, DWORD method)
{
    RRFile *file = rr95_file_from(handle);
    if (!file) return FALSE;
    int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
    off_t moved = lseek(file->fd, (off_t)distance.QuadPart, whence);
    if (moved < 0) {
        SetLastError(ERROR_NEGATIVE_SEEK);
        return FALSE;
    }
    if (position) position->QuadPart = (LONGLONG)moved;
    return TRUE;
}

BOOL WINAPI SetEndOfFile(HANDLE handle)
{
    RRFile *file = rr95_file_from(handle);
    if (!file) return FALSE;
    off_t position = lseek(file->fd, 0, SEEK_CUR);
    if (position < 0 || ftruncate(file->fd, position)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI GetFileType(HANDLE handle)
{
    RRFile *file = (RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    struct stat info;
    if (!file || fstat(file->fd, &info)) return FILE_TYPE_UNKNOWN;
    if (file->console || S_ISCHR(info.st_mode)) return FILE_TYPE_CHAR;
    if (S_ISFIFO(info.st_mode) || S_ISSOCK(info.st_mode)) return FILE_TYPE_PIPE;
    return FILE_TYPE_DISK;
}

BOOL WINAPI GetFileTime(HANDLE handle, LPFILETIME creation, LPFILETIME access_time, LPFILETIME write_time)
{
    RRFile *file = rr95_file_from(handle);
    struct stat info;
    if (!file) return FALSE;
    if (fstat(file->fd, &info)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    if (creation) rr95_filetime_from_unix(info.st_ctim.tv_sec, info.st_ctim.tv_nsec, creation);
    if (access_time) rr95_filetime_from_unix(info.st_atim.tv_sec, info.st_atim.tv_nsec, access_time);
    if (write_time) rr95_filetime_from_unix(info.st_mtim.tv_sec, info.st_mtim.tv_nsec, write_time);
    return TRUE;
}

BOOL WINAPI SetFileTime(HANDLE handle, const FILETIME *creation, const FILETIME *access_time, const FILETIME *write_time)
{
    (void)creation;
    RRFile *file = rr95_file_from(handle);
    if (!file) return FALSE;
    struct timespec times[2] = {{0, UTIME_OMIT}, {0, UTIME_OMIT}};
    if (access_time) times[0] = (struct timespec){(time_t)rr95_unix_from_filetime(access_time), 0};
    if (write_time) times[1] = (struct timespec){(time_t)rr95_unix_from_filetime(write_time), 0};
    if (futimens(file->fd, times)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI GetFileInformationByHandle(HANDLE handle, LPBY_HANDLE_FILE_INFORMATION out)
{
    RRFile *file = rr95_file_from(handle);
    struct stat info;
    if (!file || !out) return FALSE;
    if (fstat(file->fd, &info)) {
        rr95_set_errno_error(errno);
        return FALSE;
    }
    memset(out, 0, sizeof *out);
    out->dwFileAttributes = rr95_attributes_of(file->path, &info);
    rr95_filetime_from_unix(info.st_ctim.tv_sec, info.st_ctim.tv_nsec, &out->ftCreationTime);
    rr95_filetime_from_unix(info.st_atim.tv_sec, info.st_atim.tv_nsec, &out->ftLastAccessTime);
    rr95_filetime_from_unix(info.st_mtim.tv_sec, info.st_mtim.tv_nsec, &out->ftLastWriteTime);
    out->dwVolumeSerialNumber = (DWORD)info.st_dev;
    out->nFileSizeHigh = (DWORD)((uint64_t)info.st_size >> 32);
    out->nFileSizeLow = (DWORD)info.st_size;
    out->nNumberOfLinks = (DWORD)info.st_nlink;
    out->nFileIndexHigh = (DWORD)((uint64_t)info.st_ino >> 32);
    out->nFileIndexLow = (DWORD)info.st_ino;
    return TRUE;
}

bool rr95_lockable_file(HANDLE handle, RRLockable *out)
{
    RRFile *file = rr95_file_from(handle);
    if (!file) return SetLastError(ERROR_INVALID_HANDLE), false;
    *out = (RRLockable){file, file->fd, file->directory, file->device, file->inode};
    return true;
}

BOOL WINAPI DeviceIoControl(HANDLE device, DWORD code, LPVOID in, DWORD in_size, LPVOID out, DWORD out_size,
                            LPDWORD returned, LPOVERLAPPED overlapped)
{
    (void)device;
    (void)code;
    (void)in;
    (void)in_size;
    (void)out;
    (void)out_size;
    (void)overlapped;
    if (returned) *returned = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI GetOverlappedResult(HANDLE file, LPOVERLAPPED overlapped, LPDWORD transferred, BOOL wait)
{
    (void)file;
    (void)wait;
    if (!overlapped) return FALSE;
    if (transferred) *transferred = (DWORD)overlapped->InternalHigh;
    return TRUE;
}

BOOL WINAPI CancelIo(HANDLE file)
{
    (void)file;
    return TRUE;
}
