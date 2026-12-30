/* How the last run ended. What the kit tells about a stop goes to the error output, which nobody reads when a player starts a
 * game. So it is also kept in kit-last.txt until the next start, and Homeport says on the game's page what it means.
 * The file is there from the start: "== <process> <seconds since 1970>". A good end takes it away. One that is left with
 * nothing below that line is from a run that crashed, or was ended from outside.
 * It belongs to the program that began it last. Another one of the same game leaves it alone, whatever happens to that one. */
#include "person.h"

#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { MOST = 16 << 10 };
static char path[4096], mine[64]; /* its first line */
static atomic_bool keeping;
static atomic_int told, messages;

static bool is_mine(void)
{
    char first[sizeof mine] = "";
    int file = open(path, O_RDONLY | O_CLOEXEC);
    if (file < 0) return false;
    ssize_t size = read(file, first, strlen(mine));
    close(file);
    return size == (ssize_t)strlen(mine) && !memcmp(first, mine, (size_t)size);
}

void kit_last_end(void)
{
    if (keeping && told == messages && is_mine()) unlink(path);
}

void kit_last_begin(void)
{
    if (keeping || !kit_person_file(path, sizeof path, "kit-last.txt")) return;
    snprintf(mine, sizeof mine, "== %d %lld\n", (int)getpid(), (long long)time(NULL));
    int file = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (file < 0) return;
    keeping = write(file, mine, strlen(mine)) == (ssize_t)strlen(mine);
    close(file);
    atexit(kit_last_end);
}
void kit_last_start(void) { if (kit_person_plays()) kit_last_begin(); }

void kit_last_told(const char *text)
{
    if (!keeping) return;
    ++told;
    if (!is_mine()) return;
    int file = open(path, O_WRONLY | O_APPEND | O_CLOEXEC);
    if (file < 0) return;
    if (lseek(file, 0, SEEK_END) < MOST && write(file, text, strlen(text)) < 0) keeping = false;
    close(file);
}
void kit_last_message(void) { if (keeping) ++messages; }
