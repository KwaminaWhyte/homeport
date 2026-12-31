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
 * Contents/Resources/game, the program runs from a copy of it: Application Support/<program>/game. <program> is
 * kit_program_name, the same for all programs of the game, or the name of the file in Contents/MacOS for one without. */
bool rr95_host_executable(char *out, size_t size);
/* Makes that copy the first time. One that exists is kept: the player's saves are in it. */
bool rr95_host_prepare_game_folder(void);
/* The folder of the kit's own files, such as fonts: the program's, or Contents/Resources in an .app. */
bool rr95_host_resources(char *out, size_t size);
/* The running program's own file, wherever its game is. */
bool rr95_host_program(char *out, size_t size);
/* The same of another program, if the system tells. */
bool rr95_host_program_of(pid_t id, char *out, size_t size);
/* Starts one, with nothing of this program open in it but the first three files and those of `keep` (-1: none). Returns 0 or an errno. */
int rr95_host_start_program(const char *path, char *const arguments[], char *const environment[], const int keep[4], const int in_out[2], pid_t *id);
/* Waits until a program that was started has ended, and leaves it as it is. The system hands out 24 bits of the exit code on
 * a Mac and 8 on Linux. *signal is 0, or what ended it. */
void rr95_host_program_end(pid_t id, uint32_t *code, int *signal);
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
/* Until this program ends, neither it nor any program that it starts reaches another computer. False when that did not work. */
bool rr95_host_block_network(void);

#endif
