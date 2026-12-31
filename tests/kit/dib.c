#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static uint32_t *pixels;
static uint32_t at(int x, int y) { return pixels[y * 4 + x] & 0xffffff; }
static void clear(void) { for (int i = 0; i < 16; ++i) pixels[i] = 0x555555; }

/* A picture of OS/2's form, colors by their number in a palette, and the way back into memory. */
static void other_forms(HDC dc)
{
    struct { BITMAPCOREHEADER header; RGBTRIPLE colors[2]; } core = {{sizeof(BITMAPCOREHEADER), 2, 1, 1, 1}, {{1, 2, 3}, {4, 5, 6}}};
    const BYTE bits[4] = {0x40}, four_bits[4] = {0x12};
    clear();
    CHECK(SetDIBitsToDevice(dc, 0, 0, 2, 1, 0, 0, 0, 1, bits, (BITMAPINFO *)&core, DIB_RGB_COLORS) == 1 && at(0, 0) == 0x030201 && at(1, 0) == 0x060504);

    struct { WORD version, count; PALETTEENTRY entries[3]; } log = {0x300, 3, {{10, 20, 30, 0}, {40, 50, 60, 0}, {70, 80, 90, PC_RESERVED}}};
    HPALETTE palette = CreatePalette((const LOGPALETTE *)&log), stock = GetStockObject(DEFAULT_PALETTE);
    PALETTEENTRY entry = {1, 1, 1, 1};
    WORD count = 0;
    CHECK(palette && GetObjectType(palette) == OBJ_PAL && GetObjectA(palette, sizeof count, &count) == 2 && count == 3);
    CHECK(GetPaletteEntries(stock, 0, 0, NULL) == 20 && GetPaletteEntries(palette, 2, 9, &entry) == 1 && entry.peRed == 70 && !GetPaletteEntries(palette, 3, 1, &entry));
    CHECK(SelectPalette(dc, palette, FALSE) == stock && GetCurrentObject(dc, OBJ_PAL) == palette && RealizePalette(dc) != GDI_ERROR);
    struct { BITMAPINFOHEADER header; WORD numbers[16]; } numbered = {{sizeof(BITMAPINFOHEADER), 2, 1, 1, 4, BI_RGB, 0, 0, 0, 0, 0}, {0, 2, 1}};
    clear();
    CHECK(StretchDIBits(dc, 0, 0, 2, 1, 0, 0, 2, 1, four_bits, (BITMAPINFO *)&numbered, DIB_PAL_COLORS, SRCCOPY) == 1 && at(0, 0) == 0x46505a && at(1, 0) == 0x28323c);
    HBRUSH brush = CreateSolidBrush(PALETTEINDEX(1));
    RECT all = {0, 0, 4, 4};
    FillRect(dc, &all, brush);
    CHECK(at(2, 2) == 0x28323c);
    CHECK(SetPixel(dc, 0, 0, PALETTEINDEX(2)) == RGB(70, 80, 90) && at(0, 0) == 0x46505a && SetPixel(dc, 0, 0, PALETTERGB(1, 2, 3)) == RGB(1, 2, 3) && at(0, 0) == 0x010203);
    CHECK(GetNearestPaletteIndex(palette, RGB(41, 50, 60)) == 1 && GetNearestColor(dc, PALETTEINDEX(0)) == RGB(10, 20, 30));
    const PALETTEENTRY new_colors[3] = {{1, 1, 1, 0}, {2, 2, 2, 0}, {3, 3, 3, PC_RESERVED}};
    CHECK(AnimatePalette(palette, 0, 3, new_colors) && GetPaletteEntries(palette, 0, 1, &entry) && entry.peRed == 10 && GetPaletteEntries(palette, 2, 1, &entry) && entry.peRed == 3);
    CHECK(SetPaletteEntries(palette, 1, 1, new_colors) == 1 && GetNearestColor(dc, PALETTEINDEX(1)) == RGB(1, 1, 1) && !SetPaletteEntries(stock, 0, 1, new_colors));
    CHECK(ResizePalette(palette, 5) && GetPaletteEntries(palette, 4, 1, &entry) == 1 && entry.peRed == 0);
    CHECK(SelectPalette(dc, stock, FALSE) == palette && DeleteObject(palette) && DeleteObject(brush));
    HPALETTE halftone = CreateHalftonePalette(dc);
    CHECK(GetPaletteEntries(halftone, 0, 0, NULL) == 256 && GetPaletteEntries(halftone, 255, 1, &entry) && entry.peRed == 255 && entry.peBlue == 255);
    DeleteObject(halftone);
}

/* A row of a bottom-up picture into a bitmap, and out of it with 1, 4 and 8 bits. */
static void there_and_back(HDC dc)
{
    struct { BITMAPINFOHEADER header; RGBQUAD colors[256]; } info = {{sizeof(BITMAPINFOHEADER), 2, 2, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    const uint32_t deep[4] = {0x80ff0000, 0x00ffffff, 0x01000000, 0x020000ff}; /* below: red, white; above: black, blue */
    uint32_t back[4] = {0};
    BYTE rows[8];
    HBITMAP bitmap = CreateDIBitmap(dc, &info.header, 4 /* CBM_INIT */, deep, (BITMAPINFO *)&info, DIB_RGB_COLORS);
    HDC other = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(other, bitmap);
    CHECK(bitmap && GetPixel(other, 0, 1) == RGB(255, 0, 0) && GetPixel(other, 1, 0) == RGB(0, 0, 255));
    CHECK(GetDIBits(other, bitmap, 0, 2, back, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 2 && !memcmp(back, deep, sizeof deep)); /* the fourth byte too */
    info.header.biBitCount = 1;
    CHECK(GetDIBits(other, bitmap, 0, 2, rows, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 2 && info.colors[0].rgbRed == 0 && info.colors[1].rgbRed == 255 && (rows[0] & 0x40) && !(rows[4] & 0x80));
    info.header.biBitCount = 4;
    CHECK(GetDIBits(other, bitmap, 0, 2, rows, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 2 && rows[0] == 0x9f && rows[4] == 0x0c && info.colors[9].rgbRed == 255 && !info.colors[9].rgbBlue);
    info.header.biBitCount = 8;
    CHECK(GetDIBits(other, bitmap, 1, 1, rows, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 1 && info.colors[rows[0]].rgbRed == 0 && info.colors[rows[1]].rgbBlue == 255 && !info.colors[rows[1]].rgbRed);

    /* Its own numbers and colors, when the bitmap has 8 bits itself. */
    struct { BITMAPINFOHEADER header; RGBQUAD colors[4]; } small = {{sizeof(BITMAPINFOHEADER), 4, 1, 1, 8, BI_RGB, 0, 0, 0, 4, 0}, {{1, 0, 0, 0}, {2, 0, 0, 0}, {2, 0, 0, 0}, {4, 0, 0, 0}}};
    BYTE *own;
    HBITMAP eight = CreateDIBSection(dc, (BITMAPINFO *)&small, DIB_RGB_COLORS, (void **)&own, NULL, 0);
    const BYTE numbers[4] = {3, 2, 1, 0};
    memcpy(own, numbers, 4), memset(rows, 0, sizeof rows);
    CHECK(GetDIBits(other, eight, 0, 1, rows, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 1 && rows[0] == 3 && rows[1] == 2 && info.colors[3].rgbBlue == 4);
    memset(own, 0, 4);
    CHECK(SetDIBits(dc, eight, 0, 1, numbers, (BITMAPINFO *)&small, DIB_RGB_COLORS) == 1 && !memcmp(own, numbers, 4));

    /* Two colors stay two. */
    HBITMAP mono = CreateBitmap(2, 2, 1, 1, NULL);
    info.header.biBitCount = 32;
    CHECK(SetDIBits(dc, mono, 0, 2, deep, (BITMAPINFO *)&info, DIB_RGB_COLORS) == 2);
    SelectObject(other, mono);
    CHECK(GetPixel(other, 1, 1) == RGB(255, 255, 255) && GetPixel(other, 1, 0) == 0);
    SelectObject(other, old);
    DeleteDC(other), DeleteObject(bitmap), DeleteObject(eight), DeleteObject(mono);
}

int main(void)
{
    BITMAPINFO target = {{sizeof(BITMAPINFOHEADER), 4, -4, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bitmap = CreateDIBSection(dc, &target, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    SelectObject(dc, bitmap);

    /* Three pixels of 24 bits fill 9 bytes, and each row takes 12. The first row in memory is the bottom one. */
    BYTE rows[2][12] = {{0xff, 0, 0, 0, 0xff, 0, 0, 0, 0xff}, {1, 2, 3, 4, 5, 6, 7, 8, 9}};
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), 3, 2, 1, 24, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    clear();
    CHECK(SetDIBitsToDevice(dc, 0, 0, 3, 2, 0, 0, 0, 2, rows, &info, DIB_RGB_COLORS) == 2);
    CHECK(at(0, 0) == 0x030201 && at(2, 0) == 0x090807 && at(0, 1) == 0x0000ff && at(1, 1) == 0x00ff00 && at(2, 1) == 0xff0000);
    CHECK(at(3, 0) == 0x555555 && at(0, 2) == 0x555555);

    /* Partly outside, on both sides. */
    clear();
    SetDIBitsToDevice(dc, -1, 3, 3, 2, 0, 0, 0, 2, rows, &info, DIB_RGB_COLORS);
    CHECK(at(0, 3) == 0x060504 && at(1, 3) == 0x090807 && at(2, 3) == 0x555555);

    /* The source's lower left corner, and rows handed over one at a time. */
    clear();
    SetDIBitsToDevice(dc, 0, 0, 2, 1, 1, 1, 0, 2, rows, &info, DIB_RGB_COLORS);
    CHECK(at(0, 0) == 0x060504 && at(1, 0) == 0x090807);
    clear();
    CHECK(SetDIBitsToDevice(dc, 0, 0, 3, 2, 0, 0, 1, 1, rows[1], &info, DIB_RGB_COLORS) == 1);
    CHECK(at(0, 0) == 0x030201 && at(0, 1) == 0x555555);

    info.bmiHeader.biHeight = -2;
    clear();
    SetDIBitsToDevice(dc, 0, 0, 3, 2, 0, 0, 0, 2, rows, &info, DIB_RGB_COLORS);
    CHECK(at(0, 0) == 0x0000ff && at(0, 1) == 0x030201);

    struct { BITMAPINFOHEADER header; RGBQUAD colors[2]; } small = {
        {sizeof(BITMAPINFOHEADER), 4, 1, 1, 1, BI_RGB, 0, 0, 0, 0, 0}, {{1, 2, 3, 0}, {4, 5, 6, 0}}};
    BYTE bits[4] = {0x50};
    clear();
    SetDIBitsToDevice(dc, 0, 0, 4, 1, 0, 0, 0, 1, bits, (BITMAPINFO *)&small, DIB_RGB_COLORS);
    CHECK(at(0, 0) == 0x030201 && at(1, 0) == 0x060504 && at(2, 0) == 0x030201 && at(3, 0) == 0x060504);

    /* Packed as runs, as the example in Microsoft's "Bitmap Compression" has it: a run, pixels as they are up to a whole WORD, a move, ends. */
    struct { BITMAPINFOHEADER header; RGBQUAD colors[4]; } packed = {
        {sizeof(BITMAPINFOHEADER), 4, 3, 1, 8, BI_RLE8, 0, 0, 0, 4, 0}, {{0, 0, 0, 0}, {1, 1, 1, 0}, {2, 2, 2, 0}, {3, 3, 3, 0}}};
    BYTE eight[] = {3, 1, 1, 2, 0, 0, /* 1 1 1 2 */ 0, 3, 3, 2, 1, 0, 0, 2, 0, 1, 1, 3, 0, 1 /* 3 2 1, then one row up at the same place */};
    packed.header.biSizeImage = sizeof eight;
    clear();
    CHECK(SetDIBitsToDevice(dc, 0, 0, 4, 3, 0, 0, 0, 3, eight, (BITMAPINFO *)&packed, DIB_RGB_COLORS) == 3);
    CHECK(at(0, 2) == 0x010101 && at(2, 2) == 0x010101 && at(3, 2) == 0x020202 && at(0, 1) == 0x030303 && at(1, 1) == 0x020202 && at(2, 1) == 0x010101);
    CHECK(at(3, 0) == 0x030303 && at(2, 0) == 0);
    BYTE four[] = {3, 0x12, 0, 0, /* 1 2 1 */ 0, 3, 0x32, 0x10, 0, 1 /* 3 2 1 */};
    packed.header.biBitCount = 4, packed.header.biCompression = BI_RLE4, packed.header.biSizeImage = sizeof four;
    clear();
    CHECK(SetDIBitsToDevice(dc, 0, 0, 4, 3, 0, 0, 0, 3, four, (BITMAPINFO *)&packed, DIB_RGB_COLORS) == 3);
    CHECK(at(0, 2) == 0x010101 && at(1, 2) == 0x020202 && at(2, 2) == 0x010101 && at(0, 1) == 0x030303 && at(1, 1) == 0x020202 && at(2, 1) == 0x010101);
    /* One that says more than it has, and one that does not say how long it is. */
    packed.header.biSizeImage = 7;
    CHECK(SetDIBitsToDevice(dc, 0, 0, 4, 3, 0, 0, 0, 3, four, (BITMAPINFO *)&packed, DIB_RGB_COLORS) == 3);
    packed.header.biSizeImage = 0;
    CHECK(SetDIBitsToDevice(dc, 0, 0, 4, 3, 0, 0, 0, 3, four, (BITMAPINFO *)&packed, DIB_RGB_COLORS) == 0);

    other_forms(dc);
    there_and_back(dc);
    if (failures) return 1;
    puts("Device-independent bitmaps passed.");
    return 0;
}
