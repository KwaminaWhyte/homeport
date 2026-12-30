/* Atoms: numbers for texts. Other programs cannot see them here, so the global table is this program's too. */
#include "internal.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { ATOMS = 0x3fff, FIRST = 0xc000, LONGEST = 255 };

typedef struct Atom { char *name; unsigned uses; } Atom;
typedef struct Table { Atom atoms[ATOMS]; int count; pthread_mutex_t mutex; } Table;
static Table global = {.mutex = PTHREAD_MUTEX_INITIALIZER}, local = {.mutex = PTHREAD_MUTEX_INITIALIZER};

/* A name of "#" and digits, or a small number in place of the pointer, stands for that number and is in no table. */
static bool is_number(LPCSTR name, ATOM *number)
{
    char *end;
    if (IS_INTRESOURCE(name)) return *number = (ATOM)(UINT_PTR)name < FIRST ? (ATOM)(UINT_PTR)name : 0, true;
    if (*name != '#') return false;
    unsigned long value = strtoul(name + 1, &end, 10);
    if (!name[1] || *end) return false;
    return *number = value < FIRST ? (ATOM)value : 0, true;
}

static ATOM find(Table *table, LPCSTR name, bool add)
{
    ATOM found;
    if (is_number(name, &found)) return found ? found : (SetLastError(ERROR_INVALID_PARAMETER), (ATOM)0);
    if (!*name || strlen(name) > LONGEST) return SetLastError(ERROR_INVALID_PARAMETER), (ATOM)0;
    pthread_mutex_lock(&table->mutex);
    int at = 0, room = -1;
    for (; at < table->count; ++at) {
        if (!table->atoms[at].name) room = room < 0 ? at : room;
        else if (!strcasecmp(table->atoms[at].name, name)) break;
    }
    if (at < table->count) table->atoms[at].uses += add;
    else if (add && (room >= 0 || at < ATOMS)) {
        if (room >= 0) at = room;
        table->atoms[at] = (Atom){strdup(name), 1};
        if (at == table->count) ++table->count;
    } else at = -1;
    pthread_mutex_unlock(&table->mutex);
    if (at < 0) SetLastError(ERROR_FILE_NOT_FOUND);
    return at < 0 ? 0 : (ATOM)(FIRST + at);
}

static ATOM forget(Table *table, ATOM atom)
{
    int at = atom - FIRST;
    ATOM result = 0;
    if (at < 0) return 0;
    pthread_mutex_lock(&table->mutex);
    if (at >= table->count || !table->atoms[at].name) result = atom, SetLastError(ERROR_INVALID_HANDLE);
    else if (!--table->atoms[at].uses) free(table->atoms[at].name), table->atoms[at].name = NULL;
    pthread_mutex_unlock(&table->mutex);
    return result;
}

static UINT name_of(Table *table, ATOM atom, LPSTR out, int size)
{
    int at = atom - FIRST;
    if (!atom || !out || size <= 0) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    *out = 0;
    if (at < 0) return snprintf(out, (size_t)size, "#%u", atom), (UINT)strlen(out);
    pthread_mutex_lock(&table->mutex);
    if (at < table->count && table->atoms[at].name) snprintf(out, (size_t)size, "%s", table->atoms[at].name);
    pthread_mutex_unlock(&table->mutex);
    if (!*out) SetLastError(ERROR_INVALID_HANDLE);
    return (UINT)strlen(out);
}

ATOM WINAPI GlobalAddAtomA(LPCSTR name) { return find(&global, name, true); }
ATOM WINAPI GlobalFindAtomA(LPCSTR name) { return find(&global, name, false); }
ATOM WINAPI GlobalDeleteAtom(ATOM atom) { return forget(&global, atom); }
UINT WINAPI GlobalGetAtomNameA(ATOM atom, LPSTR out, int size) { return name_of(&global, atom, out, size); }
ATOM WINAPI AddAtomA(LPCSTR name) { return find(&local, name, true); }
ATOM WINAPI FindAtomA(LPCSTR name) { return find(&local, name, false); }
ATOM WINAPI DeleteAtom(ATOM atom) { return forget(&local, atom); }
UINT WINAPI GetAtomNameA(ATOM atom, LPSTR out, int size) { return name_of(&local, atom, out, size); }
