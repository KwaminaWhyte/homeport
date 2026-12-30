/* A dialog as a resource compiler would write it, for those that the kit makes itself. */
#ifndef KIT_DIALOG_WRITER_H
#define KIT_DIALOG_WRITER_H

#include "window.h"

typedef struct Writer { _Alignas(4) WORD data[1024]; int at; } Writer;

static inline void put(Writer *out, int value) { if (out->at < (int)SDL_arraysize(out->data)) out->data[out->at++] = (WORD)value; }
static inline void put_text(Writer *out, const char *text)
{
    WCHAR wide[160];
    int count = kit_wide_copy(text, wide, SDL_arraysize(wide));
    for (int i = 0; i < min(count, (int)SDL_arraysize(wide) - 1); ++i) put(out, wide[i]);
    put(out, 0);
}
static inline void put_dialog(Writer *out, int controls, int width, int height, const char *title)
{
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT;
    put(out, LOWORD(style)), put(out, HIWORD(style)), put(out, 0), put(out, 0), put(out, controls);
    put(out, 10), put(out, 10), put(out, width), put(out, height), put(out, 0), put(out, 0);
    put_text(out, title), put(out, 8), put_text(out, "MS Shell Dlg");
}
static inline void put_control(Writer *out, DWORD style, int x, int y, int width, int height, int id, const char *kind, const char *text)
{
    style |= WS_VISIBLE;
    out->at = (out->at + 1) & ~1;
    put(out, LOWORD(style)), put(out, HIWORD(style)), put(out, 0), put(out, 0);
    put(out, x), put(out, y), put(out, width), put(out, height), put(out, id);
    put_text(out, kind), put_text(out, text), put(out, 0);
}

#endif
