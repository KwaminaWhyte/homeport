/* Keys that stand for a menu's commands: ACCELERATORS resources and the tables a program makes itself. */
#include "window.h"

#include <stdlib.h>
#include <string.h>

enum { LAST = 0x80, IN_FILE = 8 }; /* the last entry's flag, and the bytes of an entry in a resource */

typedef struct Table { struct Table *next; int count; ACCEL entries[]; } Table;
static Table *tables;

static struct { const uint8_t *data; HACCEL table; } loaded[16]; /* those that came from the program's resources */

static Table *table_of(HACCEL handle)
{
    Table *table = tables; /* the handle may be of one that is gone */
    while (table && (HACCEL)(void *)table != handle) table = table->next;
    return table;
}

HACCEL WINAPI CreateAcceleratorTableA(LPACCEL entries, int count)
{
    Table *table = entries && count > 0 ? malloc(sizeof *table + (size_t)count * sizeof *entries) : NULL;
    if (!table) return NULL;
    table->next = tables, tables = table, table->count = count;
    memcpy(table->entries, entries, (size_t)count * sizeof *entries);
    return (HACCEL)(void *)table;
}

/* Windows gives a resource's table once and frees it with the program. */
HACCEL WINAPI LoadAcceleratorsA(HINSTANCE instance, LPCSTR name)
{
    HRSRC found = FindResourceA(instance, name, (LPCSTR)RT_ACCELERATOR);
    const uint8_t *data = found ? LockResource(LoadResource(instance, found)) : NULL;
    int room = found ? (int)SizeofResource(instance, found) / IN_FILE : 0, count = 0;
    if (!data || room <= 0) return SetLastError(ERROR_RESOURCE_NAME_NOT_FOUND), NULL;
    size_t place = 0;
    while (place < SDL_arraysize(loaded) && loaded[place].data) {
        if (loaded[place].data == data) return loaded[place].table;
        ++place;
    }
    ACCEL *entries = calloc((size_t)room, sizeof *entries);
    if (!entries) return NULL;
    while (count < room) {
        WORD word[3];
        memcpy(word, data + count * IN_FILE, sizeof word);
        entries[count++] = (ACCEL){(BYTE)(word[0] & ~LAST), word[1], word[2]};
        if (word[0] & LAST) break;
    }
    HACCEL table = CreateAcceleratorTableA(entries, count);
    free(entries);
    if (table && place < SDL_arraysize(loaded)) loaded[place].data = data, loaded[place].table = table;
    return table;
}

BOOL WINAPI DestroyAcceleratorTable(HACCEL handle)
{
    Table *table = table_of(handle);
    if (!table) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    for (size_t i = 0; i < SDL_arraysize(loaded); ++i) if (loaded[i].table == handle) return TRUE; /* it can be asked for again */
    Table **at = &tables;
    while (*at != table) at = &(*at)->next;
    *at = table->next;
    free(table);
    return TRUE;
}

int WINAPI CopyAcceleratorTableA(HACCEL handle, LPACCEL out, int size)
{
    const Table *table = table_of(handle);
    if (!table) return 0;
    if (!out) return table->count;
    int count = max(min(size, table->count), 0);
    memcpy(out, table->entries, (size_t)count * sizeof *out);
    return count;
}

int WINAPI TranslateAcceleratorA(HWND hwnd, HACCEL handle, LPMSG message)
{
    const Table *table = table_of(handle);
    bool key = message && (message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN);
    bool letter = message && (message->message == WM_CHAR || message->message == WM_SYSCHAR);
    if (!table || !window_of(hwnd) || (!key && !letter)) return 0;
    BYTE held = (BYTE)((GetKeyState(VK_SHIFT) < 0 ? FSHIFT : 0) | (GetKeyState(VK_CONTROL) < 0 ? FCONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? FALT : 0));
    for (int i = 0; i < table->count; ++i) {
        const ACCEL *entry = &table->entries[i];
        BYTE needs = entry->fVirt & (FSHIFT | FCONTROL | FALT);
        if (entry->key != message->wParam) continue;
        if (entry->fVirt & FVIRTKEY ? !key || needs != held : !letter || (needs & FALT) != (held & FALT)) continue;
        if (!IsWindowEnabled(hwnd)) return 1; /* the key is taken, and nothing happens */
        SendMessageA(hwnd, WM_COMMAND, MAKEWPARAM(entry->cmd, 1), 0);
        return 1;
    }
    return 0;
}
