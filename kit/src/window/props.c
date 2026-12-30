/* The values that a program hangs on its windows by name. */
#include "window.h"

#include <stdlib.h>

typedef struct Prop { HWND hwnd; ATOM name; HANDLE value; struct Prop *next; } Prop;
static Prop *props;

/* A name is an atom, or a text that is one while the property lives. */
static ATOM atom_of(LPCSTR name) { return IS_INTRESOURCE(name) ? (ATOM)(UINT_PTR)name : GlobalFindAtomA(name); }

static Prop **find(HWND hwnd, LPCSTR name)
{
    ATOM atom = atom_of(name);
    Prop **at = &props;
    while (atom && *at && ((*at)->hwnd != hwnd || (*at)->name != atom)) at = &(*at)->next;
    return atom && *at ? at : NULL;
}

BOOL WINAPI SetPropA(HWND hwnd, LPCSTR name, HANDLE value)
{
    if (!window_of(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    Prop **at = find(hwnd, name), *made;
    if (at) return (*at)->value = value, TRUE;
    ATOM atom = IS_INTRESOURCE(name) ? (ATOM)(UINT_PTR)name : GlobalAddAtomA(name);
    if (!atom || !(made = malloc(sizeof *made))) return FALSE;
    *made = (Prop){hwnd, atom, value, props};
    props = made;
    return TRUE;
}

HANDLE WINAPI GetPropA(HWND hwnd, LPCSTR name)
{
    Prop **at = window_of(hwnd) ? find(hwnd, name) : NULL;
    return at ? (*at)->value : NULL;
}

HANDLE WINAPI RemovePropA(HWND hwnd, LPCSTR name)
{
    Prop **at = window_of(hwnd) ? find(hwnd, name) : NULL, *gone = at ? *at : NULL;
    if (!gone) return NULL;
    HANDLE value = gone->value;
    *at = gone->next;
    if (!IS_INTRESOURCE(name)) GlobalDeleteAtom(gone->name);
    free(gone);
    return value;
}

/* The program may take out the property that it is told of. */
int WINAPI EnumPropsA(HWND hwnd, PROPENUMPROCA proc)
{
    int result = -1;
    for (Prop *at = props, *next; at; at = next) {
        char name[256];
        next = at->next;
        if (at->hwnd != hwnd) continue;
        LPCSTR text = GlobalGetAtomNameA(at->name, name, sizeof name) ? name : (LPCSTR)(UINT_PTR)at->name;
        if (!(result = proc(hwnd, text, at->value))) break;
    }
    return result;
}

void kit_forget_props(HWND hwnd)
{
    for (Prop **at = &props; *at;) {
        Prop *gone = *at;
        if (gone->hwnd != hwnd) at = &gone->next;
        else *at = gone->next, free(gone);
    }
}
