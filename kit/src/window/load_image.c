/* Pictures from the program's resources and from .bmp files. */
#include "kit.h"

#include <stdlib.h>
#include <string.h>

enum { LARGEST = 16384, FILE_HEADER = 14 };

/* An uncompressed bitmap: its header, its colors, then its rows, which a file may put further on. */
static HBITMAP decode(const uint8_t *data, size_t size, size_t rows)
{
    BITMAPINFOHEADER header;
    if (size < sizeof header) return NULL;
    memcpy(&header, data, sizeof header);
    int width = header.biWidth, depth = header.biBitCount;
    if (header.biSize < sizeof header || header.biSize > size || width <= 0 || width > LARGEST || !header.biHeight || header.biHeight > LARGEST ||
        header.biHeight < -LARGEST) return NULL;
    int height = abs(header.biHeight);
    bool masked = header.biCompression == BI_BITFIELDS && (depth == 16 || depth == 32);
    if (header.biCompression != BI_RGB && !masked) return NULL; /* run-length packed */
    if (depth != 1 && depth != 4 && depth != 8 && depth != 16 && depth != 24 && depth != 32) return NULL;
    size_t colors = header.biClrUsed ? header.biClrUsed : depth <= 8 ? (size_t)1 << depth : 0;
    size_t stride = ((size_t)width * (size_t)depth + 31) / 32 * 4, after = header.biSize + (masked && header.biSize == sizeof header ? 12 : colors * 4);
    if (!rows) rows = after;
    if (colors > 256 || after > size || rows < after || rows > size || size - rows < stride * (size_t)height) return NULL;
    HBITMAP bitmap = kit_create_bitmap32(width, height);
    HDC dc = bitmap ? CreateCompatibleDC(NULL) : NULL;
    if (!dc) return bitmap ? (DeleteObject(bitmap), NULL) : NULL;
    HGDIOBJ old = SelectObject(dc, bitmap);
    SetDIBitsToDevice(dc, 0, 0, (DWORD)width, (DWORD)height, 0, 0, 0, (UINT)height, data + rows, (const BITMAPINFO *)(const void *)data, DIB_RGB_COLORS);
    SelectObject(dc, old);
    DeleteDC(dc);
    return bitmap;
}

HBITMAP WINAPI LoadBitmapA(HINSTANCE instance, LPCSTR name)
{
    HRSRC found = FindResourceA(instance, name, (LPCSTR)RT_BITMAP);
    const uint8_t *data = found ? LockResource(LoadResource(instance, found)) : NULL;
    return data ? decode(data, SizeofResource(instance, found), 0) : NULL;
}

static HBITMAP from_file(const char *name)
{
    HANDLE file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(file, NULL), got = 0, rows;
    uint8_t *block = size > FILE_HEADER && size != INVALID_FILE_SIZE ? malloc((size_t)size + 2) : NULL;
    uint8_t *data = block ? block + 2 : NULL; /* the numbers after the 14 bytes of file header then start on a multiple of 4 */
    HBITMAP bitmap = NULL;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && data[0] == 'B' && data[1] == 'M') {
        memcpy(&rows, data + 10, sizeof rows);
        if (rows >= FILE_HEADER) bitmap = decode(data + FILE_HEADER, size - FILE_HEADER, rows - FILE_HEADER);
    }
    free(block);
    CloseHandle(file);
    return bitmap;
}

static HBITMAP sized(HBITMAP bitmap, int width, int height)
{
    BITMAP about;
    if (!bitmap || !GetObjectA(bitmap, sizeof about, &about)) return bitmap;
    if (!width) width = about.bmWidth;
    if (!height) height = about.bmHeight;
    if (width == about.bmWidth && height == about.bmHeight) return bitmap;
    HBITMAP other = kit_create_bitmap32(width, height);
    HDC from = CreateCompatibleDC(NULL), to = CreateCompatibleDC(NULL);
    HGDIOBJ old_from = SelectObject(from, bitmap), old_to = SelectObject(to, other);
    StretchBlt(to, 0, 0, width, height, from, 0, 0, about.bmWidth, about.bmHeight, SRCCOPY);
    SelectObject(from, old_from), SelectObject(to, old_to);
    DeleteDC(from), DeleteDC(to), DeleteObject(bitmap);
    return other;
}

HANDLE WINAPI LoadImageA(HINSTANCE instance, LPCSTR name, UINT type, int width, int height, UINT flags)
{
    bool file = flags & LR_LOADFROMFILE;
    if (type == IMAGE_BITMAP) return sized(file ? from_file(name) : LoadBitmapA(instance, name), width, height);
    if (file) return SetLastError(ERROR_NOT_SUPPORTED), NULL; /* an icon or a pointer in a file of its own */
    return type == IMAGE_ICON ? (HANDLE)LoadIconA(instance, name) : (HANDLE)LoadCursorA(instance, name);
}
