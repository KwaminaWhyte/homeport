/* Locks on parts of files against another program, which a file descriptor of its own stands for here. What two handles of one
 * program do to each other is in tests/windows64/process.cpp and tests/windows/stubs.cpp. */
#include <windows.h>

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int other; /* the other program's */
static bool takes(short type, off_t from, off_t size)
{
    struct flock lock = {.l_type = type, .l_whence = SEEK_SET, .l_start = from, .l_len = size};
    return !fcntl(other, F_OFD_SETLK, &lock);
}
static bool may(short type, off_t from) { return takes(type, from, 1) && takes(F_UNLCK, from, 1); }

int main(void)
{
    char native[] = "/tmp/kit-locks-XXXXXX", name[MAX_PATH];
    other = mkstemp(native);
    CHECK(other >= 0);
    snprintf(name, sizeof name, "Z:%s", native);
    HANDLE one = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    HANDLE two = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(one != INVALID_HANDLE_VALUE && two != INVALID_HANDLE_VALUE);

    OVERLAPPED at = {0};
    CHECK(LockFileEx(one, LOCKFILE_EXCLUSIVE_LOCK, 0, 10, 0, &at) && !may(F_RDLCK, 9) && may(F_WRLCK, 10));
    CHECK(CloseHandle(two) && !may(F_RDLCK, 9)); /* the older kind of lock would be gone now */
    CHECK(LockFileEx(one, 0, 0, 10, 0, &at) && !may(F_RDLCK, 0)); /* a shared one over it changes nothing yet */
    CHECK(UnlockFileEx(one, 0, 10, 0, &at) && may(F_RDLCK, 0) && !may(F_WRLCK, 0));
    OVERLAPPED later = {.Offset = 5};
    CHECK(LockFileEx(one, 0, 0, 10, 0, &later) && UnlockFileEx(one, 0, 10, 0, &at) && may(F_WRLCK, 4) && !may(F_WRLCK, 5) && !may(F_WRLCK, 14)); /* what they had in common stays */
    CHECK(UnlockFileEx(one, 0, 10, 0, &later) && may(F_WRLCK, 5));

    CHECK(takes(F_WRLCK, 3, 1));
    CHECK(!LockFileEx(one, LOCKFILE_FAIL_IMMEDIATELY, 0, 10, 0, &at) && GetLastError() == ERROR_LOCK_VIOLATION);
    CHECK(!LockFile(one, 3, 0, 1, 0) && GetLastError() == ERROR_LOCK_VIOLATION && LockFile(one, 4, 0, 1, 0));
    CHECK(CloseHandle(one) && may(F_WRLCK, 4) && takes(F_UNLCK, 3, 1));
    CHECK((two = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL)) != INVALID_HANDLE_VALUE);
    CHECK(LockFile(two, 0, 0, 5, 0) && !may(F_WRLCK, 0) && UnlockFile(two, 0, 0, 5, 0) && may(F_WRLCK, 0)); /* one that only reads: nobody writes there */
    CloseHandle(two);
    close(other);
    unlink(native);
    return 0;
}
