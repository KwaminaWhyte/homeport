/* The clipboard. Microsoft Learn: "Clipboard Operations", "Standard Clipboard Formats". Text and pictures go to the Mac's clipboard when the
 * program closes it, and come from there once another app has put something on it. All other formats stay inside the program. */
#include "clipboard.h"
#include "dib.h"
#include "../platform/posix/code_page.h"

#include <stdlib.h>
#include <string.h>

enum { MOST = 32, NOT_OPEN = 1418 /* ERROR_CLIPBOARD_NOT_OPEN */, LISTENERS = 8, CORE = sizeof(BITMAPCOREHEADER) };
typedef enum State { HERE, PROMISED /* by the owner, who is asked when somebody wants it */, ON_THE_MAC, MADE /* from another format */ } State;
typedef struct Kept { UINT format; HANDLE handle; State state; } Kept;

static HANDLE own_alloc(size_t bytes) { return GlobalAlloc(GMEM_FIXED, bytes); }
static void own_free(HANDLE block) { GlobalFree(block); }
static size_t own_size(HANDLE block) { return GlobalSize(block); }
KitClipboardMemory kit_clipboard_memory = {own_alloc, own_free, own_size};

static Kept kept[MOST];
static int count;
static HWND owner, opener, viewer, listeners[LISTENERS];
static SDL_AtomicInt holder, mac_changed; /* the thread that has it open; whether another app changed the Mac's */
static bool changed, rendering, watching;
static DWORD number = 1;
static char *given_text;
static uint8_t *given_picture;
static size_t given_size;

bool kit_clipboard_is_object(UINT format)
{
    return format == CF_BITMAP || format == CF_PALETTE || format == CF_ENHMETAFILE || (format >= 0x200 && format < 0x400); /* CF_PRIVATEFIRST to CF_GDIOBJLAST */
}

static void tell_all(void)
{
    ++number;
    for (int i = 0; i < LISTENERS; ++i) if (listeners[i]) PostMessageA(listeners[i], WM_CLIPBOARDUPDATE, 0, 0);
    if (viewer) PostMessageA(viewer, WM_DRAWCLIPBOARD, (WPARAM)owner, 0);
}

static bool SDLCALL watch(void *context, SDL_Event *event)
{
    (void)context;
    if (event->type == SDL_EVENT_CLIPBOARD_UPDATE && !event->clipboard.owner) SDL_SetAtomicInt(&mac_changed, 1);
    return true;
}

static void release(const Kept *one)
{
    if (one->handle && one->format == CF_BITMAP) DeleteObject(one->handle);
    else if (one->handle && !kit_clipboard_is_object(one->format)) kit_clipboard_memory.free(one->handle);
}
static void drop(Kept *one)
{
    release(one);
    memmove(one, one + 1, (size_t)(&kept[--count] - one) * sizeof *one);
}
static void drop_all(void) { while (count) release(&kept[--count]); }

static Kept *find(UINT format)
{
    for (int i = 0; i < count; ++i) if (kept[i].format == format) return &kept[i];
    return NULL;
}
static Kept *keep(UINT format, HANDLE handle, State state)
{
    Kept *one = find(format);
    if (one && one->handle != handle) release(one);
    if (!one && count == MOST) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
    if (!one) one = &kept[count++];
    *one = (Kept){format, handle, state};
    return one;
}

static const char *const PICTURES[] = {"image/png", "image/tiff", "image/bmp"};

/* What another app has put there replaces what the program had. */
static void look(void)
{
    if (!watching && !SDL_WasInit(SDL_INIT_VIDEO)) SDL_InitSubSystem(SDL_INIT_VIDEO);
    if (!watching) watching = SDL_AddEventWatch(watch, NULL), SDL_SetAtomicInt(&mac_changed, 1);
    if (!SDL_GetAtomicInt(&mac_changed) || changed) return;
    SDL_SetAtomicInt(&mac_changed, 0);
    drop_all();
    owner = NULL;
    if (SDL_HasClipboardText()) keep(CF_UNICODETEXT, NULL, ON_THE_MAC);
    for (size_t i = 0; i < sizeof PICTURES / sizeof *PICTURES; ++i) {
        if (SDL_HasClipboardData(PICTURES[i])) { keep(CF_DIB, NULL, ON_THE_MAC); break; }
    }
    ++number;
}

/* Which format another one can be made from. */
static Kept *source_of(UINT format)
{
    static const UINT texts[] = {CF_UNICODETEXT, CF_TEXT, CF_OEMTEXT}, pictures[] = {CF_DIB, CF_BITMAP, CF_DIBV5};
    const bool text = format == CF_UNICODETEXT || format == CF_TEXT || format == CF_OEMTEXT || format == CF_LOCALE, picture = format == CF_DIB || format == CF_BITMAP || format == CF_DIBV5;
    for (int i = 0; i < 3 && (text || picture); ++i) {
        Kept *one = find(text ? texts[i] : pictures[i]);
        if (one && one->state != MADE) return one;
    }
    return NULL;
}

static HANDLE block_of(const void *data, size_t size)
{
    HANDLE block = kit_clipboard_memory.alloc(size);
    if (block) memcpy(block, data, size);
    return block;
}

static WCHAR *wide_of(const char *text, int length, UINT page) /* with a zero at the end, to be freed */
{
    const int letters = MultiByteToWideChar(page, 0, text, length, NULL, 0);
    WCHAR *wide = calloc((size_t)letters + 1, sizeof *wide);
    if (wide && letters) MultiByteToWideChar(page, 0, text, length, wide, letters);
    return wide;
}
static char *narrow_of(const WCHAR *text, int length, UINT page)
{
    const int bytes = WideCharToMultiByte(page, 0, text, length, NULL, 0, NULL, NULL);
    char *narrow = calloc((size_t)bytes + 1, 1);
    if (narrow && bytes) WideCharToMultiByte(page, 0, text, length, narrow, bytes, NULL, NULL);
    return narrow;
}

/* The text of a block, which may lack its zero. */
static WCHAR *read_text(const Kept *one)
{
    const size_t size = kit_clipboard_memory.size(one->handle);
    if (one->format == CF_UNICODETEXT) {
        const WCHAR *text = one->handle;
        size_t length = 0;
        while (length < size / 2 && text[length]) ++length;
        WCHAR *copy = calloc(length + 1, sizeof *copy);
        return copy ? memcpy(copy, text, length * sizeof *copy) : NULL;
    }
    const char *text = one->handle;
    return wide_of(text, (int)strnlen(text, size), one->format == CF_OEMTEXT ? CP_OEMCP : CP_ACP);
}

/* The lines of a Mac end with one character, those of Windows with two. */
static HANDLE text_from_mac(void)
{
    char *text = SDL_GetClipboardText();
    if (!text) return NULL;
    char *lines = malloc(strlen(text) * 2 + 1), *to = lines;
    for (const char *from = text; lines && *from; ++from) {
        if (*from == '\n' && (from == text || from[-1] != '\r')) *to++ = '\r';
        *to++ = *from;
    }
    WCHAR *wide = lines ? wide_of(lines, (int)(to - lines), CP_UTF8) : NULL;
    size_t length = 0;
    while (wide && wide[length]) ++length;
    HANDLE block = wide ? block_of(wide, (length + 1) * sizeof *wide) : NULL;
    free(wide), free(lines), SDL_free(text);
    return block;
}

/* With the plain header, or with BITMAPV5HEADER, which names its masks and its colors' kind. */
static HANDLE dib_of(const uint32_t *pixels, int width, int height, bool newer)
{
    enum { LONG_ONE = 124 };
    const size_t bytes = (size_t)width * (size_t)height * 4, before = newer ? LONG_ONE : sizeof(BITMAPINFOHEADER);
    HANDLE block = kit_clipboard_memory.alloc(before + bytes);
    if (!block) return NULL;
    const BITMAPINFOHEADER header = {(DWORD)before, width, height, 1, 32, newer ? BI_BITFIELDS : BI_RGB, (DWORD)bytes, 0, 0, 0, 0};
    const uint32_t masks[] = {0xff0000, 0x00ff00, 0x0000ff, 0, 0x73524742 /* LCS_sRGB */}, purpose = 4 /* LCS_GM_IMAGES */;
    memset(block, 0, before);
    memcpy(block, &header, sizeof header);
    if (newer) memcpy((uint8_t *)block + sizeof header, masks, sizeof masks), memcpy((uint8_t *)block + 108, &purpose, sizeof purpose);
    for (int row = 0; row < height; ++row) memcpy((uint8_t *)block + before + (size_t)row * (size_t)width * 4, pixels + (size_t)(height - 1 - row) * (size_t)width, (size_t)width * 4);
    return block;
}
static HANDLE picture_from_mac(void)
{
    HANDLE block = NULL;
    for (size_t i = 0; !block && i < sizeof PICTURES / sizeof *PICTURES; ++i) {
        size_t size = 0;
        int width, height;
        void *file = SDL_HasClipboardData(PICTURES[i]) ? SDL_GetClipboardData(PICTURES[i], &size) : NULL;
        uint32_t *pixels = file ? kit_picture_pixels(file, size, &width, &height) : NULL;
        if (pixels) block = dib_of(pixels, width, height, false);
        free(pixels), SDL_free(file);
    }
    return block;
}

/* A block says what it has: a program may have put a broken one there. */
static bool good_dib(const Kept *one)
{
    const size_t size = kit_clipboard_memory.size(one->handle);
    const BITMAPINFO *info = one->handle;
    KitDib dib;
    if (size < CORE || (info->bmiHeader.biSize != CORE && (size < sizeof info->bmiHeader || info->bmiHeader.biSize > size)) || !kit_dib_open(&dib, NULL, info, NULL, DIB_RGB_COLORS)) return false;
    const size_t at = kit_dib_bits_at(info, DIB_RGB_COLORS);
    return at <= size && (kit_dib_is_packed(info) || (size - at) / dib.stride >= (size_t)dib.height);
}
static uint32_t *pixels_of(const Kept *one, int *width, int *height)
{
    uint32_t *pixels;
    if (one->format == CF_BITMAP) {
        BITMAP about;
        if (!GetObjectA(one->handle, sizeof about, &about) || !(pixels = calloc((size_t)about.bmWidth * (size_t)about.bmHeight, sizeof *pixels))) return NULL;
        BITMAPINFO info = {{sizeof info.bmiHeader, *width = about.bmWidth, -(*height = about.bmHeight), 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
        GetDIBits(NULL, one->handle, 0, (UINT)about.bmHeight, pixels, &info, DIB_RGB_COLORS);
        return pixels;
    }
    KitDib dib;
    const BITMAPINFO *info = one->handle;
    if (!good_dib(one) || !kit_dib_open(&dib, NULL, info, (const uint8_t *)one->handle + kit_dib_bits_at(info, DIB_RGB_COLORS), DIB_RGB_COLORS)) return NULL;
    if ((pixels = calloc((size_t)(*width = dib.width) * (size_t)(*height = dib.height), sizeof *pixels))) {
        for (int row = 0; row < dib.height; ++row) kit_dib_read(&dib, dib.top_down ? row : dib.height - 1 - row, 0, dib.width, pixels + (size_t)row * (size_t)dib.width);
    }
    kit_dib_close(&dib);
    return pixels;
}
static HANDLE picture_from(const Kept *one, UINT format)
{
    int width, height, columns, rows, stride;
    uint32_t *pixels = pixels_of(one, &width, &height), *to;
    HANDLE made = pixels ? format == CF_BITMAP ? (HANDLE)kit_create_bitmap32(width, height) : dib_of(pixels, width, height, format == CF_DIBV5) : NULL;
    if (made && format == CF_BITMAP && kit_bitmap_pixels(made, &to, &columns, &rows, &stride)) {
        for (int row = 0; row < rows; ++row) memcpy(to + (ptrdiff_t)row * stride, pixels + (size_t)row * (size_t)width, (size_t)width * sizeof *to);
    }
    free(pixels);
    return made;
}

/* The format's own block, asked for or made when it is not there yet. */
static HANDLE fetch(UINT format)
{
    Kept *one = find(format);
    if (one && one->handle) return one->handle;
    if (one && one->state == PROMISED) {
        rendering = true;
        SendMessageA(owner, WM_RENDERFORMAT, format, 0);
        rendering = false;
        return (one = find(format)) ? one->handle : NULL;
    }
    if (one && one->state == ON_THE_MAC) return one->handle = format == CF_DIB ? picture_from_mac() : text_from_mac();
    if (!(one = source_of(format))) return NULL;
    const UINT from = one->format;
    if (format == CF_LOCALE) {
        const LCID locale = GetUserDefaultLCID();
        return (one = keep(format, block_of(&locale, sizeof locale), MADE)) ? one->handle : NULL;
    }
    if (!fetch(from) || !(one = find(from))) return NULL;
    HANDLE made = NULL;
    if (format == CF_BITMAP || format == CF_DIB || format == CF_DIBV5) {
        made = picture_from(one, format);
    } else {
        WCHAR *wide = read_text(one);
        int length = 0;
        while (wide && wide[length]) ++length;
        if (wide && format == CF_UNICODETEXT) made = block_of(wide, ((size_t)length + 1) * sizeof *wide);
        else if (wide) {
            char *narrow = narrow_of(wide, length, format == CF_OEMTEXT ? CP_OEMCP : CP_ACP);
            made = narrow ? block_of(narrow, strlen(narrow) + 1) : NULL;
            free(narrow);
        }
        free(wide);
    }
    return made && (one = keep(format, made, MADE)) ? one->handle : NULL;
}

/* SDL asks for them when another app pastes. */
static const void *SDLCALL give(void *context, const char *kind, size_t *size)
{
    (void)context;
    if (kind && strncmp(kind, "image/", 6)) return *size = given_text ? strlen(given_text) : 0, given_text;
    return *size = given_size, given_picture;
}

static void share(void)
{
    char *text = NULL;
    uint8_t *picture = NULL;
    size_t size = 0;
    if (source_of(CF_UNICODETEXT) && fetch(CF_UNICODETEXT)) {
        WCHAR *wide = read_text(find(CF_UNICODETEXT));
        int length = 0;
        while (wide && wide[length]) ++length;
        text = wide ? narrow_of(wide, length, CP_UTF8) : NULL;
        char *to = text;
        for (const char *from = text; from && *from; ++from) if (from[0] != '\r' || from[1] != '\n') *to++ = *from;
        if (to) *to = 0;
        free(wide);
    }
    if (source_of(CF_DIB) && fetch(CF_DIB) && good_dib(find(CF_DIB))) {
        const Kept *one = find(CF_DIB);
        const size_t block = kit_clipboard_memory.size(one->handle), at = 14 + kit_dib_bits_at(one->handle, DIB_RGB_COLORS);
        size = 14 + block;
        if ((picture = calloc(size, 1))) { /* BITMAPFILEHEADER, then the same */
            const uint32_t whole = (uint32_t)size, start = (uint32_t)at;
            memcpy(picture, "BM", 2), memcpy(picture + 2, &whole, 4), memcpy(picture + 10, &start, 4), memcpy(picture + 14, one->handle, block);
        }
    }
    static const char *kinds[] = {"text/plain;charset=utf-8", "image/bmp"};
    char *old_text = given_text;
    uint8_t *old_picture = given_picture;
    given_text = text, given_picture = picture, given_size = picture ? size : 0;
    if (!text && !picture) SDL_ClearClipboardData();
    else if (!picture) SDL_SetClipboardText(text);
    else SDL_SetClipboardData(give, NULL, NULL, text ? kinds : kinds + 1, text ? 2 : 1);
    free(old_text), free(old_picture);
}

BOOL WINAPI OpenClipboard(HWND hwnd)
{
    if (hwnd && !IsWindow(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    const int own = (int)GetCurrentThreadId();
    if (!SDL_CompareAndSwapAtomicInt(&holder, 0, own) && (SDL_GetAtomicInt(&holder) != own || hwnd != opener)) return SetLastError(ERROR_ACCESS_DENIED), FALSE;
    opener = hwnd;
    look();
    return TRUE;
}
static bool is_open(void) { return SDL_GetAtomicInt(&holder) == (int)GetCurrentThreadId() || (SetLastError(NOT_OPEN), false); }

BOOL WINAPI CloseClipboard(void)
{
    if (!is_open()) return FALSE;
    if (changed) share(), changed = false, SDL_SetAtomicInt(&mac_changed, 0), tell_all();
    opener = NULL;
    SDL_SetAtomicInt(&holder, 0);
    return TRUE;
}
BOOL WINAPI EmptyClipboard(void)
{
    if (!is_open()) return FALSE;
    if (owner) SendMessageA(owner, WM_DESTROYCLIPBOARD, 0, 0);
    drop_all();
    owner = opener, changed = true;
    return TRUE;
}

/* The block belongs to the clipboard from now on. */
HANDLE WINAPI SetClipboardData(UINT format, HANDLE data)
{
    if (!rendering && !is_open()) return NULL;
    if (!format || (!data && !owner)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    if (!keep(format, data, data ? HERE : PROMISED)) return NULL;
    for (int i = count - 1; i >= 0; --i) if (kept[i].state == MADE) drop(&kept[i]); /* they were made from what was there before */
    if (!rendering) changed = true;
    return data;
}
HANDLE WINAPI GetClipboardData(UINT format)
{
    if (!is_open()) return NULL;
    HANDLE found = fetch(format);
    if (!found) SetLastError(ERROR_NOT_FOUND);
    return found;
}

/* Every format in the order it was put there, then those that can be made. */
static int list(UINT formats[MOST + 8])
{
    static const UINT made[] = {CF_UNICODETEXT, CF_TEXT, CF_OEMTEXT, CF_LOCALE, CF_DIB, CF_BITMAP, CF_DIBV5};
    int n = 0;
    look();
    for (int i = 0; i < count; ++i) if (kept[i].state != MADE) formats[n++] = kept[i].format;
    for (size_t i = 0; i < sizeof made / sizeof *made; ++i) {
        const Kept *one = find(made[i]);
        if ((!one || one->state == MADE) && source_of(made[i])) formats[n++] = made[i];
    }
    return n;
}
UINT WINAPI EnumClipboardFormats(UINT format)
{
    UINT formats[MOST + 8];
    if (!is_open()) return 0;
    const int n = list(formats);
    int at = 0;
    if (format) while (at < n && formats[at++] != format) {}
    SetLastError(ERROR_SUCCESS);
    return at < n ? formats[at] : 0;
}
int WINAPI CountClipboardFormats(void)
{
    UINT formats[MOST + 8];
    return list(formats);
}
BOOL WINAPI IsClipboardFormatAvailable(UINT format)
{
    look();
    return find(format) || source_of(format);
}
int WINAPI GetPriorityClipboardFormat(UINT *formats, int n)
{
    look();
    if (!count) return 0;
    for (int i = 0; i < n; ++i) if (IsClipboardFormatAvailable(formats[i])) return (int)formats[i];
    return -1;
}
DWORD WINAPI GetClipboardSequenceNumber(void) { return look(), number; }
HWND WINAPI GetClipboardOwner(void) { return owner; }
HWND WINAPI GetOpenClipboardWindow(void) { return opener; }
HWND WINAPI GetClipboardViewer(void) { return viewer; }

HWND WINAPI SetClipboardViewer(HWND hwnd)
{
    HWND before = viewer;
    if (!IsWindow(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), NULL;
    viewer = hwnd;
    SendMessageA(hwnd, WM_DRAWCLIPBOARD, (WPARAM)owner, 0);
    return before;
}
BOOL WINAPI ChangeClipboardChain(HWND hwnd, HWND next)
{
    if (hwnd == viewer) return viewer = next, TRUE;
    return viewer && SendMessageA(viewer, WM_CHANGECBCHAIN, (WPARAM)hwnd, (LPARAM)next), FALSE;
}
BOOL WINAPI RemoveClipboardFormatListener(HWND hwnd)
{
    for (int i = 0; i < LISTENERS; ++i) if (hwnd && listeners[i] == hwnd) return listeners[i] = NULL, TRUE;
    return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
}
BOOL WINAPI AddClipboardFormatListener(HWND hwnd)
{
    if (!IsWindow(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    for (int i = 0; i < LISTENERS; ++i) if (listeners[i] == hwnd) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    for (int i = 0; i < LISTENERS; ++i) if (!listeners[i]) return listeners[i] = hwnd, TRUE;
    return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
}

UINT WINAPI RegisterClipboardFormatW(LPCWSTR name)
{
    char *narrow = name ? narrow_of(name, -1, CP_ACP) : NULL;
    const UINT format = narrow ? RegisterWindowMessageA(narrow) : 0;
    free(narrow);
    return format;
}
int WINAPI GetClipboardFormatNameW(UINT format, LPWSTR name, int size)
{
    char narrow[256];
    if (!name || size <= 0 || !GetClipboardFormatNameA(format, narrow, sizeof narrow)) return 0;
    const int length = MultiByteToWideChar(CP_ACP, 0, narrow, -1, name, size); /* as much as there is room for */
    name[size - 1] = 0;
    return length ? length - 1 : size - 1;
}

void kit_clipboard_window_gone(HWND hwnd)
{
    RemoveClipboardFormatListener(hwnd);
    if (viewer == hwnd) viewer = NULL;
    if (opener == hwnd) opener = NULL;
    if (owner != hwnd) return;
    for (int i = 0; i < count; ++i) {
        if (kept[i].state != PROMISED || kept[i].handle) continue;
        SendMessageA(hwnd, WM_RENDERALLFORMATS, 0, 0); /* it opens the clipboard and puts everything there */
        break;
    }
    for (int i = count - 1; i >= 0; --i) if (kept[i].state == PROMISED && !kept[i].handle) drop(&kept[i]);
    owner = NULL;
}
