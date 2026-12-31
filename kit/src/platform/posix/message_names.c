/* Messages and clipboard formats that programs name. They share their numbers, 0xc000 on, as on Windows. */
#include <windows.h>

#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

enum { FIRST = 0xc000, MOST = 1024 };
static char names[MOST][256];
static UINT count;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

UINT WINAPI RegisterWindowMessageA(LPCSTR name)
{
    if (!name || !*name) return 0;
    pthread_mutex_lock(&mutex);
    UINT at = 0;
    while (at < count && strcasecmp(names[at], name)) ++at;
    if (at == count && at < MOST) snprintf(names[count++], sizeof *names, "%s", name);
    pthread_mutex_unlock(&mutex);
    return at < MOST ? FIRST + at : 0;
}
UINT WINAPI RegisterClipboardFormatA(LPCSTR name) { return RegisterWindowMessageA(name); }

int WINAPI GetClipboardFormatNameA(UINT format, LPSTR name, int size)
{
    pthread_mutex_lock(&mutex);
    const bool known = format >= FIRST && format - FIRST < count && name && size > 0;
    if (known) snprintf(name, (size_t)size, "%s", names[format - FIRST]);
    pthread_mutex_unlock(&mutex);
    if (!known) SetLastError(ERROR_INVALID_PARAMETER);
    return known ? (int)strlen(name) : 0;
}
