/* Icons made by programs, image lists, and clip areas with holes: the picture is read back from memory. */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/picture.h"

const char kit_program_name[] = "kit-icons-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { SIDE = 40 };
static const COLORREF RED = RGB(255, 0, 0), WHITE_COLOR = RGB(255, 255, 255);
static HDC dc;
static uint32_t *bits;
static void clear(void) { PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS); }
static int count(uint32_t color)
{
    int found = 0;
    GdiFlush();
    for (int i = 0; i < SIDE * SIDE; ++i) found += (bits[i] & 0xffffff) == color;
    return found;
}

static void clipping(void)
{
    HBRUSH red = CreateSolidBrush(RED);
    RECT all = {0, 0, SIDE, SIDE};
    clear();
    CHECK(IntersectClipRect(dc, 5, 5, 30, 30) == SIMPLEREGION);
    CHECK(ExcludeClipRect(dc, 10, 10, 20, 20) == COMPLEXREGION);
    FillRect(dc, &all, red);
    CHECK(count(0xff0000) == 525);
    CHECK(GetPixel(dc, 5, 5) == RED && GetPixel(dc, 12, 12) == CLR_INVALID); /* what cannot be drawn on cannot be read */
    SelectClipRgn(dc, NULL);
    CHECK(GetPixel(dc, 12, 12) == WHITE_COLOR && GetPixel(dc, 30, 30) == WHITE_COLOR && GetPixel(dc, 5, 5) == RED);
    DeleteObject(red);

    HRGN a = CreateRectRgn(0, 0, 10, 10), b = CreateRectRgn(20, 0, 30, 10);
    CHECK(CombineRgn(a, a, b, RGN_OR) == COMPLEXREGION);
    union { RGNDATA data; char room[sizeof(RGNDATAHEADER) + 4 * sizeof(RECT)]; } region;
    memset(&region, 0, sizeof region);
    DWORD size = GetRegionData(a, 0, NULL), got = GetRegionData(a, 64, &region.data);
    const RECT *parts = (const RECT *)(const void *)region.data.Buffer;
    CHECK(size == 64 && got == 64);
    CHECK(region.data.rdh.dwSize == 32 && region.data.rdh.nCount == 2 && region.data.rdh.rcBound.right == 30 && parts[1].left == 20);
    DeleteObject(a), DeleteObject(b);
}

static void icons(void)
{
    BYTE mask[32], none[32] = {0};
    uint32_t colors[256];
    ICONINFO about;
    BITMAP picture;
    for (int i = 0; i < 32; ++i) mask[i] = i % 2 ? 0xff : 0; /* the right half is clear */
    for (int i = 0; i < 256; ++i) colors[i] = i % 16 < 8 ? 0xff0000 : 0; /* a color where the mask is clear would turn the ground round */
    HBITMAP two = CreateBitmap(17, 3, 1, 1, NULL);
    CHECK(GetObjectA(two, sizeof picture, &picture) && picture.bmBitsPixel == 1 && picture.bmWidthBytes == 4 && !picture.bmBits);
    DeleteObject(two);
    HICON dark = CreateIcon(NULL, 16, 16, 1, 1, mask, none);
    clear();
    CHECK(dark && DrawIconEx(dc, 0, 0, dark, 16, 16, 0, NULL, DI_NORMAL) && GetPixel(dc, 2, 2) == 0 && GetPixel(dc, 12, 2) == WHITE_COLOR);
    /* two colors: one bitmap, twice as high, has the mask and then the picture */
    CHECK(GetIconInfo(dark, &about) && about.fIcon && about.xHotspot == 8 && !about.hbmColor && GetObjectA(about.hbmMask, sizeof picture, &picture) && picture.bmHeight == 32 && picture.bmWidth == 16);
    HICON again = CreateIconIndirect(&about);
    clear();
    CHECK(again && DrawIconEx(dc, 0, 0, again, 0, 0, 0, NULL, DI_NORMAL) && GetPixel(dc, 2, 2) == 0 && GetPixel(dc, 12, 2) == WHITE_COLOR);
    DeleteObject(about.hbmMask), DestroyIcon(again);

    ICONINFO made = {TRUE, 0, 0, CreateBitmap(16, 16, 1, 1, mask), CreateBitmap(16, 16, 1, 32, colors)};
    HICON red = CreateIconIndirect(&made);
    clear();
    CHECK(red && DrawIconEx(dc, 0, 0, red, 32, 32, 0, NULL, DI_NORMAL));
    CHECK(GetPixel(dc, 4, 4) == RED && GetPixel(dc, 15, 31) == RED && GetPixel(dc, 20, 4) == WHITE_COLOR);
    CHECK(GetIconInfo(red, &about) && about.hbmColor && GetObjectA(about.hbmMask, sizeof picture, &picture) && picture.bmHeight == 16);
    DeleteObject(about.hbmMask), DeleteObject(about.hbmColor);

    HIMAGELIST list = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 2, 2);
    clear();
    CHECK(ImageList_AddIcon(list, red) == 0 && ImageList_AddMasked(list, made.hbmColor, RED) == 1 && ImageList_GetImageCount(list) == 2);
    CHECK(ImageList_Draw(list, 0, dc, 20, 20, ILD_TRANSPARENT) && GetPixel(dc, 21, 21) == RED && GetPixel(dc, 34, 21) == WHITE_COLOR);
    CHECK(ImageList_Draw(list, 1, dc, 0, 0, ILD_TRANSPARENT) && GetPixel(dc, 3, 3) == WHITE_COLOR);
    CHECK(ImageList_Remove(list, -1) && !ImageList_GetImageCount(list) && ImageList_Destroy(list));
    CHECK(!ImageList_Destroy(list) && !ImageList_GetImageCount(list) && !ImageList_Destroy((HIMAGELIST)(void *)dc)); /* gone, and never one */
    DeleteObject(made.hbmMask), DeleteObject(made.hbmColor), DestroyIcon(red), DestroyIcon(dark);
}

/* A cursor file as Unity writes it: 32 bits with alpha, and a mask that calls every point clear. Windows then asks the alpha alone. */
static void alpha_over_mask(void)
{
    enum { WIDE = 37, HEAD = 22, ROWS = WIDE * WIDE * 4, MASK = 8 * WIDE };
    static BYTE file[HEAD + sizeof(BITMAPINFOHEADER) + ROWS + MASK];
    const BITMAPINFOHEADER header = {.biSize = sizeof header, .biWidth = WIDE, .biHeight = WIDE * 2, .biPlanes = 1, .biBitCount = 32};
    const DWORD place[2] = {sizeof file - HEAD, HEAD};
    const WORD kind[3] = {0, 2, 1}, hot[2] = {3, 4};
    memcpy(file, kind, sizeof kind), file[6] = file[7] = WIDE, memcpy(file + 10, hot, sizeof hot), memcpy(file + 14, place, sizeof place);
    memcpy(file + HEAD, &header, sizeof header);
    for (int i = 0; i < WIDE * WIDE; ++i) { /* white all over, and only the left half can be seen */
        const uint32_t point = i % WIDE < WIDE / 2 ? 0xffffffff : 0x00ffffff;
        memcpy(file + HEAD + sizeof header + i * 4, &point, 4);
    }
    memset(file + sizeof file - MASK, 0xff, MASK);

    char folder[MAX_PATH], name[MAX_PATH];
    DWORD written = 0;
    CHECK(GetTempPathA(sizeof folder, folder) && GetTempFileNameA(folder, "cur", 0, name));
    HANDLE out = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(WriteFile(out, file, sizeof file, &written, NULL) && written == sizeof file);
    CloseHandle(out);
    HICON cursor = (HICON)LoadImageA(NULL, name, IMAGE_CURSOR, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
    DeleteFileA(name);
    const KitPicture *picture = kit_icon_picture(cursor);
    CHECK(picture && picture->width == 32 && picture->height == 32 && picture->alpha);
    if (!picture) return;
    CHECK(kit_cursor_point(picture, 32 * 5 + 4) == 0xffffffff && kit_cursor_point(picture, 32 * 5 + 28) >> 24 == 0);

    RECT all = {0, 0, SIDE, SIDE};
    HBRUSH red = CreateSolidBrush(RED);
    FillRect(dc, &all, red);
    CHECK(DrawIconEx(dc, 0, 0, cursor, 32, 32, 0, NULL, DI_NORMAL) && GetPixel(dc, 4, 5) == WHITE_COLOR && GetPixel(dc, 28, 5) == RED);
    DeleteObject(red), DestroyCursor((HCURSOR)cursor);

    /* without alpha the mask says it, and a color in a hole stays black in the pointer */
    BYTE mask[32];
    uint32_t colors[256];
    for (int i = 0; i < 32; ++i) mask[i] = i % 2 ? 0xff : 0;
    for (int i = 0; i < 256; ++i) colors[i] = i % 16 < 12 ? 0xff0000 : 0;
    ICONINFO made = {FALSE, 0, 0, CreateBitmap(16, 16, 1, 1, mask), CreateBitmap(16, 16, 1, 32, colors)};
    HICON plain = CreateIconIndirect(&made);
    CHECK((picture = kit_icon_picture(plain)) && !picture->alpha);
    CHECK(picture && kit_cursor_point(picture, 2) == 0xffff0000 && kit_cursor_point(picture, 10) == 0xff000000 && kit_cursor_point(picture, 14) == 0);
    DeleteObject(made.hbmMask), DeleteObject(made.hbmColor), DestroyCursor((HCURSOR)plain);
}

int main(void)
{
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof info.bmiHeader, .biWidth = SIDE, .biHeight = -SIDE, .biPlanes = 1, .biBitCount = 32}};
    void *room;
    dc = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &room, NULL, 0));
    bits = room;
    clipping(), icons(), alpha_over_mask();
    return failures != 0;
}
