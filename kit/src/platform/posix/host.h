#ifndef RR95_POSIX_HOST_H
#define RR95_POSIX_HOST_H

/* What the POSIX layer needs from one operating system in particular. host_linux.c and
 * host_darwin.c implement it; everything else in this folder is plain POSIX. */

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#if defined(__APPLE__)
#include <mach/mach_types.h>
typedef thread_t RRHostThreadClock;
#define st_atim st_atimespec
#define st_mtim st_mtimespec
#define st_ctim st_ctimespec
#else
typedef clockid_t RRHostThreadClock;
#endif

/* A condition variable whose deadlines are rr95_monotonic_ns() times, so changing the
 * wall clock never stretches or cuts a wait. Returns 0 or ETIMEDOUT. */
int rr95_host_cond_init(pthread_cond_t *cond);
int rr95_host_cond_wait_until(pthread_cond_t *cond, pthread_mutex_t *mutex, uint64_t deadline_ns);

void rr95_host_thread_clock(RRHostThreadClock *clock);
bool rr95_host_thread_time(RRHostThreadClock clock, struct timespec *spent);

/* The program's path, for finding the files installed beside it. Inside a macOS .app those are in
 * Contents/Resources, so that folder replaces Contents/MacOS, as SDL_GetBasePath does.
 * A Mac app must not write inside itself, and games save beside their program. So when the app has a folder
 * Contents/Resources/game, the program runs from a copy of it: Application Support/<program>/game. */
bool rr95_host_executable(char *out, size_t size);
/* Makes that copy the first time. One that exists is kept: the player's saves are in it. */
bool rr95_host_prepare_game_folder(void);
/* The folder of the kit's own files, such as fonts: the program's, or Contents/Resources in an .app. */
bool rr95_host_resources(char *out, size_t size);
/* The program's arguments, each ending in a NUL. Returns the bytes written. */
size_t rr95_host_arguments(char *out, size_t size);
unsigned rr95_host_open_files(void);
uint64_t rr95_host_available_memory(void);

bool rr95_host_page_mapped(void *page, size_t size);
/* Gives the pages back to the system and leaves them zero-filled for the next use. */
bool rr95_host_discard_pages(void *address, size_t size);

ssize_t rr95_host_get_attribute(const char *path, const char *name, void *value, size_t size);
int rr95_host_set_attribute(const char *path, const char *name, const void *value, size_t size);

/* The interface's IPv4 default gateway in network byte order. */
bool rr95_host_default_gateway(const char *network, uint32_t *gateway);

#endif
