/* The clipboard, shared with the Mac's own when a program closes it. */
#ifndef KIT_CLIPBOARD_H
#define KIT_CLIPBOARD_H

#include "kit.h"

/* What a program's blocks of memory are. The 32-bit programs' are in their own 4 GB, so the converter puts other functions here. */
typedef struct KitClipboardMemory {
    HANDLE (*alloc)(size_t bytes);
    void (*free)(HANDLE block);
    size_t (*size)(HANDLE block);
} KitClipboardMemory; /* a handle is the address itself */
#ifdef __cplusplus
extern "C" {
#endif
extern KitClipboardMemory kit_clipboard_memory;
bool kit_clipboard_is_object(UINT format); /* the handle is no memory: a bitmap, a palette, or the program's own secret */
void kit_clipboard_window_gone(HWND hwnd); /* window.c: before a window's end */
uint32_t *kit_picture_pixels(const void *file, size_t bytes, int *width, int *height); /* gdiplus/files.cpp; free it */
#ifdef __cplusplus
}
#endif

#endif
