#ifndef RR95_POSIX_INTERNAL_H
#define RR95_POSIX_INTERNAL_H

#include <windows.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "code_page.h"
#include "host.h"

/* Access kinds for Windows share-mode checks between this process's open files. */
#define RR95_ACCESS_READ 1u
#define RR95_ACCESS_WRITE 2u
#define RR95_ACCESS_DELETE 4u
bool rr95_share_permits(const char *native, unsigned access, DWORD share);

#define RR95_DRIVE_LETTER 'Z'
#define RR95_WEAK __attribute__((weak))

struct timespec;
void rr95_wall_clock(struct timespec *now);
void rr95_sleep_ms(DWORD milliseconds);

/* Paths reach the program in Windows form (Z:\home\deck\RoadRash) and are translated to
 * the native form only here, at the file system boundary. Missing components are matched
 * without regard to case, the way the game's DOS names expect. */
bool rr95_native_path(const char *path, char *out, size_t size);
bool rr95_native_path_for_create(const char *path, char *out, size_t size);
bool rr95_windows_path(const char *native, char *out, size_t size);
bool rr95_native_utf8(const char *text, char *out, size_t size);
bool rr95_program_text(const char *utf8, char *out, size_t size);
/* The page in which to read a text of the kit's A calls first. A program of page 1252 gets UTF-8 for a name that does not fit in. */
UINT rr95_program_page(void);
BOOL kit_lead_byte(UINT page, BYTE byte); /* nls.c */
/* In a wide call: until it returns, the A calls below it get UTF-8. */
static inline void rr95_end_utf8_names(int *scope) { (void)scope, kit_utf8_names(-1); }
#define UTF8_NAMES __attribute__((cleanup(rr95_end_utf8_names), unused)) int utf8_names = kit_utf8_names(1)

DWORD rr95_error_from_errno(int error);
void rr95_set_errno_error(int error);

uint64_t rr95_monotonic_ns(void);
void rr95_filetime_from_unix(int64_t seconds, long nanoseconds, FILETIME *out);
int64_t rr95_unix_from_filetime(const FILETIME *time);

typedef enum RRObjectType {
    RR_OBJECT_FILE = 1,
    RR_OBJECT_FIND,
    RR_OBJECT_EVENT,
    RR_OBJECT_SEMAPHORE,
    RR_OBJECT_MUTEX,
    RR_OBJECT_THREAD,
    RR_OBJECT_MAPPING,
    RR_OBJECT_TIMER_QUEUE,
    RR_OBJECT_TIMER,
    RR_OBJECT_PROCESS
} RRObjectType;

typedef struct RRObject {
    struct RRObject *neighbour; /* in the table of what is alive */
    RRObjectType type;
    int references;
    void (*destroy)(struct RRObject *object);
    bool (*signaled)(struct RRObject *object);
    void (*acquire)(struct RRObject *object);
} RRObject;

#define RR95_CURRENT_PROCESS ((HANDLE)(LONG_PTR)-1)
#define RR95_CURRENT_THREAD ((HANDLE)(LONG_PTR)-2)

/* waitable_timer.c: nanoseconds until this timer goes off, or the first of all; INT64_MAX when none is set. */
int64_t rr95_timer_left(RRObject *timer); /* under the wait lock */
int64_t rr95_timers_left(void);
/* handles.c: an existing object of the name, or NULL with *stop set when it has another type. */
RRObject *rr95_open_named(const char *name, RRObjectType type, bool *stop);
void rr95_remember_named(const char *name, RRObject *object);
void rr95_forget_named(RRObject *object);

void *rr95_object_new(size_t size, RRObjectType type, void (*destroy)(RRObject *));
RRObject *rr95_object_from(HANDLE handle, RRObjectType type);
RRObject *rr95_object_any(HANDLE handle);
const char *rr95_object_wait_words(HANDLE handle);
void rr95_object_retain(RRObject *object);
void rr95_object_release(RRObject *object);

/* Every waitable object changes state under one lock and wakes every waiter, which keeps
 * WaitForMultipleObjects correct without per-object bookkeeping. */
void rr95_wait_lock(void);
void rr95_wait_unlock(void);
void rr95_wait_broadcast(void);
bool rr95_wait_timed(uint64_t deadline_ns);

typedef struct RRThread RRThread;
RRThread *rr95_thread_current(void);
DWORD rr95_thread_id(RRThread *thread);

typedef struct RRModule RRModule;
RRModule *rr95_module_from(HMODULE module);
bool rr95_module_is_exe(HMODULE module);
const void *rr95_module_find_resource(HMODULE module, const char *type, const char *name, DWORD *size);
FARPROC rr95_system_proc(const char *module, const char *name);

bool rr95_windows_format(const char *format, char *out, size_t size);
int rr95_wide_to_acp(const WCHAR *wide, int count, char *out, int size);
int rr95_acp_to_wide(const char *text, int count, WCHAR *out, int size);
size_t kit_message(DWORD flags, DWORD id, char *text, size_t room); /* messages.c */

const char *kit_environment_name(const char *name); /* kernel_misc.c: the name that macOS knows a Windows variable by, or NULL */

#endif
