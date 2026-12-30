/* Hooks that see a program's messages as it takes them: SetWindowsHookEx for WH_KEYBOARD, WH_MOUSE and WH_GETMESSAGE. The
 * newest is called, and calls the one before it with CallNextHookEx. Converted programs keep a list of their own
 * (convert/bridge/bridge_user.cpp) and use only kit_hooks_on_message. */
#include "hooks.h"

#include "window.h"

bool (*kit_message_hooks)(MSG *message, bool removed);

bool kit_hooks_on_message(MSG *message, bool removed, LRESULT (*call)(int id, int code, WPARAM wparam, void *data))
{
    int code = removed ? HC_ACTION : HC_NOREMOVE;
    UINT kind = message->message;
    if ((kind >= WM_KEYDOWN && kind <= WM_KEYUP) || (kind >= WM_SYSKEYDOWN && kind <= WM_SYSKEYUP)) {
        if (call(WH_KEYBOARD, code, message->wParam, (void *)message->lParam)) return false;
    } else if (kind >= WM_MOUSEFIRST && kind <= WM_MOUSELAST) {
        MOUSEHOOKSTRUCT mouse = {.pt = message->pt, .hwnd = message->hwnd, .wHitTestCode = HTCLIENT};
        if (call(WH_MOUSE, code, kind, &mouse)) return false;
    }
    call(WH_GETMESSAGE, HC_ACTION, removed ? PM_REMOVE : PM_NOREMOVE, message);
    return true;
}

enum { HOOKS = 32 };
static struct { int id; HOOKPROC proc; DWORD thread; } hooks[HOOKS]; /* the newest last */
static int count;

static LRESULT call_before(int at, int id, int code, WPARAM wparam, LPARAM lparam)
{
    while (--at >= 0) {
        if (hooks[at].id != id || (hooks[at].thread && hooks[at].thread != GetCurrentThreadId())) continue;
        return hooks[at].proc(code, wparam, lparam);
    }
    return 0;
}
static LRESULT call_newest(int id, int code, WPARAM wparam, void *data) { return call_before(count, id, code, wparam, (LPARAM)data); }
static bool on_message(MSG *message, bool removed) { return kit_hooks_on_message(message, removed, call_newest); }

HHOOK WINAPI SetWindowsHookExA(int id, HOOKPROC proc, HINSTANCE instance, DWORD thread)
{
    (void)instance;
    if (!proc || count == HOOKS) return SetLastError(proc ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INVALID_PARAMETER), NULL;
    hooks[count].id = id, hooks[count].proc = proc, hooks[count].thread = thread;
    kit_message_hooks = on_message;
    return (HHOOK)(uintptr_t)++count;
}

/* A hook that is taken out leaves its place empty, so that the handles of the others stay good. */
BOOL WINAPI UnhookWindowsHookEx(HHOOK hook)
{
    uintptr_t at = (uintptr_t)hook;
    if (!at || at > (uintptr_t)count || !hooks[at - 1].proc) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    hooks[at - 1].id = 0, hooks[at - 1].proc = NULL;
    while (count && !hooks[count - 1].proc) --count;
    if (!count) kit_message_hooks = NULL;
    return TRUE;
}

LRESULT WINAPI CallNextHookEx(HHOOK hook, int code, WPARAM wparam, LPARAM lparam)
{
    int at = (int)(uintptr_t)hook - 1;
    return at < 0 || at >= count ? 0 : call_before(at, hooks[at].id, code, wparam, lparam);
}
