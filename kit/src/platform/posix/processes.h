/* Several programs in one game: a launcher or a setup program beside the game itself. See processes.c. */
#ifndef KIT_PROCESSES_H
#define KIT_PROCESSES_H

#include <windows.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Once, first thing in main. The command line that another program of the game gave this one, as UTF-8 and complete, or NULL when the
 * player started it. *folder is where it starts then, as the Mac writes it. */
const char *kit_process_begin(const char **folder);
/* For every program that this one starts: an entry of its environment, whatever the game makes of that, and one of the kit's test options.
 * The times of --quit and --picture count from now on, as kit_ticks does, and arrive as what is left of them. A picture whose time has come is not
 * passed on: it is of the program that ran then. It needs a full path, as the next program may start in another folder. */
void kit_process_keeps(const char *name, const char *value);
void kit_process_test_option(const char *name, const char *value);

/* What a program calls itself, from the texts it gives: UTF-8 with Windows paths. `environment` is NAME=VALUE entries with an empty one at
 * the end, or NULL for this program's own. False with SetLastError. */
typedef struct KitStart {
    const char *application, *command, *environment, *folder;
    const HANDLE *standard; /* three handles of files or pipes, or NULL. One that is neither is not handed on. */
} KitStart;
/* Those that a STARTUPINFO names, in `out`; NULL when it names none. */
const HANDLE *kit_start_handles(const STARTUPINFOA *startup, HANDLE out[3]);
bool kit_process_start(const KitStart *start, PROCESS_INFORMATION *info);
/* The descriptor of the standard handle 0, 1 or 2 that the program before gave this one; -1 when it gave none. */
int kit_process_standard(int which);
/* What this program ends with, for the one that started it: the Mac hands on a part of the 32 bits. The last one counts. */
void kit_process_says_code(uint32_t code);
extern void (*kit_program_missing)(const char *file, bool listens); /* told of a program that this one tried to start and that is not in the app, and whether it was to listen to this one through a pipe; NULL for nobody */
extern void (*kit_before_exit)(void); /* what a converted program still does as it ends, while the kit is all there; NULL for none */
/* The same for a file and its parameters, as the shell starts them. */
bool kit_process_open(const char *file, const char *parameters, const char *folder, HANDLE *process);
/* The same with the texts of an A call. */
bool kit_shell_start(const char *file, const char *parameters, const char *folder, HANDLE *process);
/* monitors.c: what ShellExecute answers, above 32 when it worked. *process, when it is asked for and a program was started, is a handle. */
int kit_shell_execute(const char *verb, const char *file, const char *parameters, const char *directory, HANDLE *process);
/* One that this program started is still there: waiting for it is no standstill. */
int kit_processes_running(void);
/* Whether this program should end, as it is a helper and no other of the game is there. For the test. */
bool kit_process_is_helper(void);

/* A lock that all programs of the game share, by name. It holds for a short change of a file and is gone when its holder dies.
 * Returns what kit_shared_unlock takes; -1 when there is none to be had, and then the change is made without. */
int kit_shared_lock(const char *name);
void kit_shared_unlock(int lock);
/* Application Support/<program>/<name>, and makes the folder. */
bool kit_support_path(char *out, size_t size, const char *name);

#ifdef __cplusplus
}
#endif
#endif
