/* LockFile and LockFileEx: ranges of a file that a handle keeps for itself, or shares with others that only read. A range is
 * unlocked as it was locked, through the same handle. The table answers for this program's own handles. Locks of the system on
 * the open file (F_OFD_SETLK) keep out other programs; unlike those of fcntl's older kind they do not end when another handle
 * for the same file is closed. */
#include "file_locks.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>

typedef struct RRLock {
    RRLockable file;
    uint64_t offset, length;
    bool alone;
    struct RRLock *next;
} RRLock;
static RRLock *locks;
static pthread_mutex_t locks_mutex = PTHREAD_MUTEX_INITIALIZER;

static uint64_t end_of(uint64_t offset, uint64_t length) { return length <= UINT64_MAX - offset ? offset + length : UINT64_MAX; }
static bool overlap(const RRLock *lock, uint64_t offset, uint64_t length)
{
    return offset < end_of(lock->offset, lock->length) && lock->offset < end_of(offset, length);
}
/* False when another program has the range. Where the system cannot lock, the table is all. */
static bool tell_system(const RRLock *lock, short type)
{
    if (lock->file.directory || lock->offset > INT64_MAX || !lock->length) return true;
    struct flock request = {0};
    request.l_type = type;
    request.l_whence = SEEK_SET;
    request.l_start = (off_t)lock->offset;
    request.l_len = end_of(lock->offset, lock->length) > INT64_MAX ? 0 : (off_t)lock->length; /* 0: to the end, however far */
    if (!fcntl(lock->file.fd, F_OFD_SETLK, &request)) return true;
    if (errno == EBADF && type == F_WRLCK) { /* a handle that only reads: at least nobody writes there */
        request.l_type = F_RDLCK;
        if (!fcntl(lock->file.fd, F_OFD_SETLK, &request)) return true;
    }
    return errno != EACCES && errno != EAGAIN;
}

/* A handle's locks may lie over each other, and the system has one kind for each byte: the exclusive ones have the last word. */
static void tell_again(const void *owner, uint64_t offset, uint64_t length)
{
    for (int alone = 0; alone < 2; ++alone) {
        for (const RRLock *lock = locks; lock; lock = lock->next) {
            if (lock->file.owner == owner && lock->alone == alone && overlap(lock, offset, length)) tell_system(lock, alone ? F_WRLCK : F_RDLCK);
        }
    }
}

static BOOL lock_range(HANDLE handle, uint64_t offset, uint64_t length, bool alone)
{
    RRLockable file;
    if (!rr95_lockable_file(handle, &file)) return FALSE;
    if (length && offset > UINT64_MAX - length) return SetLastError(ERROR_INVALID_LOCK_RANGE), FALSE;
    RRLock *new = malloc(sizeof *new);
    if (!new) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    *new = (RRLock){file, offset, length, alone, NULL};
    pthread_mutex_lock(&locks_mutex);
    bool possible = true, known = false; /* known: the system has all of the range from this handle already */
    for (const RRLock *lock = locks; lock && possible; lock = lock->next) {
        if (lock->file.device != file.device || lock->file.inode != file.inode || !overlap(lock, offset, length)) continue;
        possible = !alone && (!lock->alone || lock->file.owner == file.owner); /* only shared over shared, or over the handle's own */
        known |= lock->alone && lock->offset <= offset && end_of(offset, length) <= end_of(lock->offset, lock->length);
    }
    if (possible && !known) possible = tell_system(new, alone ? F_WRLCK : F_RDLCK);
    if (possible) {
        new->next = locks, locks = new;
        if (!alone && !known) tell_again(file.owner, offset, length);
    }
    pthread_mutex_unlock(&locks_mutex);
    if (possible) return TRUE;
    free(new);
    return SetLastError(ERROR_LOCK_VIOLATION), FALSE;
}

static BOOL unlock_range(HANDLE handle, uint64_t offset, uint64_t length)
{
    RRLockable file;
    if (!rr95_lockable_file(handle, &file)) return FALSE;
    pthread_mutex_lock(&locks_mutex);
    RRLock **found = NULL;
    for (RRLock **link = &locks; *link; link = &(*link)->next) {
        const RRLock *lock = *link;
        if (lock->file.owner != file.owner || lock->offset != offset || lock->length != length) continue;
        if (!found || lock->alone) found = link; /* the exclusive one goes first */
    }
    RRLock *old = found ? *found : NULL;
    if (old) {
        *found = old->next;
        tell_system(old, F_UNLCK);
        tell_again(file.owner, offset, length);
    }
    pthread_mutex_unlock(&locks_mutex);
    free(old);
    if (!old) SetLastError(ERROR_NOT_LOCKED);
    return old != NULL;
}

void rr95_unlock_file_ranges(const void *owner) /* the system's end with the descriptor */
{
    pthread_mutex_lock(&locks_mutex);
    for (RRLock **link = &locks; *link;) {
        RRLock *lock = *link;
        if (lock->file.owner != owner) {
            link = &lock->next;
            continue;
        }
        *link = lock->next;
        free(lock);
    }
    pthread_mutex_unlock(&locks_mutex);
}

static uint64_t whole(DWORD low, DWORD high) { return (uint64_t)high << 32 | low; }

BOOL WINAPI LockFile(HANDLE handle, DWORD offset_low, DWORD offset_high, DWORD bytes_low, DWORD bytes_high)
{
    return lock_range(handle, whole(offset_low, offset_high), whole(bytes_low, bytes_high), true);
}
BOOL WINAPI UnlockFile(HANDLE handle, DWORD offset_low, DWORD offset_high, DWORD bytes_low, DWORD bytes_high)
{
    return unlock_range(handle, whole(offset_low, offset_high), whole(bytes_low, bytes_high));
}

static BOOL done(LPOVERLAPPED at, BOOL good)
{
    if (good) at->Internal = at->InternalHigh = 0;
    if (good && at->hEvent) SetEvent(at->hEvent);
    return good;
}
BOOL WINAPI LockFileEx(HANDLE handle, DWORD flags, DWORD reserved, DWORD bytes_low, DWORD bytes_high, LPOVERLAPPED at)
{
    if (reserved || !at) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    const uint64_t offset = whole(at->Offset, at->OffsetHigh), length = whole(bytes_low, bytes_high);
    while (!lock_range(handle, offset, length, flags & LOCKFILE_EXCLUSIVE_LOCK)) {
        if (flags & LOCKFILE_FAIL_IMMEDIATELY || GetLastError() != ERROR_LOCK_VIOLATION) return FALSE;
        Sleep(1);
    }
    return done(at, TRUE);
}
BOOL WINAPI UnlockFileEx(HANDLE handle, DWORD reserved, DWORD bytes_low, DWORD bytes_high, LPOVERLAPPED at)
{
    if (reserved || !at) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    return done(at, unlock_range(handle, whole(at->Offset, at->OffsetHigh), whole(bytes_low, bytes_high)));
}
