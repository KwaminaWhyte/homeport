/* Programs that start each other. A program here is a Mac program of its own, made when the app was made, so only those that are in the app
 * can be started. The file programs.txt beside the kit's own files lists them, a line for each: its role, the file of its runner beside
 * this one's, and its .exe below the game's folder, with tabs in between. The role "helper" is for one that has nothing to do without the
 * others: it ends soon after the last of them. A program can always start itself again, without a list.
 *
 * What one hands to the next goes through the environment, and leaves it at once. They share the registry and the saves, which are files,
 * and each other's end and exit code. One can also give the next its standard handles: files, or its ends of pipes. Named objects, shared
 * memory, named pipes and windows are still each program's own. */
#include "internal.h"
#include "pipes.h"
#include "processes.h"
#include "../../window/clock.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern const char kit_program_name[] __attribute__((weak));

enum {
    LISTED = 32,
    TEXT = 4096,
    ALIVE = 16,          /* programs of one game at the same time */
    AGAIN = 20,          /* a program starts one, which starts one, ...: more of them than this ... */
    WITHIN = 60,         /* ... in so many seconds go round in a circle */
    GRACE = 3,           /* seconds that a helper stays when it is alone: the game may be starting itself again */
    STATUS_ACCESS_VIOLATION_ = (int)0xc0000005, STATUS_ILLEGAL_INSTRUCTION_ = (int)0xc000001d, STATUS_DIVIDE_BY_ZERO_ = (int)0xc0000094
};
#define STARTED "KIT_STARTED_"
#define COMMAND STARTED "COMMAND"
#define FOLDER STARTED "FOLDER"
#define ROUND STARTED "ROUND" /* <when the first of a row was started>:<how many since> */
#define LOCK STARTED "LOCK"   /* the open file that says that the game is there */
#define END STARTED "END"     /* and the one to write the exit code to */
#define HELD STARTED "HELD"   /* the end of a pipe to read a byte from before the program begins */
#define STANDARD STARTED "STANDARD" /* <in>:<out>:<error>: the open files given for them, or -1 */

/* The programs of this game */

typedef struct Program { char runner[256], path[1024]; bool helper; } Program;
static Program listed[LISTED];
static int listed_count;
static char runner_folder[TEXT], game_folder[TEXT], own_runner[TEXT];
static pthread_once_t listed_once = PTHREAD_ONCE_INIT;

static void read_list(void)
{
    char path[TEXT + 20], *line = NULL;
    size_t room = 0;
    char *slash = rr95_host_program(own_runner, sizeof own_runner) ? strrchr(own_runner, '/') : NULL;
    if (slash) snprintf(runner_folder, sizeof runner_folder, "%.*s", (int)(slash - own_runner), own_runner);
    slash = rr95_host_executable(game_folder, sizeof game_folder) ? strrchr(game_folder, '/') : NULL;
    if (slash) *slash = 0;
    if (!rr95_host_resources(path, sizeof path - 20)) return;
    strcat(path, "/programs.txt");
    FILE *file = fopen(path, "r");
    if (!file) return;
    while (listed_count < LISTED && getline(&line, &room, file) > 0) {
        line[strcspn(line, "\r\n")] = 0;
        char *rest = line, *role = strsep(&rest, "\t"), *runner = strsep(&rest, "\t");
        if (!rest || !*runner) continue;
        Program *program = &listed[listed_count++];
        program->helper = !strcmp(role, "helper");
        snprintf(program->runner, sizeof program->runner, "%s", runner);
        snprintf(program->path, sizeof program->path, "%s", rest);
    }
    free(line);
    fclose(file);
}

static void runner_of(const Program *program, char *out, size_t size)
{
    char path[TEXT + 300], real[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", runner_folder, program->runner);
    snprintf(out, size, "%s", realpath(path, real) ? real : path);
}

bool kit_process_is_helper(void)
{
    pthread_once(&listed_once, read_list);
    char runner[TEXT];
    for (int i = 0; i < listed_count; ++i) {
        runner_of(&listed[i], runner, sizeof runner);
        if (!strcmp(runner, own_runner)) return listed[i].helper;
    }
    return false;
}

static bool same_file(const char *one, const char *other)
{
    struct stat a, b;
    return !stat(one, &a) && !stat(other, &b) && a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

void (*kit_program_missing)(const char *file, bool listens);
static _Thread_local char not_here[TEXT]; /* the last file that look() found to be no program of this game */

/* What a name stands for. Its .exe may be missing in the game's folder: the program was made from it before. */
typedef enum { NOTHING, NOT_HERE, HERE } Found; /* no such file; a file that is no program of this game; one of its programs */
static Found look(const char *name, char *runner, size_t size, bool *helper)
{
    char full[TEXT], native[TEXT], windows[TEXT];
    if (!GetFullPathNameA(name, sizeof full, full, NULL)) return NOTHING;
    bool there = rr95_native_path(full, native, sizeof native) && !access(native, F_OK);
    struct stat info;
    if (there && !stat(native, &info) && S_ISDIR(info.st_mode)) return NOTHING;
    for (int i = 0; i < listed_count; ++i) {
        char path[TEXT + 1100];
        snprintf(path, sizeof path, "%s/%s", game_folder, listed[i].path);
        if (!(there && same_file(native, path)) && !(rr95_windows_path(path, windows, sizeof windows) && !strcasecmp(windows, full))) continue;
        runner_of(&listed[i], runner, size);
        *helper = listed[i].helper;
        return HERE;
    }
    if (GetModuleFileNameA(NULL, windows, sizeof windows) && !strcasecmp(windows, full)) {
        snprintf(runner, size, "%s", own_runner);
        *helper = kit_process_is_helper();
        return HERE;
    }
    if (!there) return NOTHING;
    snprintf(not_here, sizeof not_here, "%s", native);
    return NOT_HERE;
}

/* As Windows looks for the first word of a command: in the program's own folder, then in the one it is in, and .exe is understood. */
static Found look_around(const char *name, char *runner, size_t size, bool *helper)
{
    const char *last = name;
    for (const char *at = name; *at; ++at) if (strchr("\\/:", *at)) last = at + 1;
    const char *exe = strchr(last, '.') ? "" : ".exe";
    char path[TEXT + 1100], own[TEXT];
    if (last == name && GetModuleFileNameA(NULL, own, sizeof own) && strrchr(own, '\\')) {
        strrchr(own, '\\')[1] = 0;
        snprintf(path, sizeof path, "%s%s%s", own, name, exe);
        Found found = look(path, runner, size, helper);
        if (found) return found;
    }
    snprintf(path, sizeof path, "%s%s", name, exe);
    return look(path, runner, size, helper);
}

/* C:\The Game\setup.exe -x without quotes may mean C:\The.exe, C:\The Game\setup.exe or all of it, and the first that is there counts.
 * *bare is how much of the command names it then, when there is a space in that. */
static Found look_in_command(const char *command, char *runner, size_t size, bool *helper, size_t *bare)
{
    char name[TEXT];
    *bare = 0;
    while (*command == ' ' || *command == '\t') ++command;
    if (*command == '"') {
        snprintf(name, sizeof name, "%.*s", (int)strcspn(command + 1, "\""), command + 1);
        return look_around(name, runner, size, helper);
    }
    for (size_t length = 0;; ++length) {
        length += strcspn(command + length, " \t");
        if (length && length < sizeof name) {
            snprintf(name, sizeof name, "%.*s", (int)length, command);
            Found found = look_around(name, runner, size, helper);
            if (found) return *bare = strpbrk(name, " \t") ? length : 0, found;
        }
        if (!command[length] || length >= sizeof name) return NOTHING;
    }
}

/* Those that run */

typedef struct Running { /* under the wait lock */
    struct Running *next;
    pid_t id;
    uint32_t code;
    int references, said; /* the end of a pipe with the exit code, or -1 */
    int held; /* of the pipe that it waits at before it begins, or -1 */
    bool ended, killed, parent;
} Running;
static bool by_another; /* another program of the game started this one */
typedef struct RRProcess { RRObject base; Running *running; } RRProcess;
static Running *all_running;
static _Atomic int running_count;

static bool process_signaled(RRObject *object) { return ((RRProcess *)object)->running->ended; }

static void let_go(Running *running) /* under the wait lock */
{
    if (--running->references) return;
    for (Running **link = &all_running; *link; link = &(*link)->next) {
        if (*link != running) continue;
        *link = running->next;
        break;
    }
    if (running->held >= 0) close(running->held);
    free(running);
}

static void process_destroy(RRObject *object)
{
    rr95_wait_lock();
    let_go(((RRProcess *)object)->running);
    rr95_wait_unlock();
}

static uint32_t code_of_signal(int number)
{
    switch (number) {
    case SIGSEGV: case SIGBUS: case SIGTRAP: return (uint32_t)STATUS_ACCESS_VIOLATION_;
    case SIGILL: return (uint32_t)STATUS_ILLEGAL_INSTRUCTION_;
    case SIGFPE: return (uint32_t)STATUS_DIVIDE_BY_ZERO_;
    case SIGABRT: return 3; /* what abort ends a program with */
    default: return 1;
    }
}

static int end_to_say = -1;
void kit_process_says_code(uint32_t code)
{
    if (end_to_say >= 0) (void)!write(end_to_say, &code, sizeof code); /* without a SIGPIPE when its reader has gone: see main.c */
}

/* What it said last. The Mac keeps 24 bits of an exit code and Linux 8, and Windows' own codes use all 32. */
static void read_code(int said, uint32_t *code)
{
    uint32_t next;
    if (said < 0) return;
    while (read(said, &next, sizeof next) == (ssize_t)sizeof next) *code = next;
    close(said);
}

static void *watch(void *data)
{
    Running *running = data;
    const pid_t parent_id = getppid();
    uint32_t code = 0;
    int number = 0;
    /* Another program's child is nobody's to wait for here. When the one that started this program is gone, this one gets another parent. */
    if (running->parent) while (running->id == parent_id ? getppid() == running->id : !kill(running->id, 0)) usleep(20000);
    else rr95_host_program_end(running->id, &code, &number), read_code(running->said, &code);
    rr95_wait_lock();
    if (!running->killed) running->code = number ? code_of_signal(number) : code;
    running->ended = true;
    if (!running->parent) waitpid(running->id, NULL, 0), --running_count; /* now, as nobody may end another that got its number */
    rr95_wait_broadcast();
    let_go(running);
    rr95_wait_unlock();
    return NULL;
}

/* A handle. The first makes the thread that watches. */
static HANDLE handle_to(Running *running)
{
    RRProcess *process = rr95_object_new(sizeof *process, RR_OBJECT_PROCESS, process_destroy);
    if (!process) return NULL;
    process->base.signaled = process_signaled;
    process->running = running;
    rr95_wait_lock();
    ++running->references;
    rr95_wait_unlock();
    return process;
}

static Running *begin_watch(pid_t id, bool parent, int said)
{
    pthread_t thread;
    Running *running = calloc(1, sizeof *running);
    if (!running) return NULL;
    *running = (Running){.id = id, .code = STILL_ACTIVE, .references = 2, .said = said, .held = -1, .parent = parent}; /* the thread's and the caller's */
    if (!parent) ++running_count;
    rr95_wait_lock();
    running->next = all_running, all_running = running;
    rr95_wait_unlock();
    if (!pthread_create(&thread, NULL, watch, running)) return pthread_detach(thread), running;
    running->references = 1;
    if (!parent) --running_count;
    return running;
}

static void done_with(Running *running)
{
    rr95_wait_lock();
    let_go(running);
    rr95_wait_unlock();
}

int kit_processes_running(void) { return running_count; }

static RRProcess *process_from(HANDLE handle) { return (RRProcess *)rr95_object_from(handle, RR_OBJECT_PROCESS); }

BOOL WINAPI GetExitCodeProcess(HANDLE handle, LPDWORD code)
{
    RRProcess *process = process_from(handle);
    if ((!process && handle != RR95_CURRENT_PROCESS) || !code) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    rr95_wait_lock();
    *code = process ? process->running->code : STILL_ACTIVE;
    rr95_wait_unlock();
    return TRUE;
}

DWORD WINAPI GetProcessId(HANDLE handle)
{
    if (handle == RR95_CURRENT_PROCESS) return GetCurrentProcessId();
    RRProcess *process = process_from(handle);
    return process ? (DWORD)process->running->id : (SetLastError(ERROR_INVALID_HANDLE), 0);
}

extern void (*kit_let_go_of_wheels)(void); /* see window/kit.h */
extern void kit_last_end(void);            /* see window/person.h */
BOOL WINAPI TerminateProcess(HANDLE handle, UINT code)
{
    if (handle == RR95_CURRENT_PROCESS) {
        if (kit_let_go_of_wheels) kit_let_go_of_wheels();
        kit_process_says_code(code);
        kit_last_end();
        _exit((int)code);
    }
    RRProcess *process = process_from(handle);
    if (!process) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    rr95_wait_lock();
    Running *running = process->running;
    bool can = !running->ended && !running->parent && (running->killed || !kill(running->id, SIGKILL));
    if (can && !running->killed) running->killed = true, running->code = code;
    rr95_wait_unlock();
    if (!can) SetLastError(ERROR_ACCESS_DENIED);
    return can;
}

DWORD kit_process_resume(HANDLE handle)
{
    RRProcess *process = process_from(handle);
    if (!process) return SetLastError(ERROR_INVALID_HANDLE), (DWORD)-1;
    rr95_wait_lock();
    const int held = process->running->held;
    process->running->held = -1;
    rr95_wait_unlock();
    if (held < 0) return 0;
    (void)!write(held, "", 1);
    close(held);
    return 1;
}

static bool in_this_game(pid_t id);
/* This program, one that it started and that a handle is still open to, or another of this game. */
HANDLE WINAPI OpenProcess(DWORD access, BOOL inherit, DWORD id)
{
    (void)access, (void)inherit;
    if (id == GetCurrentProcessId()) return RR95_CURRENT_PROCESS;
    rr95_wait_lock();
    Running *running = all_running;
    while (running && (DWORD)running->id != id) running = running->next;
    if (running) ++running->references;
    rr95_wait_unlock();
    if (!running && id > 1 && ((id == (DWORD)getppid() && by_another) || in_this_game((pid_t)id))) running = begin_watch((pid_t)id, true, -1);
    if (!running) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    HANDLE handle = handle_to(running);
    done_with(running);
    return handle;
}

DWORD WINAPI WaitForInputIdle(HANDLE handle, DWORD milliseconds)
{
    (void)milliseconds; /* it cannot be seen from here */
    return handle == RR95_CURRENT_PROCESS || process_from(handle) ? 0 : (SetLastError(ERROR_INVALID_HANDLE), WAIT_FAILED);
}

/* What a program of this game holds while it is there. A place is a byte of the file programs.lock, so they can be counted; the lock on
 * game.lock is shared by all but the helpers, and is handed on, so that there is no moment without it while one starts the next. The
 * system takes both back when a program ends, however it ends. */

static int game_lock = -1;

static int places_taken(pid_t others[ALIVE])
{
    static int file = -1, own = -1;
    char path[1024];
    if (file < 0 && kit_support_path(path, sizeof path, "programs.lock")) file = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (file < 0) return 1;
    for (int i = 0; own < 0 && i < ALIVE; ++i) {
        struct flock place = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = i, .l_len = 1};
        if (!fcntl(file, F_SETLK, &place)) own = i;
    }
    int taken = 0;
    for (int i = 0; i < ALIVE; ++i) {
        struct flock place = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = i, .l_len = 1};
        const bool other = i != own && !fcntl(file, F_GETLK, &place) && place.l_type != F_UNLCK;
        if (others && other) others[taken] = place.l_pid;
        else if (others) others[taken] = 0;
        taken += i == own || other;
    }
    return taken;
}

/* The .exe of a program that is one of this game's, from its runner's file. */
static bool file_of_runner(const char *runner, char *out, size_t size)
{
    char other[TEXT], path[TEXT + 1100];
    for (int i = 0; i < listed_count; ++i) {
        runner_of(&listed[i], other, sizeof other);
        if (strcmp(other, runner)) continue;
        snprintf(path, sizeof path, "%s/%s", game_folder, listed[i].path);
        return rr95_windows_path(path, out, size);
    }
    return !strcmp(runner, own_runner) && GetModuleFileNameA(NULL, out, (DWORD)size);
}
static bool in_this_game(pid_t id)
{
    pid_t others[ALIVE] = {0};
    const int count = by_another || listed_count ? places_taken(others) : 0;
    for (int i = 0; i < count; ++i) if (others[i] == id) return true;
    return false;
}
int kit_process_list(KitProcessSeen *out, int room)
{
    pthread_once(&listed_once, read_list);
    pid_t ids[1 + 2 * ALIVE] = {getpid()}, others[ALIVE] = {0};
    bool child[1 + 2 * ALIVE] = {false};
    int count = 1, made = 0;
    rr95_wait_lock();
    for (Running *one = all_running; one && count <= ALIVE; one = one->next) if (!one->ended) child[count] = !one->parent, ids[count++] = one->id;
    rr95_wait_unlock();
    const int own = count, there = by_another || listed_count ? places_taken(others) : 0;
    for (int i = 0; i < there; ++i) {
        int k = 0;
        while (k < own && ids[k] != others[i]) ++k;
        if (others[i] && k == own) ids[count++] = others[i];
    }
    for (int i = 0; i < count && made < room; ++i) {
        char runner[TEXT], path[TEXT];
        if (i ? !rr95_host_program_of(ids[i], runner, sizeof runner) || !file_of_runner(runner, path, sizeof path) : !GetModuleFileNameA(NULL, path, sizeof path)) continue;
        const char *name = strrchr(path, '\\');
        out[made] = (KitProcessSeen){.id = (DWORD)ids[i], .parent = !i ? (by_another ? (DWORD)getppid() : 0) : child[i] ? (DWORD)getpid() : 0};
        snprintf(out[made++].name, sizeof out->name, "%s", name ? name + 1 : path);
    }
    return made;
}
bool kit_process_file(HANDLE handle, char *out, size_t size)
{
    char runner[TEXT];
    const RRProcess *process = process_from(handle);
    if (!process) return handle == RR95_CURRENT_PROCESS && GetModuleFileNameA(NULL, out, (DWORD)size);
    pthread_once(&listed_once, read_list);
    return rr95_host_program_of(process->running->id, runner, sizeof runner) && file_of_runner(runner, out, size);
}

static int open_game_lock(void)
{
    char path[1024];
    return kit_support_path(path, sizeof path, "game.lock") ? open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600) : -1;
}

/* A helper is alone when nobody holds the lock, and still is a little later. */
static void *end_with_the_game(void *data)
{
    int lock = (int)(intptr_t)data;
    for (;;) {
        while (flock(lock, LOCK_EX) && errno == EINTR) {}
        flock(lock, LOCK_UN);
        sleep(GRACE);
        if (flock(lock, LOCK_EX | LOCK_NB)) continue;
        fprintf(stderr, "%s: the game has ended, so this helper ends too\n", kit_program_name);
        kill(getpid(), SIGTERM); /* its windows are asked to close */
        sleep(GRACE);
        _exit(0);
    }
}

/* The descriptors of the standard handles that the one before gave, or -1. What the kit itself has to say goes to the Mac's own number 2,
 * which stays as it was, so that it does not get between a program's words: the third has another number. */
static int standard_given[3] = {-1, -1, -1};
int kit_process_standard(int which) { return which >= 0 && which < 3 ? standard_given[which] : -1; }

static char *command_given, *folder_given;
static long round_since, round_count;

static char *taken_from_environment(const char *name)
{
    const char *value = getenv(name);
    char *copy = value ? strdup(value) : NULL;
    unsetenv(name);
    return copy;
}

const char *kit_process_begin(const char **folder)
{
    pthread_once(&listed_once, read_list);
    command_given = taken_from_environment(COMMAND), folder_given = taken_from_environment(FOLDER);
    char *round = taken_from_environment(ROUND), *lock = taken_from_environment(LOCK), *end = taken_from_environment(END), *standard = taken_from_environment(STANDARD), *held = taken_from_environment(HELD);
    by_another = command_given != NULL;
    if (round && sscanf(round, "%ld:%ld", &round_since, &round_count) != 2) round_since = round_count = 0;
    if (lock) game_lock = atoi(lock), fcntl(game_lock, F_SETFD, FD_CLOEXEC);
    if (end) end_to_say = atoi(end), fcntl(end_to_say, F_SETFD, FD_CLOEXEC);
    if (standard && sscanf(standard, "%d:%d:%d", &standard_given[0], &standard_given[1], &standard_given[2]) != 3) standard_given[0] = standard_given[1] = standard_given[2] = -1;
    if (standard_given[2] >= 0) fcntl(standard_given[2], F_SETFD, FD_CLOEXEC);
    free(round), free(lock), free(end), free(standard);
    if (by_another || listed_count) places_taken(NULL);
    if (listed_count && game_lock < 0 && (game_lock = open_game_lock()) >= 0) {
        pthread_t thread;
        if (!kit_process_is_helper()) flock(game_lock, LOCK_SH | LOCK_NB); /* a helper that is just looking does not matter: it looks twice */
        else if (!pthread_create(&thread, NULL, end_with_the_game, (void *)(intptr_t)game_lock)) pthread_detach(thread);
    }
    if (held) {
        char go;
        ssize_t got;
        while ((got = read(atoi(held), &go, 1)) < 0 && errno == EINTR) {}
        if (got != 1) _exit(1); /* nobody is left who could let it begin */
        close(atoi(held));
        free(held);
    }
    *folder = folder_given;
    return command_given;
}

/* Starting one */

typedef struct Texts { char *entry[1024]; int count; } Texts;

static bool names_the_same(const char *one, const char *other)
{
    size_t length = strcspn(one, "=");
    return length == strcspn(other, "=") && !strncmp(one, other, length);
}

/* A later one takes the place of an earlier. */
static void put_text(Texts *texts, const char *entry)
{
    for (int i = 0; i < texts->count; ++i) {
        if (!names_the_same(texts->entry[i], entry)) continue;
        free(texts->entry[i]);
        texts->entry[i] = strdup(entry);
        return;
    }
    if (texts->count < (int)(sizeof texts->entry / sizeof *texts->entry) - 1) texts->entry[texts->count++] = strdup(entry);
}

static void put_pair(Texts *texts, const char *name, const char *value)
{
    size_t size = strlen(name) + strlen(value) + 2;
    char *entry = malloc(size);
    if (!entry) return;
    snprintf(entry, size, "%s=%s", name, value);
    put_text(texts, entry);
    free(entry);
}

static void free_texts(Texts *texts)
{
    for (int i = 0; i < texts->count; ++i) free(texts->entry[i]);
    texts->count = 0;
}

static Texts kept;
void kit_process_keeps(const char *name, const char *value) { put_pair(&kept, name, value); }

enum { VALUE = TEXT + 32 }; /* a time and a path */
static struct { char name[24], value[VALUE]; } options[8];
static int option_count;
void kit_process_test_option(const char *name, const char *value)
{
    if (option_count == sizeof options / sizeof *options) return;
    snprintf(options[option_count].name, sizeof options->name, "%s", name);
    snprintf(options[option_count++].value, sizeof options->value, "%s", value);
}

static int put_options(char *arguments[], char values[][VALUE])
{
    int count = 1;
    for (int i = 0; i < option_count; ++i) {
        snprintf(values[i], sizeof values[i], "%s", options[i].value);
        const bool picture = !strcmp(options[i].name, "--picture");
        if (picture || !strcmp(options[i].name, "--quit")) {
            char *rest;
            uint64_t at = strtoull(options[i].value, &rest, 10), now = kit_ticks();
            if (picture && at <= now) continue;
            snprintf(values[i], sizeof values[i], "%llu%.*s", (unsigned long long)(at > now ? at - now : 0), TEXT, picture ? rest : "");
        }
        arguments[count++] = options[i].name, arguments[count++] = values[i];
    }
    arguments[count] = NULL;
    return count;
}

static bool refuse(DWORD error) { return SetLastError(error), false; }

/* The text of the environment that the next one gets. */
static void put_environment(Texts *out, const char *given, const int keep[4], const int in_out[2], const char *command, const char *folder)
{
    char round[64], file[16];
    if (given) for (const char *at = given; *at; at += strlen(at) + 1) put_text(out, at);
    for (char **at = environ; *at; ++at) if (!given || !strncmp(*at, "KIT_", 4) || names_the_same(*at, "HOME") || names_the_same(*at, "TMPDIR")) put_text(out, *at);
    for (int i = 0; i < kept.count; ++i) put_text(out, kept.entry[i]);
    put_pair(out, COMMAND, command);
    put_pair(out, FOLDER, folder);
    snprintf(round, sizeof round, "%ld:%ld", round_since, round_count + 1);
    put_pair(out, ROUND, round);
    static const char *const names[] = {LOCK, END, NULL, HELD};
    for (int i = 0; i < 4; ++i) if (names[i] && keep[i] >= 0) snprintf(file, sizeof file, "%d", keep[i]), put_pair(out, names[i], file);
    snprintf(round, sizeof round, "%d:%d:%d", in_out[0] >= 0 ? 0 : -1, in_out[1] >= 0 ? 1 : -1, keep[2]);
    put_pair(out, STANDARD, round);
}

static bool start_runner(const char *runner, bool helper, const char *command, const char *environment, const char *windows_folder, const HANDLE *standard, bool suspended, PROCESS_INFORMATION *info)
{
    char folder[TEXT];
    struct stat what;
    if (windows_folder ? !rr95_native_path(windows_folder, folder, sizeof folder) || stat(folder, &what) || !S_ISDIR(what.st_mode) : !getcwd(folder, sizeof folder)) return refuse(ERROR_DIRECTORY);
    if (access(runner, X_OK)) return fprintf(stderr, "%s: %s is not in the app\n", kit_program_name, runner), refuse(ERROR_FILE_NOT_FOUND);
    long now = (long)time(NULL);
    if (now - round_since > WITHIN) round_since = now, round_count = 0;
    if (round_count >= AGAIN) return fprintf(stderr, "%s: its programs start each other again and again, so no more of them\n", kit_program_name), refuse(ERROR_NO_SYSTEM_RESOURCES);
    int taken = places_taken(NULL);
    if (taken >= ALIVE || running_count >= ALIVE - 1) return fprintf(stderr, "%s: %d of its programs run, so no more of them\n", kit_program_name, taken), refuse(ERROR_NO_SYSTEM_RESOURCES);
    Texts *texts = calloc(1, sizeof *texts);
    if (!texts) return refuse(ERROR_NOT_ENOUGH_MEMORY);
    int end[2] = {-1, -1}, held[2] = {-1, -1};
    if (!pipe(end)) for (int i = 0; i < 2; ++i) fcntl(end[i], F_SETFD, FD_CLOEXEC);
    if (suspended && !pipe(held)) for (int i = 0; i < 2; ++i) fcntl(held[i], F_SETFD, FD_CLOEXEC);
    if (end[0] >= 0) fcntl(end[0], F_SETFL, O_NONBLOCK);
    int own[3];
    for (int i = 0; i < 3; ++i) {
        const int file = standard && standard[i] ? rr95_file_descriptor(standard[i]) : -1;
        own[i] = file < 0 ? -1 : fcntl(file, F_DUPFD_CLOEXEC, 3); /* the same file can be there twice, and none is in the place of another */
    }
    const int keep[4] = {helper || kit_process_is_helper() ? -1 : game_lock, end[1], own[2], held[0]};
    put_environment(texts, environment, keep, own, command, folder);
    char *arguments[2 + 2 * sizeof options / sizeof *options] = {(char *)runner}, values[sizeof options / sizeof *options][VALUE];
    put_options(arguments, values);
    pid_t id = 0;
    fflush(NULL);
    int error = rr95_host_start_program(runner, arguments, texts->entry, keep, own, &id);
    for (int i = 0; i < 3; ++i) if (own[i] >= 0) close(own[i]);
    free_texts(texts);
    free(texts);
    if (end[1] >= 0) close(end[1]);
    if (held[0] >= 0) close(held[0]);
    if (error && held[1] >= 0) close(held[1]);
    if (error) return close(end[0]), refuse(rr95_error_from_errno(error));
    Running *running = begin_watch(id, false, end[0]);
    if (!running) return refuse(ERROR_NOT_ENOUGH_MEMORY); /* it runs, and nobody can ask for it */
    running->held = held[1];
    /* One thing stands for the program and for its first thread. Nothing can be done to that thread but wait for it and let it begin. */
    *info = (PROCESS_INFORMATION){.hProcess = handle_to(running), .hThread = handle_to(running), .dwProcessId = (DWORD)id, .dwThreadId = (DWORD)id};
    done_with(running);
    return true;
}

static bool refuse_found(Found found, const char *name, const HANDLE *standard)
{
    if (found == NOTHING) return refuse(ERROR_FILE_NOT_FOUND);
    if (kit_program_missing) kit_program_missing(not_here, standard && standard[0] && GetFileType(standard[0]) == FILE_TYPE_PIPE);
    fprintf(stderr, "the kit cannot start another program: %s\n", name);
    return refuse(ERROR_NOT_SUPPORTED);
}

bool kit_process_start(const KitStart *start, PROCESS_INFORMATION *info)
{
    UTF8_NAMES;
    char runner[TEXT], quoted[TEXT + 3];
    bool helper = false;
    size_t bare = 0;
    memset(info, 0, sizeof *info);
    if (!start->application && (!start->command || !*start->command)) return refuse(ERROR_INVALID_PARAMETER);
    pthread_once(&listed_once, read_list);
    Found found = start->application ? look(start->application, runner, sizeof runner, &helper) : look_in_command(start->command, runner, sizeof runner, &helper, &bare);
    if (found != HERE) return refuse_found(found, start->application ? start->application : start->command, start->standard);
    snprintf(quoted, sizeof quoted, "\"%s\"", start->application ? start->application : "");
    const char *command = start->command ? start->command : quoted;
    char *clear = NULL;
    if (bare) { /* the started program would take its own name for several words: Windows puts quotes around it too */
        const char *name = command + strspn(command, " \t");
        const size_t room = strlen(name) + 3;
        if (!(clear = malloc(room))) return refuse(ERROR_NOT_ENOUGH_MEMORY);
        snprintf(clear, room, "\"%.*s\"%s", (int)bare, name, name + bare), command = clear;
    }
    const bool started = start_runner(runner, helper, command, start->environment, start->folder, start->standard, start->suspended, info);
    free(clear);
    return started;
}

bool kit_process_open(const char *file, const char *parameters, const char *folder, HANDLE *process)
{
    UTF8_NAMES;
    char runner[TEXT], path[TEXT];
    bool helper = false, relative = !strpbrk(file, ":") && *file != '\\' && *file != '/';
    pthread_once(&listed_once, read_list);
    Found found = NOTHING;
    if (relative && folder && *folder) {
        snprintf(path, sizeof path, "%s\\%s", folder, file);
        found = look(path, runner, sizeof runner, &helper);
    }
    if (!found) snprintf(path, sizeof path, "%s", file), found = look_around(path, runner, sizeof runner, &helper);
    if (found != HERE) return refuse_found(found, file, NULL);
    size_t size = strlen(path) + (parameters ? strlen(parameters) : 0) + 4;
    char *command = malloc(size);
    if (!command) return refuse(ERROR_NOT_ENOUGH_MEMORY);
    snprintf(command, size, "\"%s\"%s%s", path, parameters && *parameters ? " " : "", parameters ? parameters : "");
    PROCESS_INFORMATION info;
    bool started = start_runner(runner, helper, command, NULL, folder && *folder ? folder : NULL, NULL, false, &info);
    free(command);
    if (!started) return false;
    CloseHandle(info.hThread);
    if (process) *process = info.hProcess;
    else CloseHandle(info.hProcess);
    return true;
}

/* A text of an A call as UTF-8; NULL for NULL. For free. */
static char *utf8_text(const char *text)
{
    if (!text) return NULL;
    size_t size = strlen(text) * 3 + 1;
    char *out = malloc(size);
    return out && rr95_native_utf8(text, out, size) ? out : (free(out), strdup(text));
}

const HANDLE *kit_start_handles(const STARTUPINFOA *startup, HANDLE out[3])
{
    if (!startup || !(startup->dwFlags & STARTF_USESTDHANDLES)) return NULL;
    out[0] = startup->hStdInput, out[1] = startup->hStdOutput, out[2] = startup->hStdError;
    return out;
}

BOOL WINAPI CreateProcessA(LPCSTR application, LPSTR command, LPSECURITY_ATTRIBUTES process_security, LPSECURITY_ATTRIBUTES thread_security, BOOL inherit,
                           DWORD flags, LPVOID environment, LPCSTR directory, LPSTARTUPINFOA startup, LPPROCESS_INFORMATION info)
{
    enum { WIDE_ENVIRONMENT = 0x400 };
    (void)process_security, (void)thread_security, (void)inherit;
    if (!info) return refuse(ERROR_INVALID_PARAMETER);
    char *texts[] = {utf8_text(application), utf8_text(command), utf8_text(directory)}, *entries = NULL;
    if (environment && !(flags & WIDE_ENVIRONMENT)) { /* the names and values one by one, as the page of each is the program's */
        size_t used = 0;
        for (const char *at = environment; *at; at += strlen(at) + 1) {
            char *entry = utf8_text(at), *more = realloc(entries, used + strlen(entry) + 2);
            if (more) entries = more, strcpy(entries + used, entry), used += strlen(entry) + 1, entries[used] = 0;
            free(entry);
        }
    }
    HANDLE standard[3];
    KitStart start = {texts[0], texts[1], entries, texts[2], kit_start_handles(startup, standard), (flags & CREATE_SUSPENDED) != 0};
    BOOL started = kit_process_start(&start, info);
    DWORD error = GetLastError();
    for (int i = 0; i < 3; ++i) free(texts[i]);
    free(entries);
    SetLastError(error);
    return started;
}

UINT WINAPI WinExec(LPCSTR command, UINT show)
{
    enum { WORKED = 33 };
    (void)show;
    PROCESS_INFORMATION info;
    char *text = utf8_text(command);
    KitStart start = {.command = text};
    bool started = kit_process_start(&start, &info);
    DWORD error = GetLastError();
    free(text);
    if (!started) return error == ERROR_FILE_NOT_FOUND ? 2 : error == ERROR_NO_SYSTEM_RESOURCES ? 0 : 5;
    CloseHandle(info.hThread), CloseHandle(info.hProcess);
    return WORKED;
}

bool kit_shell_start(const char *file, const char *parameters, const char *folder, HANDLE *process)
{
    char *texts[] = {utf8_text(file), utf8_text(parameters), utf8_text(folder)};
    bool started = kit_process_open(texts[0], texts[1], texts[2], process);
    DWORD error = GetLastError();
    for (int i = 0; i < 3; ++i) free(texts[i]);
    SetLastError(error);
    return started;
}
