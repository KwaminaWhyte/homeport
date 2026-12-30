// Text of a language other than Western Europe's, drawn and measured with its 8-bit letters. Converted once for each of three code
// pages, as pages.cpp. It leaves a picture beside itself, page_text.bmp, to be looked at. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short wide;
typedef unsigned char byte;
typedef unsigned short u16;
struct Size { int width, height; };
struct Rect { int left, top, right, bottom; };
struct Font { int height, width, escapement, orientation, weight; byte italic, underline, strike, set, out, clip, quality, pitch; char face[32]; };
struct Metrics { int height, ascent, descent, internal, external, average, widest, weight, overhang, across, down; byte first, last, fallback, space, italic, underlined, struck, pitch, set, rest[3]; };
struct Header { u32 size; int width, height; u16 planes, bits; u32 packed, bytes; int across, down; u32 used, needed; };
struct Matrix { u32 xx, xy, yx, yy; };
struct Glyph { u32 width, height; int left, top; short across, down; };
API HANDLE __stdcall CreateCompatibleDC(HANDLE);
API HANDLE __stdcall CreateDIBSection(HANDLE, const Header *, u32, void **, HANDLE, u32);
API HANDLE __stdcall SelectObject(HANDLE, HANDLE);
API int __stdcall DeleteObject(HANDLE);
API HANDLE __stdcall CreateFontIndirectA(const Font *);
API int __stdcall TextOutA(HANDLE, int, int, const char *, int);
API int __stdcall ExtTextOutA(HANDLE, int, int, u32, const Rect *, const char *, u32, const int *);
API int __stdcall DrawTextA(HANDLE, const char *, int, Rect *, u32);
API int __stdcall GetTextExtentPoint32A(HANDLE, const char *, int, Size *);
API int __stdcall GetTextExtentExPointA(HANDLE, const char *, int, int, int *, int *, Size *);
API int __stdcall GetTextMetricsA(HANDLE, Metrics *);
API int __stdcall PatBlt(HANDLE, int, int, int, int, u32);
API u32 __stdcall GetGlyphOutlineA(HANDLE, u32, u32, Glyph *, u32, void *, const Matrix *);
API u32 __stdcall GetGlyphOutlineW(HANDLE, u32, u32, Glyph *, u32, void *, const Matrix *);
API int __stdcall EnumFontFamiliesExA(HANDLE, const Font *, int(__stdcall *)(const Font *, const Metrics *, u32, u32), u32, u32);
API u32 __stdcall GetACP();
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);

struct Page {
    u32 number;
    byte set;
    const char *face;        // its fixed font, by the name that a program of that language uses
    const char *others[3];
    const char *letter; wide code; const char *second;
    const char *line;
    bool two;                // letters of two bytes
};
static const Page pages[] = {
    {932, 128, "\x82\x6c\x82\x72 \x83\x53\x83\x56\x83\x62\x83\x4e", {"MS Mincho", "MS PGothic", "Arial"}, "\x82\xe4", 0x3086, "\x83\x5c",
     "\x82\xa2\x82\xeb\x82\xcd\x8a\xbf\x8e\x9a\xb1\xb2\xb3 \x89\x69\x89\x93 ABCxyz 0123", true},
    {1251, 204, "Courier New", {"Arial", "Tahoma", "System"}, "\xde", 0x42e, "\xc6", "\xd1\xfa\xe5\xf8\xfc \xe5\xf9\xb8 \xe1\xf3\xeb\xee\xea ABCxyz 0123", false},
    {936, 134, "\xcb\xce\xcc\xe5", {"SimHei", "MS Shell Dlg", "Arial"}, "\xd2\xbb", 0x4e00, "\xd6\xd0",
     "\xce\xd2\xc3\xc7\xb5\xc4\xd3\xce\xcf\xb7 \xd3\xc0\xd4\xb6 ABCxyz 0123", true},
};
enum { WIDTH = 400, HEIGHT = 330, WHITENESS = 0xff0062, WORDBREAK = 0x10, CALCRECT = 0x400 };

static u32 *dots;
static HANDLE dc;

static int size_of(const char *text)
{
    int n = 0;
    for (const volatile char *p = text; *p; ++p) ++n;
    return n;
}
static HANDLE font_of(const char *face, int height, byte set, int weight = 400, byte quality = 0)
{
    static Font font;
    font.height = height, font.weight = weight, font.set = set, font.quality = quality;
    volatile char *to = font.face;
    for (const volatile char *p = face; *p;) *to++ = *p++;
    *to = 0;
    return CreateFontIndirectA(&font);
}
static int width_of(const char *text)
{
    Size size = {};
    GetTextExtentPoint32A(dc, text, size_of(text), &size);
    return size.width;
}
// What a letter looks like, as one number; 0 for nothing at all.
static u32 look(const char *letter)
{
    PatBlt(dc, 0, 0, WIDTH, HEIGHT, WHITENESS);
    TextOutA(dc, 4, 4, letter, size_of(letter));
    u32 sum = 0;
    for (u32 i = 0; i < WIDTH * 40; ++i) if ((dots[i] & 0xff) < 0xc0) sum = sum * 31 + i;
    return sum;
}

static const char *wanted;
static bool listed;
static int __stdcall each(const Font *font, const Metrics *, u32, u32 set)
{
    const volatile char *a = font->face, *b = wanted;
    while (*a && *a == *b) ++a, ++b;
    if (*a == *b && font->set == set) listed = true;
    return 1;
}

static void picture(const Page &page)
{
    PatBlt(dc, 0, 0, WIDTH, HEIGHT, WHITENESS);
    int y = 2;
    const char *faces[5] = {page.face, page.others[0], page.others[1], page.others[2], page.face};
    for (const char *&face : faces) {
        const byte quality = &face == faces + 4 ? 3 : 0; // the last without smooth edges
        const int sizes[3] = {12, 16, 26};
        for (int height : sizes) {
            HANDLE font = font_of(face, height, page.set, 400, quality), before = SelectObject(dc, font);
            TextOutA(dc, 4, y, page.line, size_of(page.line));
            DeleteObject(SelectObject(dc, before));
            y += height + 3;
        }
    }
    static const struct { u16 type; u16 size[2], rest[2], start[2]; } head = {0x4d42, {(u16)(WIDTH * HEIGHT * 4 + 54), (WIDTH * HEIGHT * 4 + 54) >> 16}, {}, {54, 0}};
    static const Header header = {40, WIDTH, -HEIGHT, 1, 32};
    HANDLE file = CreateFileA("page_text.bmp", 0x40000000, 0, nullptr, 2, 0, nullptr);
    u32 done;
    WriteFile(file, &head, 14, &done, nullptr), WriteFile(file, &header, 40, &done, nullptr), WriteFile(file, dots, WIDTH * HEIGHT * 4, &done, nullptr);
    CloseHandle(file);
}

static void test(const Page &page)
{
    HANDLE font = font_of(page.face, 16, page.set), before = SelectObject(dc, font);
    Metrics metrics = {};
    GetTextMetricsA(dc, &metrics);
    say("the font's character set", metrics.set == page.set);
    const int half = width_of("i"), full = width_of(page.letter);
    say("all narrow letters are equally wide", half && half == width_of("W") && half == metrics.average);
    say("a letter of two bytes is twice as wide", full == (page.two ? 2 : 1) * half);
    say("a line is the sum of its letters", width_of(page.line) == size_of(page.line) * half);
    const u32 first = look(page.letter), second = look(page.second);
    say("two letters, two pictures", first && second && first != second);

    static const Matrix plain = {0x10000, 0, 0, 0x10000};
    static byte narrow[4096], other[4096];
    Glyph a = {}, b = {};
    const u32 letter = page.two ? (byte)page.letter[0] << 8 | (byte)page.letter[1] : (byte)page.letter[0];
    const u32 size = GetGlyphOutlineA(dc, letter, 5, &a, sizeof narrow, narrow, &plain), same_size = GetGlyphOutlineW(dc, page.code, 5, &b, sizeof other, other, &plain);
    bool same = size && size == same_size && size != 0xffffffff, dark = false;
    for (u32 i = 0; same && i < size; ++i) same = narrow[i] == other[i], dark |= narrow[i] != 0;
    say("a single glyph by its bytes and by its number", same && dark && a.across == full && b.across == full);

    int ends[8] = {}, fit = 0;
    Size all;
    char text[8] = {page.letter[0], page.letter[1], 'x', 0};
    const int bytes = size_of(page.letter);
    if (!page.two) text[1] = 'x', text[2] = 0;
    GetTextExtentExPointA(dc, text, bytes + 1, full + 1, &fit, ends, &all);
    say("how many bytes fit", fit == bytes && ends[0] == full && ends[bytes - 1] == full && all.width == full + half);
    const int apart[3] = {20, page.two ? 10 : 0, 0};
    PatBlt(dc, 0, 0, WIDTH, HEIGHT, WHITENESS);
    ExtTextOutA(dc, 0, 0, 0, nullptr, text, bytes + 1, apart);
    int left = WIDTH, step = page.two ? 30 : 20;
    for (int y = 0; y < 20; ++y) for (int x = 18; x < WIDTH; ++x) if ((dots[y * WIDTH + x] & 0xff) < 0x80 && x < left) left = x;
    say("distances given by the program", left >= step && left < step + half);

    if (page.two) {
        char row[16];
        for (int i = 0; i < 12; i += 2) row[i] = page.letter[0], row[i + 1] = page.letter[1];
        row[12] = 0;
        Rect rect = {0, 0, full * 2 + 4, 0};
        DrawTextA(dc, row, -1, &rect, WORDBREAK | CALCRECT);
        say("a line ends between two letters", rect.bottom == 3 * metrics.height && rect.right == full * 2);
    }
    DeleteObject(SelectObject(dc, before));
    font = font_of(page.face, 16, page.set, 700), before = SelectObject(dc, font);
    say("bold is as wide", width_of(page.second) == full && look(page.second) != second);
    DeleteObject(SelectObject(dc, before));

    Font any = {};
    any.set = page.set, wanted = page.face;
    EnumFontFamiliesExA(dc, &any, each, page.set, 0);
    say("the font is in the list", listed);
    picture(page);
}

extern "C" void start()
{
    static const Header header = {40, WIDTH, -HEIGHT, 1, 32};
    dc = CreateCompatibleDC(nullptr);
    SelectObject(dc, CreateDIBSection(dc, &header, 0, (void **)&dots, nullptr, 0));
    bool known = false;
    for (const Page &page : pages) if (page.number == GetACP()) known = true, test(page);
    say("a page that this knows", known);
    ExitProcess(failures);
}
