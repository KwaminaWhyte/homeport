/* What Homeport, or whoever started the game, has to read. A game may send its own error output to a file, and the kit's would
 * go there with it. So the place where it went at the start is kept. */
#include "kit.h"
#include "person.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int first = -1;

__attribute__((constructor)) static void keep_first(void) { first = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 100); }

static bool still_there(void)
{
    struct stat now, then;
    return !fstat(STDERR_FILENO, &now) && !fstat(first, &then) && now.st_dev == then.st_dev && now.st_ino == then.st_ino;
}

void kit_tell(const char *format, ...)
{
    char text[4096];
    va_list args;
    va_start(args, format);
    int size = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (size < 0) return;
    kit_last_told(text);
    fputs(text, stderr);
    fflush(stderr);
    if (first < 0 || still_there()) return;
    if ((size_t)size >= sizeof text) size = sizeof text - 1;
    for (const char *at = text; size > 0;) {
        ssize_t done = write(first, at, (size_t)size);
        if (done <= 0) return;
        at += done, size -= (int)done;
    }
}
