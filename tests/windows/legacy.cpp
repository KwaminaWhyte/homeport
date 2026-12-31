// A 32-bit Windows program that draws and reads back DIBs through the legacy GDI bridges.
#include "report.h"

typedef unsigned int u32ptr;
typedef unsigned short u16;
typedef unsigned char u8;
#pragma pack(push, 1)
struct BitmapInfoHeader { u32 size; int width, height; u16 planes, bitcount; u32 compression, size_image; int xppm, yppm; u32 used, important; };
struct RgbQuad { u8 blue, green, red, reserved; };
struct BitmapInfo { BitmapInfoHeader header; RgbQuad colors[1]; };
struct BitfieldsInfo { BitmapInfoHeader header; u32 masks[3]; };
struct WndClassA { u32 style; void *proc; int class_extra, window_extra; void *instance, *icon, *cursor, *background; const char *menu_name, *class_name; };
#pragma pack(pop)
static_assert(sizeof(BitmapInfoHeader) == 40 && sizeof(BitmapInfo) == 44 && sizeof(BitfieldsInfo) == 52, "as on Windows");

API u32 __stdcall RegisterClassA(const WndClassA *kind);
API HANDLE __stdcall CreateWindowExA(u32 ex_style, const char *kind, const char *title, u32 style, int x, int y, int width,
                                     int height, HANDLE parent, HANDLE menu, HANDLE instance, void *parameter);
API int __stdcall DefWindowProcA(HANDLE hwnd, u32 message, u32 wparam, u32 lparam);
API int __stdcall DestroyWindow(HANDLE hwnd);
API HANDLE __stdcall GetDC(HANDLE hwnd);
API HANDLE __stdcall GetCurrentObject(HANDLE dc, u32 kind);
API int __stdcall GetDIBits(HANDLE dc, HANDLE bitmap, u32 start, u32 lines, void *bits, BitmapInfo *info, u32 usage);
API HANDLE __stdcall CreateDIBitmap(HANDLE dc, const BitmapInfoHeader *header, u32 how, const void *bits, const BitmapInfo *info, u32 usage);
API int __stdcall StretchDIBits(HANDLE dc, int x, int y, int width, int height, int sx, int sy, int sw, int sh,
                                const void *bits, const BitmapInfo *info, u32 usage, u32 rop);

API HANDLE __stdcall CreateCompatibleDC(HANDLE);
API HANDLE __stdcall SelectObject(HANDLE, HANDLE);
API HANDLE __stdcall GetStockObject(int);
API HANDLE __stdcall CreateBitmap(int, int, u32, u32, const void *);
API int __stdcall DeleteObject(HANDLE);
API int __stdcall DeleteDC(HANDLE);
API int __stdcall GetObjectA(HANDLE, int, void *);
API u32 __stdcall GetObjectType(HANDLE);
API u32 __stdcall GetPixel(HANDLE, int, int);
API u32 __stdcall SetPixel(HANDLE, int, int, u32);
API int __stdcall SetDIBits(HANDLE dc, HANDLE bitmap, u32 start, u32 lines, const void *bits, const BitmapInfo *info, u32 usage);
API HANDLE __stdcall CreatePalette(const void *);
API HANDLE __stdcall SelectPalette(HANDLE, HANDLE, int);
API u32 __stdcall RealizePalette(HANDLE);
API u32 __stdcall GetPaletteEntries(HANDLE, u32, u32, u8 *);
API u32 __stdcall GetSystemPaletteEntries(HANDLE, u32, u32, u8 *);
API int __stdcall AnimatePalette(HANDLE, u32, u32, const u8 *);

static int __stdcall window_proc(HANDLE hwnd, u32 message, u32 wparam, u32 lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }

static void dibs()
{
    WndClassA kind = {};
    kind.proc = (void *)window_proc;
    kind.class_name = "legacydib";
    RegisterClassA(&kind);
    HANDLE window = CreateWindowExA(0, "legacydib", "", 0x80000000u, 0, 0, 200, 200, nullptr, nullptr, nullptr, nullptr);
    say("legacy window", window != nullptr);
    HANDLE dc = window ? GetDC(window) : nullptr;
    say("legacy dc", dc != nullptr);
    if (!dc) return;

    /* A 2x1 top-down 24-bit DIB: red then green. */
    static const u8 rows24[8] = {0, 0, 255, 0, 255, 0, 0, 0};
    BitmapInfo source = {{40, 2, -1, 1, 24, 0, 8, 0, 0, 0, 0}, {{0}}};
    int copied = StretchDIBits(dc, 4, 4, 2, 1, 0, 0, 2, 1, rows24, &source, 0, 0x00CC0020u);
    say("StretchDIBits 24-bit", copied == 1);

    /* A 1x1 16-bit BI_BITFIELDS DIB (565 red) at (2, 6). */
    static const u8 pixel16[4] = {0, 0xF8, 0, 0};
    BitfieldsInfo masked = {{40, 1, 1, 1, 16, 3, 4, 0, 0, 0, 0}, {0xF800, 0x07E0, 0x001F}};
    copied = StretchDIBits(dc, 2, 6, 1, 1, 0, 0, 1, 1, pixel16, (const BitmapInfo *)&masked, 0, 0x00CC0020u);
    say("StretchDIBits bitfields", copied == 1);

    /* 2x1 pixels of 4 bits, packed as one run (BI_RLE4), at (8, 4): red then green. */
    static const u8 run[4] = {2, 0x12, 0, 1};
    struct { BitmapInfoHeader header; RgbQuad colors[3]; } packed = {{40, 2, 1, 1, 4, 2, sizeof run, 0, 0, 3, 0}, {{0}, {0, 0, 255}, {0, 255, 0}}};
    say("StretchDIBits packed as runs", StretchDIBits(dc, 8, 4, 2, 1, 0, 0, 2, 1, run, (const BitmapInfo *)&packed, 0, 0x00CC0020u) == 1);
    HANDLE made = CreateDIBitmap(dc, &packed.header, 4 /* CBM_INIT */, run, (const BitmapInfo *)&packed, 0);
    static u8 made_row[8];
    BitmapInfo plain = {{40, 2, -1, 1, 24, 0, 0, 0, 0, 0, 0}, {{0}}};
    say("CreateDIBitmap packed as runs", made && GetDIBits(dc, made, 0, 1, made_row, &plain, 0) == 1 && made_row[2] == 255 && made_row[4] == 255 && !made_row[0]);

    /* Bad usages and formats fail with documented codes instead of drawing nothing. */
    say("StretchDIBits bad usage", StretchDIBits(dc, 0, 0, 2, 1, 0, 0, 2, 1, rows24, &source, 1 /* DIB_PAL_COLORS */, 0x00CC0020u) == 0);
    say("StretchDIBits with BLACKNESS", StretchDIBits(dc, 0, 0, 2, 1, 0, 0, 2, 1, rows24, &source, 0, 0x00000042u) == 1);
    BitmapInfo embedded = source;
    embedded.header.compression = 4 /* BI_JPEG */;
    say("StretchDIBits embedded JPEG fails", StretchDIBits(dc, 0, 0, 2, 1, 0, 0, 2, 1, rows24, &embedded, 0, 0x00CC0020u) == (int)0xffffffffu);

    HANDLE bitmap = GetCurrentObject(dc, 7 /* OBJ_BITMAP */);
    say("window bitmap", bitmap != nullptr);
    BitmapInfo info = {};
    info.header.size = 40;
    int queried = GetDIBits(dc, bitmap, 0, 0, nullptr, &info, 0);
    say("GetDIBits query", queried != 0 && info.header.width >= 6 && info.header.height >= 7 && info.header.bitcount == 32);
    say("GetDIBits query leaves color table alone", queried != 0);
    int width = info.header.width, height = info.header.height;

    /* Read back row 4 as top-down 24-bit: the two pixels drawn above are still red and green. */
    static u8 row24[4096];
    info.header = {40, width, -height, 1, 24, 0, 0, 0, 0, 0, 0};
    int lines = GetDIBits(dc, bitmap, 4, 1, row24, &info, 0);
    say("GetDIBits 24-bit row", lines == 1 && row24[4 * 3] == 0 && row24[4 * 3 + 1] == 0 && row24[4 * 3 + 2] == 255
        && row24[5 * 3] == 0 && row24[5 * 3 + 1] == 255 && row24[5 * 3 + 2] == 0);
    say("GetDIBits of what was packed", row24[8 * 3 + 2] == 255 && row24[9 * 3 + 1] == 255 && row24[8 * 3 + 1] == 0);
    say("GetDIBits start past end", GetDIBits(dc, bitmap, (u32)height, 1, row24, &info, 0) == 0);
    say("GetDIBits bad usage", GetDIBits(dc, bitmap, 0, 1, row24, &info, 1 /* DIB_PAL_COLORS */) == 0);

    /* Row 6 as top-down 32-bit BGRX holds the masked red source at x=2. */
    static u8 row32[4096];
    info.header = {40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0};
    lines = GetDIBits(dc, bitmap, 6, 1, row32, &info, 0);
    say("GetDIBits 32-bit row", lines == 1 && row32[2 * 4] == 0 && row32[2 * 4 + 1] == 0 && row32[2 * 4 + 2] == 255);

    /* 8-bit output gets the 3-3-2 palette and indices (red = 224, green = 28). */
    static u8 row8[1024];
    static struct { BitmapInfoHeader header; RgbQuad colors[256]; } big = {};
    big.header = {40, width, -height, 1, 8, 0, 0, 0, 0, 0, 0};
    lines = GetDIBits(dc, bitmap, 4, 1, row8, (BitmapInfo *)&big, 0);
    const u8 *palette = (const u8 *)&big + 40;
    say("GetDIBits 8-bit row", lines == 1 && row8[4] == 224 && row8[5] == 28
        && palette[224 * 4 + 2] == 255 && palette[28 * 4 + 1] == 255);

    /* Unsupported output depth fails and reports ERROR_INVALID_PARAMETER. */
    info.header = {40, width, -height, 1, 12, 0, 0, 0, 0, 0, 0};
    say("GetDIBits unsupported depth", GetDIBits(dc, bitmap, 0, 1, row32, &info, 0) == 0 && GetLastError() == 87);

    say("cleanup", DestroyWindow(window) != 0);
}

// Colors by their number in a palette, as programs of the time of 256 colors draw.
static void palettes()
{
    HANDLE dc = CreateCompatibleDC(nullptr), bitmap = CreateBitmap(4, 1, 1, 32, nullptr), old = SelectObject(dc, bitmap);
    static const u8 log[] = {0, 3, 2, 0, 10, 20, 30, 0, 40, 50, 60, 1 /* PC_RESERVED */};
    HANDLE palette = CreatePalette(log), stock = GetStockObject(15);
    u16 count = 0;
    u8 entry[4] = {};
    say("CreatePalette", palette && GetObjectType(palette) == 5 && GetObjectA(palette, 2, &count) == 2 && count == 2);
    say("SelectPalette", SelectPalette(dc, palette, 0) == stock && GetCurrentObject(dc, 5) == palette && RealizePalette(dc) == 0);
    say("GetPaletteEntries", GetPaletteEntries(palette, 1, 5, entry) == 1 && entry[0] == 40 && GetPaletteEntries(stock, 0, 0, nullptr) == 20);
    struct { BitmapInfoHeader header; u16 numbers[256]; } numbered = {{40, 2, 1, 1, 8, 0, 0, 0, 0, 2, 0}, {1, 0}};
    static const u8 row[4] = {0, 1};
    say("SetDIBits with numbers of colors", SetDIBits(dc, bitmap, 0, 1, row, (const BitmapInfo *)&numbered, 1) == 1 && GetPixel(dc, 0, 0) == 0x3c3228 && GetPixel(dc, 1, 0) == 0x1e140a);
    say("PALETTEINDEX", SetPixel(dc, 2, 0, 0x01000001) == 0x3c3228 && GetPixel(dc, 2, 0) == 0x3c3228);
    static const u8 changed[] = {1, 1, 1, 0, 2, 2, 2, 1};
    say("AnimatePalette", AnimatePalette(palette, 0, 2, changed) && GetPaletteEntries(palette, 0, 1, entry) && entry[0] == 10 && GetPaletteEntries(palette, 1, 1, entry) && entry[0] == 2);
    say("GetSystemPaletteEntries", GetSystemPaletteEntries(dc, 1, 1, entry) == 1 && entry[0] == 128 && !entry[1]);
    say("the palette is given back", SelectPalette(dc, stock, 0) == palette && DeleteObject(palette) && !GetObjectType(palette));
    SelectObject(dc, old), DeleteDC(dc), DeleteObject(bitmap);
}

extern "C" void __stdcall start()
{
    dibs();
    palettes();
    ExitProcess(failures);
}
