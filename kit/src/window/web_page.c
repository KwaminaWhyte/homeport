/* Pages of HTML as text. Pictures, links, forms, scripts and styles are left out, and nothing is fetched from the internet.
 * Which marks begin a line and which characters have names is in the HTML Standard. */
#include "web_page.h"
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { INNER = 1, MARGIN = 6, LARGEST = 16 << 20 };

typedef struct Out {
    WCHAR *text;
    size_t length, room;
    int lines;  /* how many ends of lines have to stand before the next letter */
    bool space; /* one belongs there */
    bool exact; /* in <pre> every space and line counts */
} Out;

static void put(Out *out, WCHAR letter)
{
    if (out->length + 2 > out->room) {
        WCHAR *more = realloc(out->text, (out->room = out->room * 2 + 256) * sizeof *more);
        if (!more) free(out->text), out->length = 0, out->room = 0;
        out->text = more;
        if (!more) return;
    }
    out->text[out->length++] = letter;
}
static void put_letter(Out *out, WCHAR letter)
{
    if (out->length) for (; out->lines; --out->lines) put(out, '\r'), put(out, '\n'), out->space = false;
    if (out->space && out->length) put(out, ' ');
    out->lines = 0, out->space = false;
    put(out, letter);
}
static void end_line(Out *out, int lines) { out->lines = max(out->lines, lines), out->space = false; }

static bool blank(WCHAR c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f'; }
static WCHAR small(WCHAR c) { return c >= 'A' && c <= 'Z' ? (WCHAR)(c + 32) : c; }
static bool is_letter(WCHAR c) { return small(c) >= 'a' && small(c) <= 'z'; }
static bool is_digit(WCHAR c) { return c >= '0' && c <= '9'; }

static bool among(const char *word, const char *const *words)
{
    for (; *words; ++words) if (!strcmp(word, *words)) return true;
    return false;
}

/* &amp; and the like, at `at`, which is behind the &. Returns how long it is, or 0 when it is only an &. */
static int put_named(Out *out, const WCHAR *at, const WCHAR *end)
{
    static const struct { const char *name; WCHAR letter; } names[] = {
        {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xa0}, {"copy", 0xa9}, {"reg", 0xae}, {"deg", 0xb0}, {"plusmn", 0xb1}, {"sup2", 0xb2},
        {"sup3", 0xb3}, {"micro", 0xb5}, {"middot", 0xb7}, {"frac12", 0xbd}, {"times", 0xd7}, {"szlig", 0xdf}, {"auml", 0xe4}, {"ouml", 0xf6}, {"uuml", 0xfc}, {"Auml", 0xc4},
        {"Ouml", 0xd6}, {"Uuml", 0xdc}, {"eacute", 0xe9}, {"egrave", 0xe8}, {"agrave", 0xe0}, {"ccedil", 0xe7}, {"ndash", 0x2013}, {"mdash", 0x2014}, {"lsquo", 0x2018},
        {"rsquo", 0x2019}, {"ldquo", 0x201c}, {"rdquo", 0x201d}, {"bull", 0x2022}, {"hellip", 0x2026}, {"trade", 0x2122}, {"rarr", 0x2192}, {"minus", 0x2212}};
    char name[12];
    int length = 0;
    while (at + length < end && length < (int)sizeof name - 1 && (is_letter(at[length]) || is_digit(at[length]) || (!length && at[length] == '#')))
        name[length] = (char)at[length], ++length;
    name[length] = 0;
    const bool closed = at + length < end && at[length] == ';';
    if (name[0] == '#') {
        const bool hex = small((WCHAR)name[1]) == 'x';
        char *rest;
        unsigned long number = strtoul(name + 1 + hex, &rest, hex ? 16 : 10);
        if (rest == name + 1 + hex || *rest || !number || number > 0x10ffff) return 0;
        if (number > 0xffff) put_letter(out, (WCHAR)(0xd800 + ((number - 0x10000) >> 10))), number = 0xdc00 + ((number - 0x10000) & 0x3ff);
        put_letter(out, (WCHAR)number);
        return length + closed;
    }
    for (size_t i = 0; closed && i < sizeof names / sizeof *names; ++i) if (!strcmp(name, names[i].name)) return put_letter(out, names[i].letter), length + 1;
    return 0;
}

/* Behind the > of a mark, or the end. A > in quotes is a part of it. */
static const WCHAR *mark_end(const WCHAR *at, const WCHAR *end)
{
    WCHAR quote = 0, before = 0;
    for (; at < end; ++at) {
        if (quote) quote = *at == quote ? 0 : quote;
        else if (*at == '>') return at + 1;
        else if ((*at == '"' || *at == '\'') && before == '=') quote = *at;
        if (!blank(*at)) before = *at;
    }
    return end;
}
/* Behind the end of <name>, which holds no text for the reader. */
static const WCHAR *whole_end(const WCHAR *at, const WCHAR *end, const char *name)
{
    const size_t length = strlen(name);
    for (; at + length + 2 <= end; ++at) {
        if (at[0] != '<' || at[1] != '/') continue;
        size_t same = 0;
        while (same < length && small(at[2 + same]) == (WCHAR)name[same]) ++same;
        if (same == length) return mark_end(at, end);
    }
    return end;
}

/* A mark, at its <. Returns what is behind it. */
static const WCHAR *put_mark(Out *out, const WCHAR *at, const WCHAR *end)
{
    static const char *const apart[] = {"p", "h1", "h2", "h3", "h4", "h5", "h6", "ul", "ol", "dl", "table", "blockquote", "pre", "hr", NULL};
    static const char *const lines[] = {"br", "div", "tr", "li", "dt", "dd", "center", "form", "section", "article", "header", "footer", "caption", "body", NULL};
    static const char *const hidden[] = {"script", "style", "title", "select", "textarea", "object", "noscript", NULL};
    if (end - at >= 4 && at[1] == '!' && at[2] == '-' && at[3] == '-') {
        for (at += 4; at + 3 <= end; ++at) if (at[0] == '-' && at[1] == '-' && at[2] == '>') return at + 3;
        return end;
    }
    char name[16];
    int length = 0;
    const bool closes = at[1] == '/';
    const WCHAR *from = at + 1 + closes, *after = mark_end(at, end);
    while (from + length < end && length < (int)sizeof name - 1 && (is_letter(from[length]) || is_digit(from[length]))) name[length] = (char)small(from[length]), ++length;
    name[length] = 0;
    if (!closes && among(name, hidden)) return whole_end(after, end, name);
    if (!strcmp(name, "pre")) out->exact = !closes;
    if (among(name, apart)) end_line(out, 2);
    else if (!strcmp(name, "br")) out->lines = min(out->lines + 1, 3), out->space = false;
    else if (among(name, lines)) end_line(out, 1);
    if (!strcmp(name, "li") && !closes) put_letter(out, 0x2022), out->space = true;
    if ((!strcmp(name, "td") || !strcmp(name, "th")) && closes) out->space = true;
    return after;
}

WCHAR *kit_web_page_text(const WCHAR *html, int length)
{
    Out out = {.text = calloc(256, sizeof(WCHAR)), .room = 256};
    const WCHAR *at = html, *end = html + length;
    while (at < end && *at && out.text) {
        const WCHAR letter = *at;
        const WCHAR next = at + 1 < end ? at[1] : 0;
        if (letter == '<' && (is_letter(next) || next == '/' || next == '!' || next == '?')) at = put_mark(&out, at, end);
        else {
            ++at;
            if (letter == '\n' && out.exact) out.lines = min(out.lines + 1, 3);
            else if (blank(letter) && !out.exact) out.space = out.space || (out.length && !out.lines);
            else if (letter == '\r') continue;
            else {
                const int more = letter == '&' ? put_named(&out, at, end) : 0;
                if (more) at += more;
                else put_letter(&out, letter);
            }
        }
    }
    if (out.text) out.text[out.length] = 0;
    return out.text;
}

/* The window */

static LRESULT CALLBACK page_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND inner = GetDlgItem(hwnd, INNER);
    switch (message) {
    case WM_CREATE:
        inner = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 0, 0, 0, 0, hwnd, (HMENU)INNER, NULL, NULL);
        SendMessageA(inner, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        return inner ? 0 : -1;
    case WM_SIZE: MoveWindow(inner, MARGIN, MARGIN, max(LOWORD(lparam) - MARGIN, 0), max(HIWORD(lparam) - 2 * MARGIN, 0), TRUE); return 0;
    case WM_SETFOCUS: SetFocus(inner); return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wparam, RGB(0, 0, 0)), SetBkColor((HDC)wparam, RGB(255, 255, 255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

HWND kit_web_page_make(HWND parent, const RECT *place)
{
    static const char name[] = "Internet Explorer_Server"; /* as Windows calls it */
    static bool known;
    if (!IsWindow(parent)) return NULL;
    if (!known) {
        const WNDCLASSA class = {.lpfnWndProc = page_proc, .hbrBackground = GetStockObject(WHITE_BRUSH), .hCursor = LoadCursorA(NULL, IDC_ARROW), .lpszClassName = name};
        known = RegisterClassA(&class) != 0;
        fprintf(stderr, "web page: the program shows pages in its own window; only their text is shown\n");
    }
    const RECT at = place ? *place : (RECT){0, 0, 0, 0};
    return CreateWindowExA(0, name, "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, at.left, at.top, at.right - at.left, at.bottom - at.top, parent, NULL, NULL, NULL);
}

void kit_web_page_show(HWND page, const WCHAR *html, int length)
{
    WCHAR *text = kit_web_page_text(html, length);
    if (text) SetWindowTextW(GetDlgItem(page, INNER), text);
    free(text);
}

/* The path in a file's address: file:///C:/folder/page.htm#part, or the path itself. */
static void file_path(const WCHAR *address, WCHAR *out, size_t room)
{
    static const char scheme[] = "file:";
    size_t same = 0, length = 0;
    while (scheme[same] && small(address[same]) == (WCHAR)scheme[same]) ++same;
    const bool is_address = !scheme[same];
    if (is_address) for (address += same; *address == '/' || *address == '\\';) ++address;
    for (; *address && length + 1 < room && !(*address == '#' || (is_address && *address == '?')); ++address) {
        unsigned high, low;
        char pair[3] = {0};
        WCHAR letter = *address == '/' ? '\\' : *address;
        if (is_address && letter == '%' && address[1] && address[2]) {
            pair[0] = (char)address[1], pair[1] = (char)address[2];
            if (sscanf(pair, "%1x%1x", &high, &low) == 2) letter = (WCHAR)(high * 16 + low), address += 2;
        }
        out[length++] = letter;
    }
    out[length] = 0;
}

static WCHAR *read_page(const WCHAR *path, int *length)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(file, NULL), got = 0;
    char *bytes = size < LARGEST ? malloc((size_t)size + 2) : NULL;
    const bool good = bytes && ReadFile(file, bytes, size, &got, NULL);
    CloseHandle(file);
    WCHAR *wide = NULL;
    if (good && got >= 2 && !memcmp(bytes, "\xff\xfe", 2)) {
        *length = (int)(got / 2) - 1;
        if ((wide = malloc(got + 2))) memcpy(wide, bytes + 2, (size_t)*length * 2);
    } else if (good) {
        const char *from = got >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3) ? bytes + 3 : bytes;
        const int count = (int)(got - (DWORD)(from - bytes));
        UINT page = CP_UTF8;
        *length = count ? MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, from, count, NULL, 0) : 0;
        if (count && !*length) *length = MultiByteToWideChar(page = CP_ACP, 0, from, count, NULL, 0);
        if ((wide = malloc(((size_t)*length + 1) * sizeof *wide)) && *length) MultiByteToWideChar(page, 0, from, count, wide, *length);
    }
    free(bytes);
    return wide;
}

bool kit_web_page_go(HWND page, const WCHAR *address)
{
    static const char about[] = "about:";
    WCHAR path[1024];
    int length = 0;
    size_t same = 0;
    while (about[same] && small(address[same]) == (WCHAR)about[same]) ++same;
    if (!about[same]) return kit_web_page_show(page, address, 0), true;
    file_path(address, path, sizeof path / sizeof *path);
    WCHAR *html = read_page(path, &length);
    if (html) kit_web_page_show(page, html, length);
    else SetWindowTextW(GetDlgItem(page, INNER), address);
    free(html);
    return html != NULL;
}
