/* wglUseFontBitmaps: a display list for each letter of the device context's font, drawn with glBitmap. */
#include "gl_local.h"

#include <string.h>

/* One letter in a picture of its own, with room all round for what reaches out of its place. */
typedef struct Letter { HDC dc; uint32_t *pixels; int width, height, stride, room, ascent; BYTE *bits; } Letter;

static bool letter(Letter *l, const WCHAR *wide, const char *narrow, GLuint list)
{
    SIZE size = {0, 0};
    if (wide ? !GetTextExtentPoint32W(l->dc, wide, 1, &size) : !GetTextExtentPoint32A(l->dc, narrow, 1, &size)) return false;
    RECT all = {0, 0, l->width, l->height};
    FillRect(l->dc, &all, GetStockObject(BLACK_BRUSH));
    if (wide) TextOutW(l->dc, l->room, l->room, wide, 1);
    else TextOutA(l->dc, l->room, l->room, narrow, 1);
    int left = l->width, right = 0, top = l->height, bottom = 0;
    for (int y = 0; y < l->height; ++y) {
        for (int x = 0; x < l->width; ++x) {
            if (!(l->pixels[(ptrdiff_t)y * l->stride + x] & 0x80)) continue;
            left = min(left, x), right = max(right, x + 1), top = min(top, y), bottom = max(bottom, y + 1);
        }
    }
    int width = max(right - left, 0), height = max(bottom - top, 0);
    size_t row = (size_t)(width + 31) / 32 * 4;
    memset(l->bits, 0, row * (size_t)height);
    for (int y = 0; y < height; ++y) /* the lowest row first */
        for (int x = 0; x < width; ++x)
            if (l->pixels[(ptrdiff_t)(bottom - 1 - y) * l->stride + left + x] & 0x80) l->bits[(size_t)y * row + (size_t)x / 8] |= (BYTE)(0x80 >> x % 8);
    gl.NewList(list, GL_COMPILE);
    if (width) gl.Bitmap(width, height, (GLfloat)(l->room - left), (GLfloat)(bottom - l->room - l->ascent), (GLfloat)size.cx, 0, l->bits);
    else gl.Bitmap(0, 0, 0, 0, (GLfloat)size.cx, 0, NULL);
    gl.EndList();
    return true;
}

static BOOL letters(HDC dc, DWORD first, DWORD count, DWORD list, bool wide)
{
    TEXTMETRICA metrics;
    Letter l = {0};
    const Context *context = kit_gl_context();
    if (!context || context->core || !count || !GetTextMetricsA(dc, &metrics)) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    l.dc = CreateCompatibleDC(dc);
    l.room = metrics.tmHeight, l.ascent = metrics.tmAscent;
    HBITMAP bitmap = kit_create_bitmap32(metrics.tmMaxCharWidth + 2 * l.room, metrics.tmHeight + 2 * l.room);
    BOOL done = l.dc && kit_bitmap_pixels(bitmap, &l.pixels, &l.width, &l.height, &l.stride) && (l.bits = SDL_malloc((size_t)(l.width + 31) / 8 * (size_t)l.height));
    if (done) {
        HGDIOBJ old = SelectObject(l.dc, bitmap), font = SelectObject(l.dc, GetCurrentObject(dc, OBJ_FONT));
        SetBkMode(l.dc, TRANSPARENT);
        SetTextColor(l.dc, 0xffffff);
        GLint buffer = 0;
        gl.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &buffer);
        gl.PushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        if (buffer) gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        static const GLenum plain[] = {GL_UNPACK_SWAP_BYTES, GL_UNPACK_LSB_FIRST, GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS};
        for (size_t i = 0; i < SDL_arraysize(plain); ++i) gl.PixelStorei(plain[i], 0);
        gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        for (DWORD i = 0; i < count && done; ++i) done = letter(&l, wide ? &(WCHAR){(WCHAR)(first + i)} : NULL, &(char){(char)(first + i)}, list + i);
        if (buffer) gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)buffer);
        gl.PopClientAttrib();
        SelectObject(l.dc, old), SelectObject(l.dc, font);
    }
    SDL_free(l.bits);
    if (l.dc) DeleteDC(l.dc);
    if (bitmap) DeleteObject(bitmap);
    return done;
}

BOOL WINAPI wglUseFontBitmapsA(HDC dc, DWORD first, DWORD count, DWORD list) { return letters(dc, first, count, list, false); }
BOOL WINAPI wglUseFontBitmapsW(HDC dc, DWORD first, DWORD count, DWORD list) { return letters(dc, first, count, list, true); }
