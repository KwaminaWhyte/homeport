/* Rectangle, TransparentBlt, DrawEdge, system colors, and bitmaps from files. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static uint32_t *pixels;
static uint32_t at(int x, int y) { return pixels[y * 16 + x] & 0xffffff; }

int main(void)
{
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), 16, -16, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    HDC dc = CreateCompatibleDC(NULL), source = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0));
    RECT all = {0, 0, 16, 16};

    /* The right and bottom edges are left out. The border is the pen, the inside the brush. */
    FillRect(dc, &all, GetStockObject(WHITE_BRUSH));
    SelectObject(dc, CreatePen(PS_SOLID, 1, RGB(255, 0, 0)));
    SelectObject(dc, CreateSolidBrush(RGB(0, 255, 0)));
    CHECK(Rectangle(dc, 2, 2, 8, 6));
    CHECK(at(2, 2) == 0xff0000 && at(7, 5) == 0xff0000 && at(3, 3) == 0x00ff00 && at(6, 4) == 0x00ff00 && at(8, 2) == 0xffffff && at(2, 6) == 0xffffff);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 3, 3, 7, 5);
    SelectObject(dc, GetStockObject(NULL_PEN));
    Rectangle(dc, 0, 0, 16, 16);
    CHECK(at(3, 3) == 0xff0000 && at(0, 0) == 0xffffff);

    /* The font of message boxes, with and without the field that Windows Vista added. */
    NONCLIENTMETRICSW desktop = {.cbSize = sizeof desktop};
    CHECK(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, 0, &desktop, 0) && desktop.lfMessageFont.lfHeight == -11 && desktop.lfMessageFont.lfFaceName[0] == 'M');
    NONCLIENTMETRICSA older = {.cbSize = sizeof older - sizeof(int), .iPaddedBorderWidth = 77};
    CHECK(SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, 0, &older, 0) && !strcmp(older.lfMessageFont.lfFaceName, "MS Shell Dlg") && older.iPaddedBorderWidth == 77);
    older.cbSize = 12;
    CHECK(!SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, 0, &older, 0));

    /* A system color plus one is a brush. */
    CHECK(GetSysColor(COLOR_WINDOW) == RGB(255, 255, 255) && GetSysColor(COLOR_HIGHLIGHT) == RGB(0, 0, 128));
    FillRect(dc, &all, (HBRUSH)(COLOR_BTNFACE + 1));
    CHECK(at(9, 9) == 0xc0c0c0);
    RECT edge = {0, 0, 16, 16};
    CHECK(DrawEdge(dc, &edge, EDGE_SUNKEN, BF_RECT | BF_ADJUST) && edge.left == 2 && edge.bottom == 14);
    CHECK(at(0, 0) == 0x808080 && at(1, 1) == 0x000000 && at(14, 14) == 0xdfdfdf && at(15, 15) == 0xffffff);

    /* A file of 24 bits, 2 x 2: red and green over blue and black, read as Windows writes it. */
    BYTE file[14 + 40 + 16] = {'B', 'M', sizeof file, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0};
    BYTE rows[16] = {0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0, 0xff, 0, 0, 0};
    char path[MAX_PATH];
    BITMAP size;
    DWORD done;
    memcpy(file + 54, rows, sizeof rows);
    GetTempPathA(sizeof path, path);
    strcat(path, "kit_shapes.bmp");
    HANDLE out = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(out, file, sizeof file, &done, NULL);
    CloseHandle(out);
    HBITMAP bitmap = LoadImageA(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
    CHECK(bitmap && GetObjectA(bitmap, sizeof size, &size) && size.bmWidth == 2 && size.bmHeight == 2);
    SelectObject(source, bitmap);
    BitBlt(dc, 0, 0, 2, 2, source, 0, 0, SRCCOPY);
    CHECK(at(0, 0) == 0xff0000 && at(1, 0) == 0x00ff00 && at(0, 1) == 0x0000ff && at(1, 1) == 0);
    CHECK(!LoadImageA(NULL, "no such file.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE));
    /* Cut short, it is refused. */
    out = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(out, file, sizeof file - 1, &done, NULL);
    CloseHandle(out);
    CHECK(!LoadImageA(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE));
    DeleteFileA(path);

    /* Stretched to twice its size without the black, and partly outside. */
    FillRect(dc, &all, GetStockObject(WHITE_BRUSH));
    CHECK(TransparentBlt(dc, 4, 4, 4, 4, source, 0, 0, 2, 2, RGB(0, 0, 0)));
    CHECK(at(5, 5) == 0xff0000 && at(6, 4) == 0x00ff00 && at(4, 7) == 0x0000ff && at(7, 7) == 0xffffff && at(8, 4) == 0xffffff);
    CHECK(TransparentBlt(dc, -1, -1, 2, 2, source, 0, 0, 2, 2, RGB(255, 0, 0)) && at(0, 0) == 0x000000);
    CHECK(!TransparentBlt(dc, 0, 0, 2, 2, source, 1, 0, 2, 2, 0));
    CHECK(MulDiv(7, 96, 72) == 9 && MulDiv(INT32_MAX, 4, 4) == INT32_MAX && MulDiv(1, 1, 0) == -1 && MulDiv(-5, 1, 2) == -3);

    /* A deleted object, or a number that never was one, makes calls fail and does no harm. */
    HBRUSH gone = CreateSolidBrush(0);
    DeleteObject(gone);
    CHECK(!SelectObject(dc, gone) && !DeleteObject(gone) && !SelectObject(dc, (HGDIOBJ)0x1234) && !GetObjectA(gone, 0, NULL));
    /* One still in use goes only when another takes its place. */
    HBRUSH busy = CreateSolidBrush(RGB(1, 2, 3)), old = SelectObject(dc, busy);
    HGDIOBJ many[600];
    CHECK(DeleteObject(busy) && Rectangle(dc, 0, 0, 4, 4) && at(2, 2) == 0x010203);
    SelectObject(dc, old);
    for (int i = 0; i < 600; ++i) many[i] = CreateSolidBrush((COLORREF)i);
    for (int i = 0; i < 600; i += 2) CHECK(DeleteObject(many[i]));
    for (int i = 1; i < 600; i += 2) CHECK(DeleteObject(many[i]) && !DeleteObject(many[i]));

    if (failures) return 1;
    puts("Shapes passed.");
    return 0;
}
