/* The console that a program makes for itself with AllocConsole. What is written there goes where the Mac program writes, a Terminal or a
 * log, and what is typed comes from there. The letters, colors and the cursor are kept in a screen buffer, as programs read them back.
 * There is no window for it, so GetConsoleWindow has none: a game's window stays the only one. */
#include "internal.h"
#include "console.h"
#include "kernel_files.h"
#include "pipes.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

enum { WIDTH = 80, HEIGHT = 300, SHOWN = 25, MOST_CELLS = 1 << 22, MOST_EVENTS = 1024, TYPED = 1, SCREEN = 2 };
typedef struct Cell { WCHAR letter; WORD colors; } Cell;
static struct {
    Cell *cells; /* NULL: there is no console */
    COORD size, cursor;
    SMALL_RECT window;
    CONSOLE_CURSOR_INFO shape;
    WORD colors;
    DWORD modes[2];
    UINT pages[2]; /* 0: the usual one */
    WCHAR title[256];
    INPUT_RECORD events[MOST_EVENTS];
    DWORD event_count;
} it;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static BOOL ended(BOOL good) { return pthread_mutex_unlock(&mutex), good; }
static BOOL refused(DWORD error) { return pthread_mutex_unlock(&mutex), SetLastError(error), FALSE; }
static bool begun(HANDLE handle, int which) /* false: nothing is locked, and the error is set */
{
    const RRFile *file = (const RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    pthread_mutex_lock(&mutex);
    return (it.cells && file && file->console & which) || refused(ERROR_INVALID_HANDLE);
}
static Cell *cell(int x, int y) { return it.cells + y * it.size.X + x; }
static bool inside(COORD at) { return at.X >= 0 && at.Y >= 0 && at.X < it.size.X && at.Y < it.size.Y; }

int kit_console_named(const char *path)
{
    if (!strncmp(path, "\\\\.\\", 4)) path += 4;
    return !strcasecmp(path, "CONIN$") ? TYPED : !strcasecmp(path, "CONOUT$") ? SCREEN : 0;
}
HANDLE kit_console_handle(int which)
{
    pthread_mutex_lock(&mutex);
    if (!it.cells) return refused(ERROR_INVALID_HANDLE), INVALID_HANDLE_VALUE;
    pthread_mutex_unlock(&mutex);
    HANDLE handle = rr95_descriptor_handle(which == TYPED ? STDIN_FILENO : STDOUT_FILENO);
    if (handle != INVALID_HANDLE_VALUE) ((RRFile *)handle)->console = which;
    return handle;
}
bool kit_is_console(HANDLE handle)
{
    const RRFile *file = (const RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    return file && file->console;
}
int kit_console_typed(HANDLE handle)
{
    const RRFile *file = (const RRFile *)rr95_object_from(handle, RR_OBJECT_FILE);
    return file && file->console == TYPED ? file->fd : -1;
}

BOOL WINAPI AllocConsole(void)
{
    pthread_mutex_lock(&mutex);
    if (it.cells) return refused(ERROR_ACCESS_DENIED);
    memset(&it, 0, sizeof it);
    it.cells = malloc(WIDTH * HEIGHT * sizeof *it.cells);
    if (!it.cells) return refused(ERROR_NOT_ENOUGH_MEMORY);
    it.size = (COORD){WIDTH, HEIGHT}, it.window = (SMALL_RECT){0, 0, WIDTH - 1, SHOWN - 1};
    it.colors = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, it.shape = (CONSOLE_CURSOR_INFO){25, TRUE};
    it.modes[0] = 0x1f7, it.modes[1] = ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT; /* as a new one has them */
    for (int i = 0; i < WIDTH * HEIGHT; ++i) it.cells[i] = (Cell){' ', it.colors};
    return ended(TRUE);
}
BOOL WINAPI FreeConsole(void)
{
    pthread_mutex_lock(&mutex);
    if (!it.cells) return refused(ERROR_INVALID_PARAMETER);
    free(it.cells), it.cells = NULL;
    return ended(TRUE);
}
BOOL WINAPI AttachConsole(DWORD process) /* no other program has one */
{
    (void)process;
    pthread_mutex_lock(&mutex);
    return refused(it.cells ? ERROR_ACCESS_DENIED : ERROR_INVALID_HANDLE);
}
HWND WINAPI GetConsoleWindow(void) { return NULL; }
DWORD WINAPI GetConsoleProcessList(LPDWORD list, DWORD room)
{
    pthread_mutex_lock(&mutex);
    if (!it.cells) return (DWORD)refused(ERROR_INVALID_HANDLE);
    if (!list || !room) return (DWORD)refused(ERROR_INVALID_PARAMETER);
    *list = GetCurrentProcessId();
    return ended(TRUE);
}

/* -- Settings ------------------------------------------------------------------------------------------------------------------------ */

BOOL WINAPI GetConsoleMode(HANDLE console, LPDWORD mode)
{
    if (!begun(console, TYPED | SCREEN)) return FALSE;
    if (mode) *mode = it.modes[((const RRFile *)console)->console - 1];
    return ended(TRUE);
}
BOOL WINAPI SetConsoleMode(HANDLE console, DWORD mode)
{
    if (!begun(console, TYPED | SCREEN)) return FALSE;
    it.modes[((const RRFile *)console)->console - 1] = mode;
    return ended(TRUE);
}
static UINT page_of(int which) { return it.cells && it.pages[which] ? it.pages[which] : GetOEMCP(); }
static BOOL set_page(int which, UINT page)
{
    pthread_mutex_lock(&mutex);
    if (!it.cells) return refused(ERROR_INVALID_HANDLE);
    CPINFO about;
    if (!GetCPInfo(page, &about)) return refused(ERROR_INVALID_PARAMETER);
    it.pages[which] = page;
    return ended(TRUE);
}
UINT WINAPI GetConsoleCP(void) { return page_of(0); }
UINT WINAPI GetConsoleOutputCP(void) { return page_of(1); }
BOOL WINAPI SetConsoleCP(UINT page) { return set_page(0, page); }
BOOL WINAPI SetConsoleOutputCP(UINT page) { return set_page(1, page); }

BOOL WINAPI SetConsoleTitleW(LPCWSTR title)
{
    pthread_mutex_lock(&mutex);
    if (!it.cells) return refused(ERROR_INVALID_HANDLE);
    size_t i = 0;
    for (; title && title[i] && i < 255; ++i) it.title[i] = title[i];
    it.title[i] = 0;
    return ended(TRUE);
}
BOOL WINAPI SetConsoleTitleA(LPCSTR title)
{
    WCHAR wide[256] = {0};
    if (title && !MultiByteToWideChar(CP_ACP, 0, title, -1, wide, 256)) wide[255] = 0;
    return SetConsoleTitleW(wide);
}
DWORD WINAPI GetConsoleTitleW(LPWSTR title, DWORD room)
{
    DWORD length = 0;
    pthread_mutex_lock(&mutex);
    if (!it.cells) return (DWORD)refused(ERROR_INVALID_HANDLE);
    while (it.title[length]) ++length;
    for (DWORD i = 0; title && i < room; ++i) if (title[i] = i + 1 < room ? it.title[i] : 0, !title[i]) break;
    return ended(TRUE), length;
}
DWORD WINAPI GetConsoleTitleA(LPSTR title, DWORD room)
{
    WCHAR wide[256];
    char text[768];
    if (!GetConsoleTitleW(wide, 256)) return 0;
    WideCharToMultiByte(CP_ACP, 0, wide, -1, text, sizeof text, NULL, NULL);
    if (title && room) lstrcpynA(title, text, (int)min(room, 768u));
    return (DWORD)strlen(text);
}

/* -- Writing ------------------------------------------------------------------------------------------------------------------------- */

static void show_cursor(void) /* the window follows it */
{
    const int down = it.cursor.Y > it.window.Bottom ? it.cursor.Y - it.window.Bottom : it.cursor.Y < it.window.Top ? it.cursor.Y - it.window.Top : 0;
    it.window.Top = (SHORT)(it.window.Top + down), it.window.Bottom = (SHORT)(it.window.Bottom + down);
}
static void next_line(void)
{
    if (++it.cursor.Y < it.size.Y) return;
    --it.cursor.Y;
    memmove(it.cells, it.cells + it.size.X, (size_t)(it.size.X * (it.size.Y - 1)) * sizeof *it.cells);
    for (int x = 0; x < it.size.X; ++x) *cell(x, it.cursor.Y) = (Cell){' ', it.colors};
}
static void put(WCHAR letter)
{
    if (it.modes[1] & ENABLE_PROCESSED_OUTPUT) {
        switch (letter) {
        case '\a': return;
        case '\b': if (it.cursor.X) --it.cursor.X; return;
        case '\r': it.cursor.X = 0; return;
        case '\n': it.cursor.X = 0, next_line(); return;
        case '\t': do put(' '); while (it.cursor.X % 8); return;
        default: break;
        }
    }
    *cell(it.cursor.X, it.cursor.Y) = (Cell){letter, it.colors};
    if (++it.cursor.X < it.size.X) return;
    if (it.modes[1] & ENABLE_WRAP_AT_EOL_OUTPUT) it.cursor.X = 0, next_line();
    else --it.cursor.X;
}
static void shows(const WCHAR *text, size_t count)
{
    pthread_mutex_lock(&mutex);
    for (size_t i = 0; it.cells && i < count; ++i) put(text[i]);
    if (it.cells) show_cursor();
    pthread_mutex_unlock(&mutex);
}
static WCHAR *widened(UINT page, const char *text, size_t size, int *count)
{
    *count = size && size < 1u << 30 ? MultiByteToWideChar(page, 0, text, (int)size, NULL, 0) : 0;
    WCHAR *wide = malloc(((size_t)*count + 1) * sizeof *wide);
    if (wide && *count) MultiByteToWideChar(page, 0, text, (int)size, wide, *count);
    return wide;
}
void kit_console_shows(const char *text, size_t size)
{
    int count;
    WCHAR *wide = widened(GetConsoleOutputCP(), text, size, &count);
    if (wide) shows(wide, (size_t)count);
    free(wide);
}

BOOL WINAPI WriteConsoleW(HANDLE console, LPCVOID text, DWORD count, LPDWORD written, LPVOID none)
{
    (void)none;
    if (written) *written = 0;
    if (!begun(console, SCREEN)) return FALSE;
    pthread_mutex_unlock(&mutex);
    if (count > 1u << 28 || (count && !text)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    char *utf8 = malloc((size_t)count * 3 + 1);
    if (!utf8) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    const int size = count ? WideCharToMultiByte(CP_UTF8, 0, text, (int)count, utf8, (int)count * 3, NULL, NULL) : 0;
    for (int done = 0; done < size;) { /* when nobody reads there any more, the console has it still */
        const ssize_t now = write(((const RRFile *)console)->fd, utf8 + done, (size_t)(size - done));
        if (now < 0 && errno == EINTR) continue;
        if (now <= 0) break;
        done += (int)now;
    }
    free(utf8);
    shows(text, count);
    if (written) *written = count;
    return TRUE;
}
BOOL WINAPI WriteConsoleA(HANDLE console, LPCVOID text, DWORD count, LPDWORD written, LPVOID none)
{
    int letters;
    WCHAR *wide = widened(GetConsoleOutputCP(), text, text ? count : 0, &letters);
    const BOOL good = wide && WriteConsoleW(console, wide, (DWORD)letters, written, none);
    free(wide);
    if (written && good) *written = count;
    return good;
}

/* -- The screen buffer --------------------------------------------------------------------------------------------------------------- */

BOOL WINAPI GetConsoleScreenBufferInfo(HANDLE console, PCONSOLE_SCREEN_BUFFER_INFO info)
{
    if (info) memset(info, 0, sizeof *info); /* for programs that do not look whether it worked */
    if (!begun(console, SCREEN)) return FALSE;
    if (!info) return refused(ERROR_INVALID_PARAMETER);
    *info = (CONSOLE_SCREEN_BUFFER_INFO){it.size, it.cursor, it.colors, it.window, {min(it.size.X, 240), min(it.size.Y, 63)}};
    return ended(TRUE);
}
BOOL WINAPI SetConsoleScreenBufferSize(HANDLE console, COORD size)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (size.X <= it.window.Right - it.window.Left || size.Y <= it.window.Bottom - it.window.Top || size.X * size.Y > MOST_CELLS) return refused(ERROR_INVALID_PARAMETER);
    Cell *cells = malloc((size_t)(size.X * size.Y) * sizeof *cells);
    if (!cells) return refused(ERROR_NOT_ENOUGH_MEMORY);
    for (int y = 0; y < size.Y; ++y) {
        for (int x = 0; x < size.X; ++x) cells[y * size.X + x] = x < it.size.X && y < it.size.Y ? *cell(x, y) : (Cell){' ', it.colors};
    }
    free(it.cells), it.cells = cells, it.size = size;
    it.cursor = (COORD){min(it.cursor.X, (SHORT)(size.X - 1)), min(it.cursor.Y, (SHORT)(size.Y - 1))};
    const int left = max(it.window.Right - size.X + 1, 0), up = max(it.window.Bottom - size.Y + 1, 0);
    it.window = (SMALL_RECT){(SHORT)(it.window.Left - left), (SHORT)(it.window.Top - up), (SHORT)(it.window.Right - left), (SHORT)(it.window.Bottom - up)};
    return ended(TRUE);
}
BOOL WINAPI SetConsoleWindowInfo(HANDLE console, BOOL absolute, const SMALL_RECT *window)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!window) return refused(ERROR_INVALID_PARAMETER);
    const SMALL_RECT was = absolute ? (SMALL_RECT){0} : it.window;
    const int left = was.Left + window->Left, top = was.Top + window->Top, right = was.Right + window->Right, bottom = was.Bottom + window->Bottom;
    if (left < 0 || top < 0 || right < left || bottom < top || right >= it.size.X || bottom >= it.size.Y) return refused(ERROR_INVALID_PARAMETER);
    it.window = (SMALL_RECT){(SHORT)left, (SHORT)top, (SHORT)right, (SHORT)bottom};
    return ended(TRUE);
}
COORD WINAPI GetLargestConsoleWindowSize(HANDLE console)
{
    if (!begun(console, SCREEN)) return (COORD){0, 0};
    pthread_mutex_unlock(&mutex);
    return (COORD){240, 63};
}
BOOL WINAPI SetConsoleTextAttribute(HANDLE console, WORD attributes)
{
    if (!begun(console, SCREEN)) return FALSE;
    it.colors = attributes;
    return ended(TRUE);
}
BOOL WINAPI SetConsoleCursorPosition(HANDLE console, COORD place)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!inside(place)) return refused(ERROR_INVALID_PARAMETER);
    it.cursor = place, show_cursor();
    return ended(TRUE);
}
BOOL WINAPI GetConsoleCursorInfo(HANDLE console, PCONSOLE_CURSOR_INFO info)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!info) return refused(ERROR_INVALID_PARAMETER);
    *info = it.shape;
    return ended(TRUE);
}
BOOL WINAPI SetConsoleCursorInfo(HANDLE console, const CONSOLE_CURSOR_INFO *info)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!info || !info->dwSize || info->dwSize > 100) return refused(ERROR_INVALID_PARAMETER);
    it.shape = *info;
    return ended(TRUE);
}

/* Cells that follow each other from a place on, over the ends of lines. */
typedef enum What { READ_LETTERS, READ_COLORS, WRITE_LETTERS, WRITE_COLORS, FILL_LETTERS, FILL_COLORS } What;
static BOOL along(HANDLE console, What what, WORD *words, DWORD count, COORD place, LPDWORD done)
{
    if (done) *done = 0;
    if (!begun(console, SCREEN)) return FALSE;
    if (!inside(place) || (count && !words)) return refused(ERROR_INVALID_PARAMETER);
    const DWORD room = (DWORD)((it.size.Y - place.Y) * it.size.X - place.X);
    Cell *at = cell(place.X, place.Y);
    count = min(count, room);
    for (DWORD i = 0; i < count; ++i, ++at) {
        switch (what) {
        case READ_LETTERS: words[i] = at->letter; break;
        case READ_COLORS: words[i] = at->colors; break;
        case WRITE_LETTERS: at->letter = words[i]; break;
        case WRITE_COLORS: at->colors = words[i]; break;
        case FILL_LETTERS: at->letter = *words; break;
        case FILL_COLORS: at->colors = *words; break;
        }
    }
    if (done) *done = count;
    return ended(TRUE);
}
static WCHAR wide_one(char letter)
{
    WCHAR wide = '?';
    MultiByteToWideChar(GetConsoleOutputCP(), 0, &letter, 1, &wide, 1);
    return wide;
}
static char narrow_one(WCHAR letter)
{
    char out[8] = "?";
    WideCharToMultiByte(GetConsoleOutputCP(), 0, &letter, 1, out, sizeof out, NULL, NULL);
    return out[0];
}
BOOL WINAPI FillConsoleOutputCharacterW(HANDLE console, WCHAR letter, DWORD count, COORD place, LPDWORD done) { return along(console, FILL_LETTERS, &letter, count, place, done); }
BOOL WINAPI FillConsoleOutputCharacterA(HANDLE console, CHAR letter, DWORD count, COORD place, LPDWORD done) { return FillConsoleOutputCharacterW(console, wide_one(letter), count, place, done); }
BOOL WINAPI FillConsoleOutputAttribute(HANDLE console, WORD attributes, DWORD count, COORD place, LPDWORD done) { return along(console, FILL_COLORS, &attributes, count, place, done); }
BOOL WINAPI WriteConsoleOutputCharacterW(HANDLE console, LPCWSTR text, DWORD count, COORD place, LPDWORD done) { return along(console, WRITE_LETTERS, (WORD *)(uintptr_t)text, count, place, done); }
BOOL WINAPI WriteConsoleOutputCharacterA(HANDLE console, LPCSTR text, DWORD count, COORD place, LPDWORD done)
{
    int letters;
    WCHAR *wide = widened(GetConsoleOutputCP(), text, text ? count : 0, &letters);
    const BOOL good = wide && WriteConsoleOutputCharacterW(console, wide, (DWORD)letters, place, done);
    return free(wide), good;
}
BOOL WINAPI WriteConsoleOutputAttribute(HANDLE console, const WORD *attributes, DWORD count, COORD place, LPDWORD done) { return along(console, WRITE_COLORS, (WORD *)(uintptr_t)attributes, count, place, done); }
BOOL WINAPI ReadConsoleOutputCharacterW(HANDLE console, LPWSTR text, DWORD count, COORD place, LPDWORD done) { return along(console, READ_LETTERS, (WORD *)text, count, place, done); }
BOOL WINAPI ReadConsoleOutputCharacterA(HANDLE console, LPSTR text, DWORD count, COORD place, LPDWORD done)
{
    DWORD got = 0;
    count = min(count, (DWORD)MOST_CELLS);
    WCHAR *wide = malloc(((size_t)count + 1) * sizeof *wide);
    const BOOL good = wide && ReadConsoleOutputCharacterW(console, wide, count, place, &got);
    for (DWORD i = 0; good && text && i < got; ++i) text[i] = narrow_one(wide[i]);
    if (done) *done = got;
    return free(wide), good;
}
BOOL WINAPI ReadConsoleOutputAttribute(HANDLE console, LPWORD attributes, DWORD count, COORD place, LPDWORD done) { return along(console, READ_COLORS, attributes, count, place, done); }

/* A rectangle of cells, between the screen and the program's own. The region becomes what was really moved. */
static BOOL block(HANDLE console, CHAR_INFO *cells, COORD size, COORD from, PSMALL_RECT region, bool write, bool wide)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!cells || !region || size.X <= 0 || size.Y <= 0 || from.X < 0 || from.Y < 0) return refused(ERROR_INVALID_PARAMETER);
    const int left = max(region->Left, 0), top = max(region->Top, 0), x0 = from.X + left - region->Left, y0 = from.Y + top - region->Top;
    const int right = min(min((int)region->Right, it.size.X - 1), left + size.X - 1 - x0), bottom = min(min((int)region->Bottom, it.size.Y - 1), top + size.Y - 1 - y0);
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            CHAR_INFO *own = cells + (y - top + y0) * size.X + x - left + x0;
            Cell *at = cell(x, y);
            if (write) *at = (Cell){wide ? own->Char.UnicodeChar : wide_one(own->Char.AsciiChar), own->Attributes};
            else if (own->Char.UnicodeChar = at->letter, own->Attributes = at->colors, !wide) own->Char.UnicodeChar = (BYTE)narrow_one(at->letter);
        }
    }
    *region = (SMALL_RECT){(SHORT)left, (SHORT)top, (SHORT)right, (SHORT)bottom};
    return ended(TRUE);
}
BOOL WINAPI WriteConsoleOutputA(HANDLE console, const CHAR_INFO *cells, COORD size, COORD from, PSMALL_RECT region) { return block(console, (CHAR_INFO *)(uintptr_t)cells, size, from, region, true, false); }
BOOL WINAPI WriteConsoleOutputW(HANDLE console, const CHAR_INFO *cells, COORD size, COORD from, PSMALL_RECT region) { return block(console, (CHAR_INFO *)(uintptr_t)cells, size, from, region, true, true); }
BOOL WINAPI ReadConsoleOutputA(HANDLE console, PCHAR_INFO cells, COORD size, COORD to, PSMALL_RECT region) { return block(console, cells, size, to, region, false, false); }
BOOL WINAPI ReadConsoleOutputW(HANDLE console, PCHAR_INFO cells, COORD size, COORD to, PSMALL_RECT region) { return block(console, cells, size, to, region, false, true); }

static bool holds(const SMALL_RECT *area, int x, int y) { return !area || (x >= area->Left && x <= area->Right && y >= area->Top && y <= area->Bottom); }
static BOOL scroll(HANDLE console, const SMALL_RECT *part, const SMALL_RECT *clip, COORD to, Cell fill)
{
    if (!begun(console, SCREEN)) return FALSE;
    if (!part) return refused(ERROR_INVALID_PARAMETER);
    const size_t bytes = (size_t)(it.size.X * it.size.Y) * sizeof(Cell);
    Cell *before = malloc(bytes);
    if (!before) return refused(ERROR_NOT_ENOUGH_MEMORY);
    memcpy(before, it.cells, bytes);
    for (int y = 0; y < it.size.Y; ++y) {
        for (int x = 0; x < it.size.X; ++x) {
            if (!holds(clip, x, y)) continue;
            const int from_x = x - to.X + part->Left, from_y = y - to.Y + part->Top;
            if (holds(part, from_x, from_y) && from_x >= 0 && from_y >= 0 && from_x < it.size.X && from_y < it.size.Y) *cell(x, y) = before[from_y * it.size.X + from_x];
            else if (holds(part, x, y)) *cell(x, y) = fill;
        }
    }
    free(before);
    return ended(TRUE);
}
BOOL WINAPI ScrollConsoleScreenBufferW(HANDLE console, const SMALL_RECT *part, const SMALL_RECT *clip, COORD to, const CHAR_INFO *fill) { return scroll(console, part, clip, to, fill ? (Cell){fill->Char.UnicodeChar, fill->Attributes} : (Cell){' ', 7}); }
BOOL WINAPI ScrollConsoleScreenBufferA(HANDLE console, const SMALL_RECT *part, const SMALL_RECT *clip, COORD to, const CHAR_INFO *fill) { return scroll(console, part, clip, to, fill ? (Cell){wide_one(fill->Char.AsciiChar), fill->Attributes} : (Cell){' ', 7}); }

/* -- What is typed ------------------------------------------------------------------------------------------------------------------- */

BOOL WINAPI ReadConsoleA(HANDLE console, LPVOID text, DWORD room, LPDWORD got, LPVOID control)
{
    (void)control;
    if (got) *got = 0;
    if (!begun(console, TYPED)) return FALSE;
    pthread_mutex_unlock(&mutex);
    return ReadFile(console, text, room, got, NULL); /* a line, as a terminal gives it */
}
BOOL WINAPI ReadConsoleW(HANDLE console, LPVOID text, DWORD room, LPDWORD got, LPVOID control)
{
    DWORD size = 0;
    char *line = malloc((size_t)room + 1);
    const BOOL good = line && ReadConsoleA(console, line, room, &size, control);
    if (good) size = (DWORD)MultiByteToWideChar(CP_UTF8, 0, line, (int)size, text, (int)room);
    if (got) *got = size;
    return free(line), good;
}
/* Only what the program itself puts in the list: a terminal does not tell of keys. */
static BOOL events(HANDLE console, INPUT_RECORD *records, DWORD room, LPDWORD got, bool take)
{
    if (got) *got = 0;
    if (!begun(console, TYPED)) return FALSE;
    if (room && !records) return refused(ERROR_INVALID_PARAMETER);
    const DWORD count = min(room, it.event_count);
    if (count) memcpy(records, it.events, count * sizeof *records);
    if (take) it.event_count -= count, memmove(it.events, it.events + count, it.event_count * sizeof *it.events);
    if (got) *got = count;
    ended(TRUE);
    if (take && !count) Sleep(10); /* Windows waits for one; a program that asks in a loop shall not use the whole processor */
    return TRUE;
}
BOOL WINAPI PeekConsoleInputA(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got) { return events(console, records, room, got, false); }
BOOL WINAPI PeekConsoleInputW(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got) { return events(console, records, room, got, false); }
BOOL WINAPI ReadConsoleInputA(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got) { return events(console, records, room, got, true); }
BOOL WINAPI ReadConsoleInputW(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got) { return events(console, records, room, got, true); }
BOOL WINAPI GetNumberOfConsoleInputEvents(HANDLE console, LPDWORD count)
{
    if (count) *count = 0;
    if (!begun(console, TYPED)) return FALSE;
    if (count) *count = it.event_count;
    return ended(TRUE);
}
BOOL WINAPI WriteConsoleInputW(HANDLE console, const INPUT_RECORD *records, DWORD count, LPDWORD written)
{
    if (written) *written = 0;
    if (!begun(console, TYPED)) return FALSE;
    if (count && !records) return refused(ERROR_INVALID_PARAMETER);
    count = min(count, MOST_EVENTS - it.event_count);
    if (count) memcpy(it.events + it.event_count, records, count * sizeof *records), it.event_count += count;
    if (written) *written = count;
    return ended(TRUE);
}
BOOL WINAPI WriteConsoleInputA(HANDLE console, const INPUT_RECORD *records, DWORD count, LPDWORD written) { return WriteConsoleInputW(console, records, count, written); }
BOOL WINAPI FlushConsoleInputBuffer(HANDLE console)
{
    if (!begun(console, TYPED)) return FALSE;
    it.event_count = 0;
    return ended(TRUE);
}
