/* Locks between the programs of one game, on files in Application Support/<program>. The system gives a lock back when its
 * holder ends in whatever way, so a program that crashed leaves none behind. */
#include "processes.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

extern const char kit_program_name[] __attribute__((weak));

bool kit_support_path(char *out, size_t size, const char *name)
{
    const char *home = getenv("HOME");
    if (!home || !*home || !&kit_program_name[0]) return false;
    int length = 0;
    static const char *const parts[] = {"/Library", "/Application Support", "/"};
    for (size_t i = 0; i < 3; ++i) { /* each is there already but in a test's own home */
        length = snprintf(out, size, "%s%s%s%s%s", home, parts[0], i ? parts[1] : "", i > 1 ? parts[2] : "", i > 1 ? kit_program_name : "");
        if (length <= 0 || (size_t)length >= size) return false;
        mkdir(out, 0700);
    }
    length = snprintf(out, size, "%s/Library/Application Support/%s/%s", home, kit_program_name, name);
    return (size_t)length < size;
}

int kit_shared_lock(const char *name)
{
    enum { MOST = 5000 }; /* tries, a millisecond apart: a program that was stopped while it held the lock must not stop the others */
    char file[80], path[1024];
    snprintf(file, sizeof file, "%s.lock", name);
    int lock = kit_support_path(path, sizeof path, file) ? open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600) : -1;
    if (lock < 0) return -1;
    for (int tries = 0; flock(lock, LOCK_EX | LOCK_NB); ++tries) {
        if ((errno != EWOULDBLOCK && errno != EINTR) || tries == MOST) {
            fprintf(stderr, "%s: no lock on %s (%s), it goes on without\n", kit_program_name, path, strerror(errno));
            close(lock);
            return -1;
        }
        usleep(1000);
    }
    return lock;
}

void kit_shared_unlock(int lock)
{
    if (lock >= 0) close(lock);
}
