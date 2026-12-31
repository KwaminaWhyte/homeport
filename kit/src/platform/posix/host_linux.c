#include "host.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

int rr95_host_cond_init(pthread_cond_t *cond)
{
    pthread_condattr_t attributes;
    pthread_condattr_init(&attributes);
    pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
    int result = pthread_cond_init(cond, &attributes);
    pthread_condattr_destroy(&attributes);
    return result;
}

int rr95_host_cond_wait_until(pthread_cond_t *cond, pthread_mutex_t *mutex, uint64_t deadline_ns)
{
    struct timespec until = {(time_t)(deadline_ns / 1000000000u), (long)(deadline_ns % 1000000000u)};
    return pthread_cond_timedwait(cond, mutex, &until);
}

void rr95_host_thread_clock(RRHostThreadClock *clock)
{
    pthread_getcpuclockid(pthread_self(), clock);
}

bool rr95_host_thread_time(RRHostThreadClock clock, struct timespec *spent)
{
    return !clock_gettime(clock, spent);
}

bool rr95_host_executable(char *out, size_t size)
{
    ssize_t length = readlink("/proc/self/exe", out, size - 1);
    if (length <= 0) return false;
    out[length] = 0;
    return true;
}

bool rr95_host_resources(char *out, size_t size)
{
    char *slash = rr95_host_executable(out, size) ? strrchr(out, '/') : NULL;
    if (slash) *slash = 0;
    return slash != NULL;
}

bool rr95_host_program(char *out, size_t size) { return rr95_host_executable(out, size); }

bool rr95_host_program_of(pid_t id, char *out, size_t size)
{
    char link[32];
    snprintf(link, sizeof link, "/proc/%d/exe", (int)id);
    ssize_t length = readlink(link, out, size - 1);
    if (length <= 0) return false;
    out[length] = 0;
    return true;
}

int rr95_host_start_program(const char *path, char *const arguments[], char *const environment[], const int keep[4], const int in_out[2], pid_t *id)
{
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    for (int file = 0; file < 2; ++file) if (in_out[file] >= 0) posix_spawn_file_actions_adddup2(&files, in_out[file], file);
    for (int i = 0; i < 4; ++i) if (keep[i] >= 0) fcntl(keep[i], F_SETFD, 0);
    int error = posix_spawn(id, path, &files, NULL, arguments, environment);
    posix_spawn_file_actions_destroy(&files);
    for (int i = 0; i < 4; ++i) if (keep[i] >= 0) fcntl(keep[i], F_SETFD, FD_CLOEXEC);
    return error;
}

void rr95_host_program_end(pid_t id, uint32_t *code, int *signal)
{
    siginfo_t info = {0};
    while (waitid(P_PID, (id_t)id, &info, WEXITED | WNOWAIT) && errno == EINTR) {}
    bool left = info.si_code == CLD_EXITED;
    *code = left ? (uint32_t)info.si_status : 0;
    *signal = left ? 0 : info.si_status;
}

bool rr95_host_prepare_game_folder(void) { return true; }

size_t rr95_host_arguments(char *out, size_t size)
{
    FILE *file = fopen("/proc/self/cmdline", "rb");
    if (!file) return 0;
    size_t got = fread(out, 1, size - 1, file);
    fclose(file);
    out[got] = 0;
    return got;
}

unsigned rr95_host_open_files(void)
{
    unsigned files = 0;
    DIR *folder = opendir("/proc/self/fd");
    if (!folder) return 0;
    int own = dirfd(folder);
    for (struct dirent *entry; (entry = readdir(folder));) {
        if (entry->d_name[0] != '.' && atoi(entry->d_name) != own) ++files;
    }
    closedir(folder);
    return files;
}

uint64_t rr95_host_available_memory(void)
{
    return (uint64_t)sysconf(_SC_AVPHYS_PAGES) * (uint64_t)sysconf(_SC_PAGESIZE);
}

bool rr95_host_page_mapped(void *page, size_t size)
{
    unsigned char resident;
    return !(mincore(page, size, &resident) && errno == ENOMEM);
}

bool rr95_host_discard_pages(void *address, size_t size)
{
    return !madvise(address, size, MADV_DONTNEED);
}

ssize_t rr95_host_get_attribute(const char *path, const char *name, void *value, size_t size)
{
    return getxattr(path, name, value, size);
}

int rr95_host_set_attribute(const char *path, const char *name, const void *value, size_t size)
{
    return setxattr(path, name, value, size, 0);
}

bool rr95_host_block_network(void) { return false; }

bool rr95_host_default_gateway(const char *network, uint32_t *gateway)
{
    FILE *routes = fopen("/proc/net/route", "r");
    if (!routes) return false;
    char line[512];
    bool found = false;
    if (fgets(line, sizeof line, routes)) {
        while (fgets(line, sizeof line, routes)) {
            char name[64];
            unsigned destination, via, flags;
            if (sscanf(line, "%63s %x %x %x", name, &destination, &via, &flags) == 4 && !destination &&
                (flags & 0x2) && !strcmp(name, network)) {
                *gateway = via;
                found = true;
                break;
            }
        }
    }
    fclose(routes);
    return found;
}
