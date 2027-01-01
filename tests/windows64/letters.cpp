// Fonts as outlines, lines of glyphs, the mouse that leaves a window, a picture's pixels, and what this Windows does not have.
#include "report.h"

typedef long long i64;
struct Rect { int left, top, right, bottom; };
struct Point { int x, y; };
struct Metrics { int height, ascent, descent, inside, outside, average, widest, weight, overhang, x, y; wchar_t first, last, instead, space; u8 italic, underlined, struck, pitch, set; };
struct Outline { u32 size; Metrics text; u8 filler, panose[10]; u32 selection, kind; int rise, run, angle; u32 em; int ascent, descent; u32 gap, capital, x_height; Rect box;
    int mac_ascent, mac_descent; u32 mac_gap, least; Point places[4]; u32 strike; int strike_at, under, under_at; char *family, *face, *style, *full; };
struct Glyph { u32 width, height; Point origin; short across, down; };
struct Fixed { u16 part; short whole; };
struct Matrix { Fixed a, b, c, d; };
struct Widths { int a; u32 b; int c; };
struct Font { int height, width, escapement, orientation, weight; u8 italic, underlined, struck, set, precision, clip, quality, pitch; wchar_t face[32]; };
struct Item { int place; u16 script, state; };
struct Track { u32 size, flags; HANDLE window; u32 hover; };
struct ClassA { u32 style; i64 (*procedure)(HANDLE, u32, u64, i64); int class_extra, window_extra; HANDLE module, icon, cursor, brush; const char *menu, *name; };
struct Message { HANDLE window; u32 message; u64 wparam; i64 lparam; u32 time; int x, y; };
struct Bitmap { u32 size; int width, height; u16 planes, bits; u32 compression, bytes; int x, y; u32 used, important; };
struct Midi { u16 maker, product; u32 version; wchar_t name[32]; u16 kind, voices, notes, channels; u32 support; };
static_assert(sizeof(Metrics) == 60 && sizeof(Outline) == 232 && sizeof(Glyph) == 20 && sizeof(Font) == 92 && sizeof(Track) == 24 && sizeof(Midi) == 84);

API HANDLE LoadLibraryA(const char *);
API void *GetProcAddress(HANDLE, const char *);
API HANDLE CreateCompatibleDC(HANDLE);
API HANDLE CreateCompatibleBitmap(HANDLE, int, int);
API HANDLE CreateFontA(int, int, int, int, int, u32, u32, u32, u32, u32, u32, u32, u32, const char *);
API HANDLE SelectObject(HANDLE, HANDLE);
API int DeleteObject(HANDLE);
API int DeleteDC(HANDLE);
API HANDLE GetDC(HANDLE);
API u32 SetPixel(HANDLE, int, int, u32);
API int GetDIBits(HANDLE, HANDLE, u32, u32, void *, Bitmap *, u32);
API int OpenClipboard(HANDLE);
API int CloseClipboard();
API int EmptyClipboard();
API HANDLE SetClipboardData(u32, HANDLE);
API HANDLE GetClipboardData(u32);
API HANDLE GlobalAlloc(u32, u64);
API void *GlobalLock(HANDLE);
API int SetDIBits(HANDLE, HANDLE, u32, u32, const void *, const void *, u32);
API HANDLE CreateDIBitmap(HANDLE, const void *, u32, const void *, const void *, u32);
API HANDLE CreatePalette(const void *);
API HANDLE SelectPalette(HANDLE, HANDLE, int);
API u32 GetPixel(HANDLE, int, int);
API u32 GetObjectType(HANDLE);
API u32 GetNearestPaletteIndex(HANDLE, u32);
API u32 GetOutlineTextMetricsW(HANDLE, u32, Outline *);
API u32 GetGlyphIndicesW(HANDLE, const wchar_t *, int, u16 *, u32);
API u32 GetGlyphOutlineW(HANDLE, u32, u32, Glyph *, u32, void *, const Matrix *);
API int GetCharABCWidthsW(HANDLE, u32, u32, Widths *);
API int GetTextExtentPoint32A(HANDLE, const char *, int, Point *);
API int GetTextCharsetInfo(HANDLE, void *, u32);
API int SetProcessPriorityBoost(HANDLE, int);
API int GetProcessPriorityBoost(HANDLE, int *);
API int EnumFontFamiliesExW(HANDLE, Font *, int (*)(const Font *, const Metrics *, u32, i64), i64, u32);
API int ChoosePixelFormat(HANDLE, const void *);
API int ScriptItemize(const wchar_t *, int, int, const void *, const void *, Item *, int *);
API int ScriptShape(HANDLE, void **, const wchar_t *, int, int, void *, u16 *, u16 *, u16 *, int *);
API int ScriptPlace(HANDLE, void **, const u16 *, int, const u16 *, void *, int *, Point *, Widths *);
API int ScriptLayout(int, const u8 *, int *, int *);
API int ScriptGetLogicalWidths(const void *, int, int, const int *, const u16 *, const u16 *, int *);
API int ScriptBreak(const wchar_t *, int, const void *, u8 *);
API int ScriptFreeCache(void **);
API int TrackMouseEvent(Track *);
API int GetUpdateRect(HANDLE, Rect *, int);
API int SetCursorPos(int, int);
API int ToUnicode(u32, u32, const u8 *, wchar_t *, int, u32);
API u16 RegisterClassA(const ClassA *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API i64 DefWindowProcA(HANDLE, u32, u64, i64);
API int ShowWindow(HANDLE, int);
API int UpdateWindow(HANDLE);
API int InvalidateRect(HANDLE, const Rect *, int);
API int PeekMessageA(Message *, HANDLE, u32, u32, u32);
API i64 DispatchMessageA(const Message *);
API u32 midiOutGetDevCapsW(u64, Midi *, u32);
API u32 waveOutGetErrorTextW(u32, wchar_t *, u32);
API u32 midiInGetNumDevs();
API HANDLE SetupDiGetClassDevsA(const void *, const char *, HANDLE, u32);
API int SetupDiEnumDeviceInfo(HANDLE, u32, void *);
API int SetupDiDestroyDeviceInfoList(HANDLE);
struct Proxies { int search; wchar_t *script, *proxy, *bypass; };
struct ProxyInfo { u32 access; wchar_t *proxy, *bypass; };
API int WinHttpGetIEProxyConfigForCurrentUser(Proxies *);
API int WinHttpGetDefaultProxyConfiguration(ProxyInfo *);
API int WinHttpGetProxyForUrl(HANDLE, const wchar_t *, void *, ProxyInfo *);

static bool same(const wchar_t *a, const wchar_t *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static int fonts, arials;
static int each_font(const Font *font, const Metrics *metrics, u32 kind, i64 data)
{
    ++fonts;
    arials += same(font->face, L"Arial") && metrics->height > 0 && kind == 4 && data == 99;
    return 1;
}
static void glyphs(HANDLE dc)
{
    static union { Outline outline; char room[2048]; } m;
    const u32 size = GetOutlineTextMetricsW(dc, 0, nullptr);
    say("the measures of a font", size > sizeof(Outline) && size < sizeof m && GetOutlineTextMetricsW(dc, size, &m.outline) == size && m.outline.em == 2048 && m.outline.text.height > 30 && m.outline.descent < 0);
    say("and its name", same((const wchar_t *)(m.room + (u64)m.outline.family), L"Arial"));
    u16 index[3] = {};
    say("glyphs by their letters", GetGlyphIndicesW(dc, L"A\xe000l", 3, index, 1) == 3 && index[0] && index[1] == 0xffff && index[2] && index[0] != index[2]);
    const Matrix plain = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    static u8 dots[4096], other[4096];
    Glyph g = {}, again = {};
    const u32 room = GetGlyphOutlineW(dc, 'A', 6, &g, 0, nullptr, &plain); // GGO_GRAY8_BITMAP
    say("the size of a letter's picture", room == ((g.width + 3) & ~3u) * g.height && g.width > 10 && g.width < 40 && g.origin.y == (int)g.height && g.across > 15);
    const u32 made = room <= sizeof dots ? GetGlyphOutlineW(dc, 'A', 6, &g, room, dots, &plain) : 0;
    u32 full = 0, more = 0;
    for (u32 i = 0; i < room && i < sizeof dots; ++i) full += dots[i] == 64, more += dots[i] > 64;
    say("a picture with grey edges", made == room && full > 50 && !more && !dots[0]);
    bool equal = GetGlyphOutlineW(dc, index[0], 6 | 0x80, &again, room, other, &plain) == room && again.width == g.width; // GGO_GLYPH_INDEX
    for (u32 i = 0; i < room && i < sizeof dots; ++i) equal &= dots[i] == other[i];
    say("the same by the glyph's number", equal);
    // A T as lines: a header of 16 bytes, then one closed row of eight lines, the last of which ends where the first began.
    static u32 row[64];
    const u32 bytes = GetGlyphOutlineW(dc, 'T', 2, &again, sizeof row, row, &plain); // GGO_NATIVE
    say("a letter's outline is closed, flat lines too", bytes == 16 + 4 + 8 * 8 && row[0] == bytes && row[1] == 24 && row[4] == (8u << 16 | 1) && row[2] == row[19] && row[3] == row[20]);
    say("no picture for a space", GetGlyphOutlineW(dc, ' ', 6, &g, 0, nullptr, &plain) == 0 && g.across > 0);
    Font all = {};
    all.set = 1; // DEFAULT_CHARSET
    EnumFontFamiliesExW(dc, &all, each_font, 99, 0);
    say("the fonts of the computer", fonts >= 2 && arials == 1);
}
static void lines(HANDLE dc)
{
    static const wchar_t text[] = L"Two words";
    Item items[3] = {};
    int count = 0, made = 0, advances[16] = {}, widths[16] = {};
    void *cache = nullptr;
    u16 index[16] = {}, cluster[16] = {}, shown[16] = {};
    Point offsets[16] = {}, size = {};
    Widths all = {};
    say("a text in runs", ScriptItemize(text, 9, 3, nullptr, nullptr, items, &count) == 0 && count == 1 && items[0].place == 0 && items[1].place == 9);
    say("shaping asks for the device first", ScriptShape(nullptr, &cache, text, 9, 16, &items[0].script, index, cluster, shown, &made) == (int)0x8000000a);
    say("letters to glyphs", ScriptShape(dc, &cache, text, 9, 16, &items[0].script, index, cluster, shown, &made) == 0 && made == 9 && index[0] && cluster[8] == 8 && index[2] == index[5]);
    say("where they go", ScriptPlace(dc, &cache, index, made, shown, &items[0].script, advances, offsets, &all) == 0);
    int total = 0, whole = 0;
    for (int i = 0; i < 9; ++i) total += advances[i];
    GetTextExtentPoint32A(dc, "Two words", 9, &size);
    u32 signature[7] = {9, 9, 9, 9, 9, 9, 9};
    say("the letters of a western font", GetTextCharsetInfo(dc, signature, 0) == 0 && !signature[0] && !signature[5] && signature[6] == 9);
    int off = 9;
    say("no more speed is asked for than there is", SetProcessPriorityBoost((HANDLE)-1, 1) && GetProcessPriorityBoost((HANDLE)-1, &off) && !off);
    say("as wide as the text", total == all.a + (int)all.b + all.c && total >= size.x - 9 && total <= size.x + 9);
    say("widths by letter", ScriptGetLogicalWidths(&items[0].script, 9, made, advances, cluster, shown, widths) == 0);
    for (int i = 0; i < 9; ++i) whole += widths[i];
    u8 breaks[9] = {};
    say("where a line may end", whole == total && ScriptBreak(text, 9, &items[0].script, breaks) == 0 && breaks[3] & 2 && breaks[4] & 1 && !(breaks[5] & 1) && !(breaks[0] & 1));
    const u8 levels[] = {0, 1, 2, 1, 0};
    int order[5] = {}, places[5] = {};
    say("runs in two directions", ScriptLayout(5, levels, order, places) == 0 && order[0] == 0 && order[1] == 3 && order[2] == 2 && order[3] == 1 && order[4] == 4 && places[1] == 3);
    say("the end of it", ScriptFreeCache(&cache) == 0 && !cache);
}
static void picture(HANDLE dc)
{
    HANDLE bitmap = CreateCompatibleBitmap(dc, 5, 3), before = SelectObject(dc, bitmap);
    SetPixel(dc, 1, 0, 0x0000ff), SetPixel(dc, 4, 2, 0xff8000);
    SelectObject(dc, before);
    Bitmap info = {sizeof info};
    say("what a bitmap is like", GetDIBits(dc, bitmap, 0, 3, nullptr, &info, 0) == 3 && info.width == 5 && info.height == 3 && info.bits == 32);
    u32 dots[15] = {};
    info = {sizeof info, 5, -3, 1, 32};
    say("its pixels from the top", GetDIBits(dc, bitmap, 0, 3, dots, &info, 0) == 3 && (dots[1] & 0xffffff) == 0xff0000 && (dots[14] & 0xffffff) == 0x0080ff);
    info.height = 3;
    say("and from the bottom", GetDIBits(dc, bitmap, 0, 3, dots, &info, 0) == 3 && (dots[11] & 0xffffff) == 0xff0000 && (dots[4] & 0xffffff) == 0x0080ff);
    DeleteObject(bitmap);
}

static int left, hovered;
static i64 procedure(HANDLE window, u32 message, u64 w, i64 l)
{
    left += message == 0x2a3, hovered += message == 0x2a1;
    return DefWindowProcA(window, message, w, l);
}
static void palette()
{
    static const u8 log[] = {0, 3, 2, 0, 10, 20, 30, 0, 40, 50, 60, 0};
    HANDLE dc = CreateCompatibleDC(nullptr), palette = CreatePalette(log), before = SelectPalette(dc, palette, 0);
    struct { Bitmap header; u16 numbers[256]; } info = {{40, 2, 1, 1, 8, 0, 0, 0, 0, 2, 0}, {1, 0}};
    static const u8 row[4] = {0, 1};
    HANDLE bitmap = CreateDIBitmap(dc, &info, 4, row, &info, 1), old = SelectObject(dc, bitmap);
    say("a palette is an object", palette && before && GetObjectType(palette) == 5 && GetNearestPaletteIndex(palette, 0x3c3229) == 1);
    say("a picture by numbers of colors", bitmap && GetPixel(dc, 0, 0) == 0x3c3228 && GetPixel(dc, 1, 0) == 0x1e140a);
    info.numbers[0] = 0;
    say("and its rows again", SetDIBits(dc, bitmap, 0, 1, row, &info, 1) == 1 && GetPixel(dc, 0, 0) == 0x1e140a);
    say("the palette before it", SelectPalette(dc, before, 0) == palette && DeleteObject(palette));
    SelectObject(dc, old), DeleteDC(dc), DeleteObject(bitmap);
}

static void clipboard()
{
    HANDLE block = GlobalAlloc(2, 4);
    auto text = static_cast<wchar_t *>(GlobalLock(block));
    text[0] = 0xe9, text[1] = 0;
    say("text goes to the clipboard and comes back", OpenClipboard(nullptr) && EmptyClipboard() && SetClipboardData(13, block) == block && CloseClipboard() && OpenClipboard(nullptr)
        && static_cast<u8 *>(GlobalLock(GetClipboardData(1)))[0] == 0xe9 && EmptyClipboard() && !GetClipboardData(1) && CloseClipboard());
}

static void pump()
{
    Message m;
    while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
}
static void mouse()
{
    const ClassA kind = {0, procedure, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "Letters"};
    RegisterClassA(&kind);
    HANDLE window = CreateWindowExA(0, "Letters", "Letters", 0x90000000u, 0, 0, 320, 200, nullptr, nullptr, kind.module, nullptr);
    HANDLE child = CreateWindowExA(0, "Letters", "", 0x50000000u, 100, 50, 80, 60, window, nullptr, kind.module, nullptr);
    pump(), UpdateWindow(window), UpdateWindow(child);
    Rect part = {10, 20, 30, 40}, got = {};
    const bool none = !GetUpdateRect(window, &got, 0) && !got.right;
    InvalidateRect(window, &part, 0);
    say("the part to be painted", none && GetUpdateRect(window, &got, 0) && got.left == 10 && got.bottom == 40);
    SetCursorPos(120, 60);
    pump();
    Track track = {sizeof track, 2, child, 0};
    say("the mouse is over a window", TrackMouseEvent(&track));
    SetCursorPos(125, 65);
    pump();
    Track asked = {sizeof asked, 0x40000000u};
    say("and still is", !left && TrackMouseEvent(&asked) && asked.window == child && asked.flags == 2);
    SetCursorPos(5, 5);
    pump();
    say("it leaves, once", left == 1);
    SetCursorPos(6, 6);
    TrackMouseEvent(&track);
    pump();
    say("it was not there", left == 2);
    track = {sizeof track, 1, window, 30};
    TrackMouseEvent(&track);
    for (int i = 0; i < 40 && !hovered; ++i) Sleep(5), pump();
    say("it rests", hovered == 1);
    track.size = 1;
    say("a wrong size", !TrackMouseEvent(&track) && GetLastError() == 87);
}
static void missing(HANDLE dc)
{
    say("no pixel format for nothing", !ChoosePixelFormat(dc, nullptr) && GetLastError());
    HANDLE set = SetupDiGetClassDevsA(nullptr, nullptr, nullptr, 0);
    say("no list of devices", set != (HANDLE)~0ull && !SetupDiEnumDeviceInfo(set, 0, nullptr) && GetLastError() == 259 && SetupDiDestroyDeviceInfoList(set));
    wchar_t word[2] = {};
    Proxies own = {1, word, word, word};
    ProxyInfo usual = {3, word, word};
    say("no proxy is set", WinHttpGetIEProxyConfigForCurrentUser(&own) && !own.search && !own.script && !own.proxy && !own.bypass &&
        WinHttpGetDefaultProxyConfiguration(&usual) && usual.access == 1 && !usual.proxy && !usual.bypass);
    say("and none is found", !WinHttpGetIEProxyConfigForCurrentUser(nullptr) && GetLastError() == 87 && !WinHttpGetProxyForUrl(nullptr, word, nullptr, &usual) && GetLastError() == 12180);
    Midi midi = {};
    wchar_t text[64] = {};
    say("an instrument's name", midiOutGetDevCapsW(0, &midi, sizeof midi) == 0 && midi.name[0] && midiInGetNumDevs() == 0);
    say("an error of sound in words", waveOutGetErrorTextW(8, text, 64) == 0 && same(text, L"This function is not supported.") && waveOutGetErrorTextW(5000, text, 64) != 0);
    u8 keys[256] = {};
    wchar_t letter[4] = {};
    const bool small = ToUnicode('A', 0x1e, keys, letter, 4, 0) == 1 && letter[0] == 'a';
    keys[0x10] = 0x80;
    say("a key as a letter", small && ToUnicode('A', 0x1e, keys, letter, 4, 0) == 1 && letter[0] == 'A' && ToUnicode(0x70, 0x3b, keys, letter, 4, 0) == 0);
}

template <class F> static F *named(const char *library, const char *name) { return (F *)GetProcAddress(LoadLibraryA(library), name); }

// Calls that programs look up by their names, as SDL2 and MinGW's libraries do.
struct Medium { u32 kind; void *what, *owner; };
struct Counted { const void *const *table; int left; };
static u32 let_go(Counted *self) { return (u32)--self->left; }
struct Adapter { Adapter *next; u32 combo; char name[260], text[132]; u32 length; u8 hardware[8]; u32 index, kind, dhcp; void *current; struct { void *next; char address[16], mask[16]; } own; char rest[704 - 480]; };
static_assert(sizeof(Medium) == 24 && sizeof(Adapter) == 704);
static int each_device(const void *id, const wchar_t *name, const wchar_t *module, int *seen)
{
    if (!*seen ? !id && same(name, L"Primary Sound Driver") && !module[0] : id && name[0] && module[0]) ++*seen;
    return 1;
}
static void by_name()
{
    int seen = 0;
    auto list = named<int(int (*)(const void *, const wchar_t *, const wchar_t *, int *), int *)>("dsound.dll", "DirectSoundEnumerateW");
    say("the sound devices", list && list(each_device, &seen) == 0 && seen == 2 && list(nullptr, nullptr) == (int)0x80070057);
    auto screen = named<HANDLE(const wchar_t *, const wchar_t *, const wchar_t *, const void *)>("gdi32.dll", "CreateDCW");
    HANDLE dc = screen(L"DISPLAY", nullptr, nullptr, nullptr);
    say("the screen by its name", dc && DeleteDC(dc) && !screen(L"WINSPOOL", L"a printer", nullptr, nullptr));

    auto adapters = named<u32(Adapter *, u32 *)>("iphlpapi.dll", "GetAdaptersInfo");
    static Adapter all[32];
    u32 size = 0;
    const u32 asked = adapters(nullptr, &size);
    bool right = asked == 232 || (asked == 111 && size && size % sizeof(Adapter) == 0); // ERROR_NO_DATA, ERROR_BUFFER_OVERFLOW
    if (asked == 111 && size <= sizeof all) {
        right &= adapters(all, &size) == 0;
        for (const Adapter *a = all; a; a = a->next) right &= a->name[0] && a->own.address[0] >= '0' && a->own.address[0] <= '9';
    }
    say("the network's connections", right);

    auto make = named<int(u64, const wchar_t *, u32, wchar_t *, u32, u32, void *, u64 *, u32 *)>("advapi32.dll", "RegCreateKeyExW");
    auto set = named<int(u64, const wchar_t *, u32, u32, const void *, u32)>("advapi32.dll", "RegSetValueExW");
    auto text_of = named<int(u64, const wchar_t *, wchar_t *, u32, u32 *, u32, const wchar_t *)>("advapi32.dll", "RegLoadMUIStringW");
    u64 key = 0;
    make(0xffffffff80000001ull, L"Software\\Kit64Letters", 0, nullptr, 0, 0xf003f, nullptr, &key, nullptr);
    set(key, L"plain", 0, 1, L"words", 12), set(key, L"far", 0, 1, L"@tzres.dll,-112", 32);
    wchar_t text[16] = {};
    u32 needed = 0;
    say("a text of the registry", text_of(key, L"plain", text, sizeof text, &needed, 0, nullptr) == 0 && same(text, L"words") && needed == 12
        && text_of(key, L"plain", text, 4, &needed, 0, nullptr) == 234 && text_of(key, L"far", text, sizeof text, nullptr, 0, nullptr) == 2);

    const void *const table[] = {nullptr, nullptr, (const void *)let_go};
    Counted stream = {table, 1}, owner = {table, 1};
    Medium medium = {4, &stream, &owner}; // TYMED_ISTREAM
    named<void(Medium *)>("ole32.dll", "ReleaseStgMedium")(&medium);
    say("what was given to be kept is let go", stream.left == 0 && owner.left == 0 && !medium.kind);
    say("no socket for another process", named<int(u64, u32, void *)>("ws2_32.dll", "WSADuplicateSocketW")(1, 1, text) == -1);
}

extern "C" void start()
{
    HANDLE dc = CreateCompatibleDC(nullptr), font = CreateFontA(-32, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "Arial"), before = SelectObject(dc, font);
    glyphs(dc);
    lines(dc);
    SelectObject(dc, before);
    picture(GetDC(nullptr));
    missing(dc);
    by_name();
    palette();
    clipboard();
    DeleteObject(font), DeleteDC(dc);
    mouse();
    ExitProcess(failures);
}
