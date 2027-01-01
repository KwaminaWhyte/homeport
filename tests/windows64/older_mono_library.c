/* The Mono of 2020.3 as older_mono.cpp needs it: it writes down what it is asked, and lets its threads go on once in between to get memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <sys/mman.h>

typedef void (*Objects)(void **, int, void *);
typedef void (*World)(void);
struct state { void *filter, *user; Objects objects; World starts, stops; };
static char steps[200];
#define API __attribute__((visibility("default")))

static void stop(struct state *s) { s->stops(), strcat(steps, "stop "); }
static void start(struct state *s) { strcat(steps, "start "), s->starts(); }

API void *mono_unity_liveness_calculation_begin(void *filter, unsigned count, Objects objects, void *user, World starts, World stops)
{
    struct state *s = calloc(1, sizeof *s);
    *s = (struct state){filter, user, objects, starts, stops};
    snprintf(steps, 30, "begin %u ", count);
    stop(s);
    return s;
}
API void mono_unity_liveness_calculation_from_root(void *root, struct state *s)
{
    start(s), stop(s);
    strcat(steps, "calculate ");
    s->objects((void *[]){root, s->filter}, 2, s->user);
}
API void mono_unity_liveness_calculation_end(struct state *s)
{
    strcat(steps, "end ");
    start(s);
    free(s);
}
static void *(*load)(const char *, int, char **, void *), *(*symbol)(void *, const char *, char **, void *);
API void *mono_dl_fallback_register(void *(*l)(const char *, int, char **, void *), void *(*s)(void *, const char *, char **, void *), void *close, void *user)
{
    (void)close, (void)user;
    load = l, symbol = s;
    return NULL;
}
/* Mono looks for a plugin's function while it writes the code that calls it: it must still be able to write afterwards. */
static int writes_on(void)
{
    unsigned *const code = mmap(NULL, 16384, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    if (code == MAP_FAILED) return 0;
    pthread_jit_write_protect_np(0);
    code[0] = 0x528000e0; /* mov w0, 7 */
    void *const library = load("kernel32.dll", 0, NULL, NULL), *const function = library ? symbol(library, "GetTickCount", NULL, NULL) : NULL;
    code[1] = 0xd65f03c0; /* ret */
    pthread_jit_write_protect_np(1);
    sys_icache_invalidate(code, 8);
    return function && ((int (*)(void))code)() == 7;
}
API void mono_set_find_plugin_callback(const char *(*find)(const char *))
{
    const char *const name = find("plugin");
    strcat(steps, name && !strcmp(name, "plugin") ? "plugin " : "no plugin ");
    strcat(steps, writes_on() ? "function " : "no function ");
}
API const char *mono_class_get_name(void *none) { (void)none; return steps; }
