#include "host.h"
#include "internal.h"

#include <copyfile.h>
#include <crt_externs.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libproc.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <removefile.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

extern const char kit_program_name[] __attribute__((weak));

int rr95_host_cond_init(pthread_cond_t *cond)
{
    return pthread_cond_init(cond, NULL);
}

/* Darwin has no pthread_condattr_setclock; its relative wait is unaffected by the wall clock. */
int rr95_host_cond_wait_until(pthread_cond_t *cond, pthread_mutex_t *mutex, uint64_t deadline_ns)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    uint64_t now_ns = (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
    uint64_t left = deadline_ns > now_ns ? deadline_ns - now_ns : 0;
    struct timespec wait = {(time_t)(left / 1000000000u), (long)(left % 1000000000u)};
    return pthread_cond_timedwait_relative_np(cond, mutex, &wait);
}

void rr95_host_thread_clock(RRHostThreadClock *clock)
{
    *clock = pthread_mach_thread_np(pthread_self());
}

bool rr95_host_thread_time(RRHostThreadClock clock, struct timespec *spent)
{
    thread_basic_info_data_t info;
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(clock, THREAD_BASIC_INFO, (thread_info_t)&info, &count) != KERN_SUCCESS) return false;
    long microseconds = (long)info.user_time.microseconds + info.system_time.microseconds;
    spent->tv_sec = (time_t)info.user_time.seconds + info.system_time.seconds + microseconds / 1000000;
    spent->tv_nsec = microseconds % 1000000 * 1000;
    return true;
}

static bool fits(int written, size_t size) { return written > 0 && (size_t)written < size; }

static bool is_folder(const char *path)
{
    struct stat info;
    return !stat(path, &info) && S_ISDIR(info.st_mode);
}

/* The folder of the kit's files and the program's name. */
static bool find_program(char folder[PATH_MAX], char name[NAME_MAX + 1])
{
    char raw[PATH_MAX], resolved[PATH_MAX];
    uint32_t length = sizeof raw;
    if (_NSGetExecutablePath(raw, &length) || !realpath(raw, resolved)) return false;
    char *slash = strrchr(resolved, '/');
    if (!slash || strlcpy(name, slash + 1, NAME_MAX + 1) > NAME_MAX) return false;
    *slash = 0;
    static const char programs[] = ".app/Contents/MacOS";
    size_t length_of = sizeof programs - 1;
    bool app = (size_t)(slash - resolved) > length_of && !memcmp(slash - length_of, programs, length_of);
    return fits(snprintf(folder, PATH_MAX, "%.*s%s", (int)(slash - resolved) - (app ? 5 : 0), resolved, app ? "Resources" : ""), PATH_MAX);
}

/* The app's own game folder and the copy it runs from. False for a program without one. */
static bool game_folders(char original[PATH_MAX], char copy[PATH_MAX])
{
    char folder[PATH_MAX], name[NAME_MAX + 1];
    const char *home = getenv("HOME"), resources[] = ".app/Contents/Resources";
    if (!home || !*home || !find_program(folder, name)) return false;
    if (&kit_program_name[0] && *kit_program_name) strlcpy(name, kit_program_name, sizeof name);
    size_t length = strlen(folder), end = sizeof resources - 1;
    if (length <= end || strcmp(folder + length - end, resources)) return false;
    return fits(snprintf(original, PATH_MAX, "%s/game", folder), PATH_MAX) && is_folder(original) &&
           fits(snprintf(copy, PATH_MAX, "%s/Library/Application Support/%s/game", home, name), PATH_MAX);
}

bool rr95_host_resources(char *out, size_t size)
{
    char folder[PATH_MAX], name[NAME_MAX + 1];
    return find_program(folder, name) && strlcpy(out, folder, size) < size;
}

bool rr95_host_executable(char *out, size_t size)
{
    char folder[PATH_MAX], name[NAME_MAX + 1], original[PATH_MAX], copy[PATH_MAX];
    if (!find_program(folder, name)) return false;
    return fits(snprintf(out, size, "%s/%s", game_folders(original, copy) ? copy : folder, name), size);
}

/* Mono's own file calls see Windows paths with the kit's drive letter; a link in the program's folder lets them open
 * their files directly, as a native library on Windows opens them through the drive. */
static void link_drive_letter(const char *folder)
{
    char link[PATH_MAX];
    struct stat info;
    if (!fits(snprintf(link, sizeof link, "%s/%c:", folder, RR95_DRIVE_LETTER), sizeof link)) return;
    if (lstat(link, &info) == 0) return;
    symlink("/", link);
}

bool rr95_host_prepare_game_folder(void)
{
    char original[PATH_MAX], copy[PATH_MAX], unfinished[PATH_MAX];
    if (!game_folders(original, copy)) return true;
    if (is_folder(copy)) {
        link_drive_letter(copy);
        return true;
    }
    /* Under another name until it is whole: a copy that was cut short must not pass for the game. */
    if (!fits(snprintf(unfinished, sizeof unfinished, "%s-%d", copy, (int)getpid()), sizeof unfinished)) return false;
    char *slash = strrchr(unfinished, '/');
    *slash = 0;
    for (char *at = unfinished + 1; (at = strchr(at, '/')); *at++ = '/') {
        *at = 0;
        mkdir(unfinished, 0755);
    }
    mkdir(unfinished, 0755);
    *slash = '/';
    if (!copyfile(original, unfinished, NULL, COPYFILE_RECURSIVE | COPYFILE_CLONE) && !rename(unfinished, copy)) {
        link_drive_letter(copy);
        return true;
    }
    int error = errno;
    removefile(unfinished, NULL, REMOVEFILE_RECURSIVE);
    errno = error;
    bool ready = is_folder(copy); /* the same app started twice at once */
    if (ready) link_drive_letter(copy);
    return ready;
}

bool rr95_host_program(char *out, size_t size)
{
    char raw[PATH_MAX], resolved[PATH_MAX];
    uint32_t length = sizeof raw;
    return !_NSGetExecutablePath(raw, &length) && realpath(raw, resolved) && strlcpy(out, resolved, size) < size;
}

bool rr95_host_program_of(pid_t id, char *out, size_t size)
{
    char path[PROC_PIDPATHINFO_MAXSIZE], resolved[PATH_MAX];
    return proc_pidpath(id, path, sizeof path) > 0 && realpath(path, resolved) && strlcpy(out, resolved, size) < size;
}

int rr95_host_start_program(const char *path, char *const arguments[], char *const environment[], const int keep[4], const int in_out[2], pid_t *id)
{
    posix_spawnattr_t how;
    posix_spawn_file_actions_t files;
    sigset_t none;
    sigemptyset(&none);
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETSIGMASK);
    posix_spawnattr_setsigmask(&how, &none);
    posix_spawn_file_actions_init(&files);
    for (int file = 0; file < 2; ++file) if (in_out[file] >= 0) posix_spawn_file_actions_adddup2(&files, in_out[file], file);
    for (int file = 0; file < 3; ++file) if ((file == 2 || in_out[file] < 0) && fcntl(file, F_GETFD) != -1) posix_spawn_file_actions_addinherit_np(&files, file);
    for (int i = 0; i < 4; ++i) if (keep[i] >= 0) posix_spawn_file_actions_addinherit_np(&files, keep[i]);
    int error = posix_spawn(id, path, &files, &how, arguments, environment);
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&how);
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

size_t rr95_host_arguments(char *out, size_t size)
{
    int count = *_NSGetArgc();
    char **arguments = *_NSGetArgv();
    size_t used = 0;
    for (int i = 0; i < count; ++i) {
        size_t length = strlen(arguments[i]) + 1;
        if (length > size - used) break;
        memcpy(out + used, arguments[i], length);
        used += length;
    }
    return used;
}

unsigned rr95_host_open_files(void)
{
    unsigned files = 0;
    DIR *folder = opendir("/dev/fd");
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
    vm_statistics64_data_t memory;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    mach_port_t host = mach_host_self();
    kern_return_t result = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&memory, &count);
    mach_port_deallocate(mach_task_self(), host);
    if (result != KERN_SUCCESS) return 0;
    return ((uint64_t)memory.free_count + memory.inactive_count) * (uint64_t)sysconf(_SC_PAGESIZE);
}

/* mincore succeeds for unmapped pages here, so ask the task's memory map. */
bool rr95_host_page_mapped(void *page, size_t size)
{
    (void)size;
    mach_vm_address_t address = (mach_vm_address_t)(uintptr_t)page;
    mach_vm_size_t length = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    if (mach_vm_region(mach_task_self(), &address, &length, VM_REGION_BASIC_INFO_64,
                       (vm_region_info_t)&info, &count, &object) != KERN_SUCCESS) {
        return false;
    }
    return address <= (mach_vm_address_t)(uintptr_t)page;
}

/* MADV_DONTNEED keeps the old contents here, so map fresh pages over the range. */
bool rr95_host_discard_pages(void *address, size_t size)
{
    return mmap(address, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != MAP_FAILED;
}

ssize_t rr95_host_get_attribute(const char *path, const char *name, void *value, size_t size)
{
    return getxattr(path, name, value, size, 0, 0);
}

int rr95_host_set_attribute(const char *path, const char *name, const void *value, size_t size)
{
    return setxattr(path, name, value, size, 0, 0);
}

/* The system's own sandbox, with everything allowed but the network. It asks for no signature, and holds for libraries that open
 * their own connections too, such as Unity's Mono. Names are asked of mDNSResponder and downloads can be handed to a service, which
 * would go out for us; a page opened in the browser would as well. */
extern int sandbox_init(const char *profile, uint64_t flags, char **error);
static const char no_network[] =
    "(version 1)(allow default)(deny network*)(deny lsopen)"
    "(allow network* (local unix))(allow network* (remote unix))"
    "(allow network-outbound (remote ip \"localhost:*\"))(allow network-inbound (local ip \"localhost:*\"))(allow network-bind (local ip \"localhost:*\"))"
    "(deny network* (literal \"/private/var/run/mDNSResponder\"))"
    "(deny mach-lookup (global-name \"com.apple.dnssd.service\") (global-name-regex #\"^com\\.apple\\.nsurlsessiond\"))";

/* A datagram socket that is given an address sends nothing, so asking costs nothing. 192.0.2.1 is nobody's: it is for documents. */
static bool network_is_blocked(void)
{
    struct sockaddr_in at = {.sin_len = sizeof at, .sin_family = AF_INET, .sin_port = htons(9), .sin_addr = {htonl(0xc0000201)}};
    int one = socket(AF_INET, SOCK_DGRAM, 0);
    if (one < 0) return errno == EPERM;
    bool blocked = connect(one, (struct sockaddr *)&at, sizeof at) && errno == EPERM;
    close(one);
    return blocked;
}

bool rr95_host_block_network(void)
{
    char *error = NULL; /* its text is for whoever writes such rules, and is not worth keeping */
    sandbox_init(no_network, 0, &error); /* refused inside another sandbox. What counts is what comes of it */
    return network_is_blocked();
}

static size_t sockaddr_space(const struct sockaddr *address)
{
    return address->sa_len ? (size_t)((address->sa_len + 3) & ~3) : 4;
}

bool rr95_host_default_gateway(const char *network, uint32_t *gateway)
{
    int query[] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_GATEWAY};
    size_t size = 0;
    if (sysctl(query, 6, NULL, &size, NULL, 0) || !size) return false;
    char *routes = malloc(size);
    if (!routes) return false;
    bool found = false;
    unsigned wanted = if_nametoindex(network);
    if (!sysctl(query, 6, routes, &size, NULL, 0)) {
        for (char *at = routes; !found && at + sizeof(struct rt_msghdr) <= routes + size;) {
            const struct rt_msghdr *route = (const struct rt_msghdr *)at;
            if (!route->rtm_msglen) break;
            if (route->rtm_index == wanted && (route->rtm_addrs & (RTA_DST | RTA_GATEWAY)) == (RTA_DST | RTA_GATEWAY)) {
                const struct sockaddr *target = (const struct sockaddr *)(route + 1);
                const struct sockaddr *via = (const struct sockaddr *)((const char *)target + sockaddr_space(target));
                bool everywhere = !target->sa_len ||
                                  ((const struct sockaddr_in *)target)->sin_addr.s_addr == INADDR_ANY;
                if (everywhere && via->sa_family == AF_INET) {
                    *gateway = ((const struct sockaddr_in *)via)->sin_addr.s_addr;
                    found = true;
                }
            }
            at += route->rtm_msglen;
        }
    }
    free(routes);
    return found;
}
