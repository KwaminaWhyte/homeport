/* A program that shows no picture and asks for no message for ten seconds may be loading something large, or may never go
 * on. Nobody can tell from outside, and a player who ends it leaves nothing to look into. So a thread of the kit's own looks
 * once a second, and writes one report for each such time to Application Support/<program>/kit-log.txt: what the main
 * thread is in, and what a converted program's threads wait for. When the program goes on by itself, that is written too.
 *
 * It must not hold the program up. The program's side is one count. The other thread stops the main one only while it reads
 * its stack, which takes well under a millisecond, once a report, and takes no lock and no memory meanwhile. */
#include "quiet.h"
#include "clock.h"
#include "kit.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef __APPLE__
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

enum { AFTER = 10000, LOOKS = 10, FRAMES = 40, MOST_LOG = 256 << 10 };

int kit_quiet_after = AFTER;
void (*kit_quiet_threads)(void (*line)(const char *text));

static _Atomic uint64_t signs;
static atomic_bool covered;
static atomic_int outside;
static FILE *report;

void kit_quiet_alive(void) { atomic_fetch_add_explicit(&signs, 1, memory_order_relaxed); }
void kit_quiet_seen(bool can_be) { atomic_store_explicit(&covered, !can_be, memory_order_relaxed); }
void kit_quiet_outside(bool on) { atomic_fetch_add_explicit(&outside, on ? 1 : -1, memory_order_relaxed); }

uint64_t kit_quiet_now(void)
{
#ifdef __APPLE__
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000u; /* stands still while the Mac sleeps */
#else
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
#endif
}

KitQuietNews kit_quiet_look(KitQuiet *quiet, uint64_t now, uint64_t beats, bool counts, uint64_t after)
{
    /* When this thread did not run either, the whole program was stopped from outside, or the Mac had no time for it. */
    bool stopped = now - quiet->looked > after / 3;
    bool alive = beats != quiet->beats, told = quiet->told;
    quiet->looked = now, quiet->beats = beats;
    if (alive) {
        quiet->told = false, quiet->since = now;
        return told ? KIT_QUIET_BACK : KIT_QUIET_NOTHING;
    }
    if (told) return KIT_QUIET_NOTHING;
    if (stopped || !counts) quiet->since = now;
    if (now - quiet->since < after) return KIT_QUIET_NOTHING;
    quiet->told = true;
    return KIT_QUIET_TELL;
}

static void line(const char *text) { if (report) fprintf(report, "%s\n", text); }
static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    line(text);
}

static bool open_log(void)
{
    char path[4096];
    struct stat info;
    const char *home = getenv("HOME");
    int length = home ? snprintf(path, sizeof path, "%s/Library/Application Support/%s", home, kit_program_name) : 0;
    if (length <= 0 || (size_t)length + 16 > sizeof path) return false;
    mkdir(path, 0755);
    strcat(path, "/kit-log.txt");
    bool large = !stat(path, &info) && info.st_size > MOST_LOG;
    return (report = fopen(path, large ? "w" : "a")) != NULL;
}

/* "== 2026-12-28 13:05:12 <news>" begins each entry. Homeport reads these lines. */
static void heading(const char *news, uint64_t milliseconds)
{
    char when[32];
    time_t now = time(NULL);
    struct tm parts;
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime_r(&now, &parts));
    say("== %s %s %llu seconds", when, news, (unsigned long long)(milliseconds + 500) / 1000);
}

#ifdef __APPLE__
extern char *__cxa_demangle(const char *name, char *out, size_t *size, int *failed);
static mach_port_t main_thread;

static int read_stack(uint64_t *places)
{
    arm_thread_state64_t state;
    mach_msg_type_number_t size = ARM_THREAD_STATE64_COUNT;
    int count = 0;
    if (thread_suspend(main_thread)) return 0;
    /* From here to thread_resume: only calls to the system's core, which need nothing that the stopped thread may hold. */
    if (!thread_get_state(main_thread, ARM_THREAD_STATE64, (thread_state_t)&state, &size)) {
        places[count++] = arm_thread_state64_get_pc(state);
        places[count++] = arm_thread_state64_get_lr(state);
        uint64_t frame = arm_thread_state64_get_fp(state), pair[2];
        while (count < FRAMES && frame && !(frame & 7)) {
            mach_vm_size_t got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), frame, sizeof pair, (mach_vm_address_t)pair, &got) || got != sizeof pair) break;
            if (pair[1] && pair[1] != places[count - 1]) places[count++] = pair[1];
            if (pair[0] <= frame) break; /* a stack goes one way */
            frame = pair[0];
        }
    }
    thread_resume(main_thread);
    return count;
}

/* The name of the function, without the folders of the file it is in. */
static void say_place(int number, uint64_t place)
{
    Dl_info info;
    place &= 0x7fffffffffff; /* the rest signs the address */
    if (!dladdr((void *)(uintptr_t)place, &info) || !info.dli_fname) return say("  %2d  0x%llx", number, place);
    const char *file = strrchr(info.dli_fname, '/'), *name = info.dli_sname;
    file = file ? file + 1 : info.dli_fname;
    unsigned address;
    if (!name) return say("  %2d  %s + 0x%llx", number, file, place - (uint64_t)(uintptr_t)info.dli_fbase);
    if (sscanf(name, "sub_%x", &address) == 1) return say("  %2d  the game's own code, in the function at 0x%x", number, address);
    int failed = 0;
    char *plain = __cxa_demangle(name, NULL, NULL, &failed);
    say("  %2d  %.160s (%s)", number, plain && !failed ? plain : name, file);
    free(plain);
}

static void say_main_thread(void)
{
    thread_basic_info_data_t info;
    mach_msg_type_number_t size = THREAD_BASIC_INFO_COUNT;
    uint64_t places[FRAMES];
    int count = read_stack(places);
    if (!thread_info(main_thread, THREAD_BASIC_INFO, (thread_info_t)&info, &size)) {
        int busy = (int)((int64_t)info.cpu_usage * 100 / TH_USAGE_SCALE);
        if (busy >= 5) say("The main thread is working (%d%% of one processor core). It is in:", busy);
        else say("The main thread is waiting. It is in:");
    } else line("The main thread is in:");
    for (int i = 0; i < count; ++i) say_place(i + 1, places[i]);
    if (!count) line("  (it could not be read)");
}
static void remember_main_thread(void) { main_thread = pthread_mach_thread_np(pthread_self()); }
#else
static void say_main_thread(void) { line("The main thread cannot be read on this system."); }
static void remember_main_thread(void) {}
#endif

static void tell(const KitQuiet *quiet, uint64_t now)
{
    fprintf(stderr, "%s: no picture and no sign of life for %llu seconds. It may be loading. See kit-log.txt\n", kit_program_name, (unsigned long long)(now - quiet->since) / 1000);
    if (!open_log()) return;
    heading("no answer for", now - quiet->since);
    line("The game showed no picture and asked for no message in this time. It may only be loading something large. If it goes");
    line("on by itself, the next entry says so.");
    fflush(report); /* what follows may have to wait for something that the program holds */
    say_main_thread();
    fflush(report);
    if (kit_quiet_threads) {
        line("The game's own threads:");
        kit_quiet_threads(line);
    }
    fclose(report), report = NULL;
}

static void *watch(void *unused)
{
    (void)unused;
#ifdef __APPLE__
    pthread_setname_np("kit quiet");
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#endif
    uint64_t after = (uint64_t)kit_quiet_after, look = after / LOOKS, started = kit_quiet_now();
    KitQuiet quiet = {.looked = started, .since = started};
    for (;;) {
        struct timespec pause = {(time_t)(look / 1000), (long)(look % 1000) * 1000000};
        nanosleep(&pause, NULL);
        uint64_t now = kit_quiet_now(), since = quiet.since;
        KitQuietNews news = kit_quiet_look(&quiet, now, signs, !covered && !outside, after);
        if (news == KIT_QUIET_TELL) tell(&quiet, now);
        if (news != KIT_QUIET_BACK || !open_log()) continue;
        heading("answers again after", now - since);
        fclose(report), report = NULL;
    }
    return NULL;
}

void kit_quiet_start(void)
{
    static bool started;
    pthread_t thread;
    if (started || kit_clock_is_virtual()) return;
    started = true;
    remember_main_thread();
    if (!pthread_create(&thread, NULL, watch, NULL)) pthread_detach(thread);
}
