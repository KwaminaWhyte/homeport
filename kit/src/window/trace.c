/* Debug tracing for the kit. Off unless KIT_TRACE names a file (or 1 for the error output).
 * Each line is "<game ms> <kind> <text>", so a log from a game can be read beside its own clock. */
#include "kit.h"
#include "clock.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static FILE *file;

static void open_trace(void)
{
    const char *path = getenv("KIT_TRACE");
    if (!path || !*path) return;
    file = !strcmp(path, "1") ? stderr : fopen(path, "a");
}

void kit_trace(const char *kind, const char *format, ...)
{
    pthread_once(&once, open_trace);
    if (!file) return;
    pthread_mutex_lock(&lock);
    fprintf(file, "%llu %s ", (unsigned long long)kit_ticks(), kind ? kind : "trace");
    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fflush(file);
    pthread_mutex_unlock(&lock);
}
