/* Pictures from files, stretched copies, and single points. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static HBITMAP open_file(const char *name, const void *data, DWORD size, int width, int height)
{
    HANDLE file = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD written;
    WriteFile(file, data, size, &written, NULL);
    CloseHandle(file);
    HBITMAP bitmap = LoadImageA(NULL, name, IMAGE_BITMAP, width, height, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    DeleteFileA(name);
    return bitmap;
}

int main(void)
{
    /* 3 by 2 points of 4 bits, the bottom row first: 1 2 3, then 3 2 1. */
    static const BYTE small[] = {'B', 'M', 86, 0, 0, 0, 0, 0, 0, 0, 78, 0, 0, 0, 40, 0, 0, 0, 3, 0, 0, 0, 2, 0, 0, 0, 1, 0, 4, 0,
                                 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0,
                                 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                 0x12, 0x30, 0, 0, 0x32, 0x10, 0, 0};
    enum { BLUE = 0xff0000, GREEN = 0x00ff00, RED = 0x0000ff }; /* as COLORREF */
    BYTE file[sizeof small];
    memcpy(file, small, sizeof file);
    HDC from = CreateCompatibleDC(NULL), to = CreateCompatibleDC(NULL);
    HBITMAP bitmap = open_file("picture_test.bmp", file, sizeof file, 0, 0);
    BITMAP about = {0};
    CHECK(bitmap && GetObjectA(bitmap, sizeof about, &about) && about.bmWidth == 3 && about.bmHeight == 2);
    HGDIOBJ old = SelectObject(from, bitmap);
    CHECK(GetPixel(from, 0, 0) == RED && GetPixel(from, 1, 0) == GREEN && GetPixel(from, 2, 0) == BLUE);
    CHECK(GetPixel(from, 0, 1) == BLUE && GetPixel(from, 2, 1) == RED);
    CHECK(GetPixel(from, 3, 0) == CLR_INVALID && GetPixel(from, 0, -1) == CLR_INVALID);
    CHECK(SetPixel(from, 1, 1, RGB(1, 2, 3)) == RGB(1, 2, 3) && GetPixel(from, 1, 1) == RGB(1, 2, 3) && SetPixel(from, 9, 9, 0) == CLR_INVALID);

    HBITMAP page = CreateCompatibleBitmap(from, 8, 6);
    HGDIOBJ old_page = SelectObject(to, page);
    CHECK(StretchBlt(to, 0, 0, 6, 4, from, 0, 0, 3, 2, SRCCOPY)); /* twice the size */
    CHECK(GetPixel(to, 0, 0) == RED && GetPixel(to, 1, 1) == RED && GetPixel(to, 2, 0) == GREEN && GetPixel(to, 5, 3) == RED && !GetPixel(to, 6, 0) && !GetPixel(to, 0, 4));
    CHECK(StretchBlt(to, 5, 0, -6, 4, from, 0, 0, 3, 2, SRCCOPY)); /* mirrored */
    CHECK(GetPixel(to, 0, 0) == BLUE && GetPixel(to, 5, 0) == RED && GetPixel(to, 0, 3) == RED);
    CHECK(StretchBlt(to, 0, 5, 3, -2, from, 0, 0, 3, 2, SRCCOPY)); /* upside down */
    CHECK(GetPixel(to, 0, 4) == BLUE && GetPixel(to, 0, 5) == RED);
    PatBlt(to, 0, 0, 8, 6, BLACKNESS);
    CHECK(StretchBlt(to, -2, -2, 12, 8, from, 0, 0, 3, 2, SRCCOPY)); /* larger than the page on every side */
    CHECK(GetPixel(to, 0, 0) == RED && GetPixel(to, 2, 0) == GREEN && GetPixel(to, 7, 5) == RED);
    CHECK(StretchBlt(to, 0, 0, 1, 1, from, 0, 0, 3, 2, SRCINVERT) && !GetPixel(to, 0, 0));
    PatBlt(to, 0, 0, 8, 6, WHITENESS);
    SelectObject(to, GetStockObject(WHITE_BRUSH));
    CHECK(StretchBlt(to, 0, 0, 6, 4, from, 0, 0, 3, 2, 0x005F00E9) && GetPixel(to, 0, 0) == 0); /* one without a name: not both the brush and the page */

    HBITMAP larger = open_file("picture_test.bmp", file, sizeof file, 6, 4);
    CHECK(larger && GetObjectA(larger, sizeof about, &about) && about.bmWidth == 6 && about.bmHeight == 4);
    DeleteObject(larger);
    /* Broken files give nothing. */
    CHECK(!LoadImageA(NULL, "not_there.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE));
    CHECK(!open_file("picture_test.bmp", file, sizeof file - 1, 0, 0) && !open_file("picture_test.bmp", file, 20, 0, 0));
    for (DWORD i = 14; i < 54; ++i) { /* any one byte of the header wrong: a picture or none, never a crash */
        memcpy(file, small, sizeof file);
        file[i] = 0xff;
        HBITMAP odd = open_file("picture_test.bmp", file, sizeof file, 0, 0);
        if (odd) DeleteObject(odd);
    }

    HANDLE mutex = CreateMutexA(NULL, FALSE, "picture test"), again = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, "picture test");
    CHECK(mutex && again && !OpenMutexA(MUTEX_ALL_ACCESS, FALSE, "another name") && GetLastError() == ERROR_FILE_NOT_FOUND);
    CloseHandle(again), CloseHandle(mutex);
    SelectObject(from, old), SelectObject(to, old_page);
    DeleteObject(bitmap), DeleteObject(page), DeleteDC(from), DeleteDC(to);
    return failures != 0;
}
