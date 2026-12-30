#include <windows.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static uint32_t *pixels;
static uint32_t at(int x, int y) { return pixels[y * 4 + x] & 0xffffff; }
static void clear(void) { for (int i = 0; i < 16; ++i) pixels[i] = 0x555555; }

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

    if (failures) return 1;
    puts("Device-independent bitmaps passed.");
    return 0;
}
