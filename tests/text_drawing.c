#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static int dark_pixels(HDC dc, int width, int height)
{
    BITMAP bitmap;
    CHECK(GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof bitmap, &bitmap) == sizeof bitmap);
    int count = 0;
    for (int i = 0; i < width * height; ++i) count += (((const DWORD *)bitmap.bmBits)[i] & 0xffffff) != 0xffffff;
    return count;
}

int main(void)
{
    const int width = 200, height = 40;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    RECT all = {0, 0, width, height};
    SelectObject(dc, bitmap);
    const int fonts[] = {OEM_FIXED_FONT, ANSI_FIXED_FONT, ANSI_VAR_FONT, SYSTEM_FONT, DEFAULT_GUI_FONT};
    for (size_t i = 0; i < sizeof fonts / sizeof *fonts; ++i) {
        FillRect(dc, &all, GetStockObject(WHITE_BRUSH));
        CHECK(!dark_pixels(dc, width, height));
        CHECK(SelectObject(dc, GetStockObject(fonts[i])));
        CHECK(TextOutA(dc, 2, 2, "Time: 0:00", 10));
        int dark = dark_pixels(dc, width, height);
        printf("stock font %d: %d dark pixels\n", fonts[i], dark);
        CHECK(dark > 100);
    }
    DeleteDC(dc);
    DeleteObject(bitmap);
    return failures != 0;
}
