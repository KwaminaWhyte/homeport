/* Windows' typing help for Chinese, Japanese and Korean. There is none, as with an English keyboard on Windows: every window
 * still has an input context there, which keeps what the program sets, and never holds any text. */
#include <imm.h>
#include <string.h>

#include "../platform/posix/internal.h"
#include "window.h"

enum { CONTEXTS = 256, FIRST = 0x5100, NONE = -1 }; /* the first one is every window's until it gets another */
static struct Context {
    bool used, open;
    DWORD mode, sentence;
    LOGFONTW font;
    bool has_font;
    COMPOSITIONFORM place;
} contexts[CONTEXTS] = {{.used = true}};

static struct Context *context_of(HIMC context)
{
    const uintptr_t index = (uintptr_t)context - FIRST;
    if (index < CONTEXTS && contexts[index].used) return &contexts[index];
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}
static HIMC handle(int index) { return index < 0 || !contexts[index].used ? NULL : (HIMC)(uintptr_t)(FIRST + index); }

HIMC WINAPI ImmGetContext(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    return window ? handle(window->input_context) : NULL;
}
BOOL WINAPI ImmReleaseContext(HWND hwnd, HIMC context) { return window_of(hwnd) && context_of(context); }
HIMC WINAPI ImmCreateContext(void)
{
    for (int i = 1; i < CONTEXTS; ++i) {
        if (contexts[i].used) continue;
        contexts[i] = (struct Context){.used = true};
        return handle(i);
    }
    return NULL;
}
BOOL WINAPI ImmDestroyContext(HIMC context)
{
    struct Context *c = context_of(context);
    if (!c || c == contexts) return FALSE;
    c->used = false;
    for (int i = 0; i < WINDOWS; ++i)
        if (kit_windows[i].used && kit_windows[i].input_context == c - contexts) kit_windows[i].input_context = 0;
    return TRUE;
}
HIMC WINAPI ImmAssociateContext(HWND hwnd, HIMC context)
{
    Window *window = window_of(hwnd);
    const struct Context *c = context ? context_of(context) : NULL;
    if (!window || (context && !c)) return NULL;
    HIMC before = handle(window->input_context);
    window->input_context = (short)(c ? c - contexts : NONE);
    return before;
}
BOOL WINAPI ImmAssociateContextEx(HWND hwnd, HIMC context, DWORD flags)
{
    Window *window = window_of(hwnd);
    const struct Context *c = context && !(flags & IACE_DEFAULT) ? context_of(context) : NULL;
    if (!window || (!c && context && !(flags & IACE_DEFAULT))) return FALSE;
    const short next = (short)(flags & IACE_DEFAULT ? 0 : c ? c - contexts : NONE);
    if (flags & IACE_CHILDREN) {
        for (int i = 0; i < WINDOWS; ++i)
            if (kit_windows[i].used && is_child(&kit_windows[i]) && kit_windows[i].parent == hwnd) kit_windows[i].input_context = next;
    } else if (!(flags & IACE_IGNORENOCONTEXT) || window->input_context != NONE) window->input_context = next;
    return TRUE;
}

BOOL WINAPI ImmGetOpenStatus(HIMC context)
{
    const struct Context *c = context_of(context);
    return c && c->open;
}
BOOL WINAPI ImmSetOpenStatus(HIMC context, BOOL open)
{
    struct Context *c = context_of(context);
    if (c) c->open = open != FALSE;
    return c != NULL;
}
BOOL WINAPI ImmGetConversionStatus(HIMC context, LPDWORD mode, LPDWORD sentence)
{
    const struct Context *c = context_of(context);
    if (c && mode) *mode = c->mode;
    if (c && sentence) *sentence = c->sentence;
    return c != NULL;
}
BOOL WINAPI ImmSetConversionStatus(HIMC context, DWORD mode, DWORD sentence)
{
    struct Context *c = context_of(context);
    if (c) c->mode = mode, c->sentence = sentence;
    return c != NULL;
}
BOOL WINAPI ImmGetCompositionWindow(HIMC context, LPCOMPOSITIONFORM form)
{
    const struct Context *c = context_of(context);
    if (c && form) *form = c->place;
    return c && form;
}
BOOL WINAPI ImmSetCompositionWindow(HIMC context, LPCOMPOSITIONFORM form)
{
    struct Context *c = context_of(context);
    if (c && form) c->place = *form;
    return c && form;
}
BOOL WINAPI ImmSetCandidateWindow(HIMC context, LPCANDIDATEFORM form) { return context_of(context) && form && form->dwIndex < 4; }
BOOL WINAPI ImmGetCompositionFontW(HIMC context, LPLOGFONTW font)
{
    const struct Context *c = context_of(context);
    if (!c || !font || !c->has_font) return FALSE;
    *font = c->font;
    return TRUE;
}
BOOL WINAPI ImmSetCompositionFontW(HIMC context, LPLOGFONTW font)
{
    struct Context *c = context_of(context);
    if (!c || !font) return FALSE;
    c->font = *font, c->has_font = true;
    return TRUE;
}
/* Both kinds are the same up to the name. */
BOOL WINAPI ImmGetCompositionFontA(HIMC context, LPLOGFONTA font)
{
    LOGFONTW wide;
    if (!font || !ImmGetCompositionFontW(context, &wide)) return FALSE;
    memset(font, 0, sizeof *font);
    memcpy(font, &wide, offsetof(LOGFONTA, lfFaceName));
    int length = 0;
    while (length < LF_FACESIZE - 1 && wide.lfFaceName[length]) ++length;
    if (length) rr95_wide_to_acp(wide.lfFaceName, length, font->lfFaceName, LF_FACESIZE - 1);
    return TRUE;
}
BOOL WINAPI ImmSetCompositionFontA(HIMC context, LPLOGFONTA font)
{
    LOGFONTW wide;
    if (!font) return FALSE;
    memset(&wide, 0, sizeof wide);
    memcpy(&wide, font, offsetof(LOGFONTA, lfFaceName));
    rr95_acp_to_wide(font->lfFaceName, (int)strnlen(font->lfFaceName, LF_FACESIZE - 1), wide.lfFaceName, LF_FACESIZE - 1);
    return ImmSetCompositionFontW(context, &wide);
}

/* No text is ever being put together, and no help is installed. */
HWND WINAPI ImmGetDefaultIMEWnd(HWND hwnd) { (void)hwnd; return NULL; }
BOOL WINAPI ImmNotifyIME(HIMC context, DWORD action, DWORD index, DWORD value) { (void)index, (void)value; return action == NI_COMPOSITIONSTR && context_of(context); }
LONG WINAPI ImmGetCompositionStringA(HIMC context, DWORD what, LPVOID out, DWORD size) { (void)context, (void)what, (void)out, (void)size; return 0; }
LONG WINAPI ImmGetCompositionStringW(HIMC context, DWORD what, LPVOID out, DWORD size) { (void)context, (void)what, (void)out, (void)size; return 0; }
BOOL WINAPI ImmSetCompositionStringW(HIMC context, DWORD what, LPVOID text, DWORD size, LPVOID reading, DWORD reading_size)
{
    (void)context, (void)what, (void)text, (void)size, (void)reading, (void)reading_size;
    return FALSE;
}
DWORD WINAPI ImmGetCandidateListW(HIMC context, DWORD index, LPCANDIDATELIST out, DWORD size) { (void)context, (void)index, (void)out, (void)size; return 0; }
DWORD WINAPI ImmGetProperty(HKL layout, DWORD what) { (void)layout, (void)what; return 0; }
BOOL WINAPI ImmIsIME(HKL layout) { (void)layout; return FALSE; }
UINT WINAPI ImmGetIMEFileNameA(HKL layout, LPSTR name, UINT size) { (void)layout, (void)name, (void)size; return 0; }
UINT WINAPI ImmGetDescriptionW(HKL layout, LPWSTR name, UINT size) { (void)layout, (void)name, (void)size; return 0; }
UINT WINAPI ImmGetVirtualKey(HWND hwnd) { (void)hwnd; return VK_PROCESSKEY; }
BOOL WINAPI ImmDisableIME(DWORD thread) { (void)thread; return TRUE; }
