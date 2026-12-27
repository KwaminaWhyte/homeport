/* The drawing objects that exist. Windows checks every handle, so a program may use one it has already deleted,
 * and the call only fails. An object's memory is looked at after its handle is found here. */
#include "gdi_internal.h"

#include <pthread.h>
#include <stdlib.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static const void **slots;
static size_t room, used;

/* Where the handle is, or the free place where it would go. */
static size_t place(const void *handle)
{
    size_t at = (size_t)(((uintptr_t)handle >> 4) * 0x9e3779b97f4a7c15u >> 20) & (room - 1);
    while (slots[at] && slots[at] != handle) at = (at + 1) & (room - 1);
    return at;
}

static bool grow(void)
{
    const void **old = slots;
    size_t old_room = room, bigger = room ? room * 2 : 256;
    const void **fresh = calloc(bigger, sizeof *fresh);
    if (!fresh) return false;
    slots = fresh, room = bigger;
    for (size_t i = 0; i < old_room; ++i) {
        if (old[i]) slots[place(old[i])] = old[i];
    }
    free(old);
    return true;
}

void gdi_remember(const void *handle)
{
    pthread_mutex_lock(&lock);
    /* An object that finds no room here is one no call will know, as when Windows runs out of handles. */
    if (used * 2 < room || grow()) slots[place(handle)] = handle, ++used;
    pthread_mutex_unlock(&lock);
}

void gdi_forget(const void *handle)
{
    pthread_mutex_lock(&lock);
    size_t at = room ? place(handle) : 0;
    if (room && slots[at]) {
        slots[at] = NULL, --used;
        /* Those that had to step over this place move closer. */
        for (size_t next = (at + 1) & (room - 1); slots[next]; next = (next + 1) & (room - 1)) {
            const void *moved = slots[next];
            slots[next] = NULL;
            slots[place(moved)] = moved;
        }
    }
    pthread_mutex_unlock(&lock);
}

bool gdi_known(const void *handle)
{
    pthread_mutex_lock(&lock);
    bool found = room && handle && slots[place(handle)];
    pthread_mutex_unlock(&lock);
    return found;
}
