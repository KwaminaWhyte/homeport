/* Window classes: the program's own and the standard controls. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { CLASSES = 512, FIRST_ATOM = 0xc001 };

/* Windows point at `about`, so a class stays where it is as long as it lives. */
typedef struct Class { WNDCLASSA about; char name[256], menu[256]; } Class;
static Class *classes[CLASSES];

static int index_of(LPCSTR name, bool any, HINSTANCE instance)
{
    if (IS_INTRESOURCE(name)) {
        UINT_PTR index = (UINT_PTR)name - FIRST_ATOM;
        return index < CLASSES && classes[index] ? (int)index : -1;
    }
    for (int i = CLASSES - 1; i >= 0; --i) { /* the program's class before a control's by the same name */
        if (classes[i] && !strcasecmp(classes[i]->name, name) && (any || classes[i]->about.hInstance == instance)) return i;
    }
    return -1;
}

const WNDCLASSA *kit_find_class(LPCSTR name)
{
    int index = index_of(name, true, NULL);
    if (index < 0) SetLastError(ERROR_CANNOT_FIND_WND_CLASS);
    return index < 0 ? NULL : &classes[index]->about;
}

ATOM kit_class_atom(const WNDCLASSA *class)
{
    for (int i = 0; i < CLASSES; ++i) {
        if (classes[i] && &classes[i]->about == class) return (ATOM)(FIRST_ATOM + i);
    }
    return 0;
}

ATOM WINAPI RegisterClassA(const WNDCLASSA *class)
{
    kit_register_controls();
    if (!class || !class->lpszClassName || !class->lpfnWndProc) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    int index = 0, before = IS_INTRESOURCE(class->lpszClassName) ? -1 : index_of(class->lpszClassName, false, class->hInstance);
    /* A control has no module here, and a native program may leave its own out too: such a class may stand beside the control's. */
    if (before >= 0 && (class->hInstance || classes[before]->about.lpfnWndProc == class->lpfnWndProc)) return SetLastError(ERROR_CLASS_ALREADY_EXISTS), 0;
    while (index < CLASSES && classes[index]) ++index;
    Class *made = index < CLASSES ? calloc(1, sizeof *made) : NULL;
    if (!made) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), 0;
    made->about = *class;
    if (IS_INTRESOURCE(class->lpszClassName)) GlobalGetAtomNameA((ATOM)(UINT_PTR)class->lpszClassName, made->name, sizeof made->name);
    else snprintf(made->name, sizeof made->name, "%s", class->lpszClassName);
    if ((UINT_PTR)class->hbrBackground - 1 < 32) /* a system colour's number plus one stands for its brush */
        made->about.hbrBackground = CreateSolidBrush(GetSysColor((int)(UINT_PTR)class->hbrBackground - 1));
    made->about.lpszClassName = made->name;
    if (!IS_INTRESOURCE(class->lpszMenuName)) {
        snprintf(made->menu, sizeof made->menu, "%s", class->lpszMenuName);
        made->about.lpszMenuName = made->menu;
    }
    classes[index] = made;
    return (ATOM)(FIRST_ATOM + index);
}

BOOL WINAPI UnregisterClassA(LPCSTR name, HINSTANCE instance)
{
    int index = index_of(name, !instance, instance);
    if (index < 0) return SetLastError(ERROR_CLASS_DOES_NOT_EXIST), FALSE;
    for (int i = 0; i < WINDOWS; ++i) {
        if (kit_windows[i].used && kit_windows[i].class == &classes[index]->about) return SetLastError(ERROR_CLASS_HAS_WINDOWS), FALSE;
    }
    free(classes[index]);
    classes[index] = NULL;
    return TRUE;
}

/* The answer is the class's atom, as Windows does it. */
BOOL WINAPI GetClassInfoA(HINSTANCE instance, LPCSTR name, WNDCLASSA *out)
{
    kit_register_controls();
    int index = index_of(name, false, instance);
    if (index < 0) index = index_of(name, false, NULL); /* the standard controls */
    if (index < 0 || !out) return SetLastError(index < 0 ? ERROR_CLASS_DOES_NOT_EXIST : ERROR_INVALID_PARAMETER), FALSE;
    *out = classes[index]->about;
    return FIRST_ATOM + index;
}

int WINAPI GetClassNameA(HWND hwnd, LPSTR out, int size) /* cut short when there is no room for all of it */
{
    const Window *window = window_of(hwnd);
    if (!window || !out || size <= 0) return SetLastError(window ? ERROR_INVALID_PARAMETER : ERROR_INVALID_WINDOW_HANDLE), 0;
    snprintf(out, (size_t)size, "%s", window->class->lpszClassName);
    return (int)strlen(out);
}
