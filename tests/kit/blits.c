/* BitBlt between bitmaps of every depth, each blit against the same one done point by point. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 40, HEIGHT = 12 };
typedef struct Picture { HDC dc; HBITMAP bitmap; int depth; } Picture;

static unsigned seed = 1;
static int any(int count) { return seed = seed * 1103515245u + 12345u, (int)((seed >> 8) % (unsigned)count); }

/* Depth 1 is a monochrome bitmap. The colors of the palettes lie far enough apart that each is the nearest to itself. */
static Picture make(int depth, bool upward, unsigned first_color)
{
    struct { BITMAPINFOHEADER header; DWORD colors[256]; } info = {{sizeof info.header, WIDTH, upward ? HEIGHT : -HEIGHT, 1, (WORD)depth, BI_RGB, 0, 0, 0, 0, 0}, {0}};
    Picture p = {CreateCompatibleDC(NULL), NULL, depth};
    void *bits;
    for (unsigned i = 0; i < 256; ++i) info.colors[(i + first_color) & 255] = (i >> 5) * 36 << 16 | (i >> 2 & 7) * 36 << 8 | (i & 3) * 85;
    p.bitmap = depth == 1 ? CreateBitmap(WIDTH, HEIGHT, 1, 1, NULL) : CreateDIBSection(NULL, (BITMAPINFO *)&info, DIB_RGB_COLORS, &bits, NULL, 0);
    SelectObject(p.dc, p.bitmap);
    SetTextColor(p.dc, RGB(0, 36, 252)), SetBkColor(p.dc, RGB(85, 0, 0));
    for (int i = 0; i < WIDTH * HEIGHT; ++i) SetPixel(p.dc, i % WIDTH, i / WIDTH, depth == 1 ? (any(2) ? RGB(255, 255, 255) : 0) : any(4) ? info.colors[any(256)] : RGB(85, 0, 0));
    return p;
}

static COLORREF blended(COLORREF to, COLORREF from, DWORD rop)
{
    return (rop == SRCCOPY ? from : rop == NOTSRCCOPY ? ~from : rop == SRCAND ? to & from : rop == SRCPAINT ? to | from : to ^ from) & 0xffffff;
}

static COLORREF seen(const Picture *from, int x, int y, const Picture *to) /* the source's color as the destination takes it */
{
    COLORREF color = GetPixel(from->dc, x, y);
    if (from->depth == 1 && to->depth != 1) return color ? GetBkColor(to->dc) : GetTextColor(to->dc);
    return from->depth != 1 && to->depth == 1 ? (color == GetBkColor(from->dc) ? 0xffffff : 0) : color;
}

int main(void)
{
    static const int depths[] = {1, 8, 16, 24, 32};
    static const DWORD rops[] = {SRCCOPY, NOTSRCCOPY, SRCAND, SRCPAINT, SRCINVERT};
    int failures = 0;
    for (int n = 0; n < 3000; ++n) {
        Picture to = make(depths[any(5)], any(2), 0), other = make(depths[any(5)], any(2), any(2) ? 0 : 77), *from = any(4) ? &other : &to;
        Picture wanted = make(to.depth, false, 0);
        DWORD rop = rops[any(5)];
        int x = any(50) - 8, y = any(18) - 4, width = any(50), height = any(16), source_x = any(50) - 8, source_y = any(18) - 4;
        for (int i = 0; i < WIDTH * HEIGHT; ++i) SetPixel(wanted.dc, i % WIDTH, i / WIDTH, GetPixel(to.dc, i % WIDTH, i / WIDTH));
        for (int j = 0; j < height; ++j) {
            for (int i = 0; i < width; ++i) {
                int sx = source_x + i, sy = source_y + j, dx = x + i, dy = y + j;
                if (sx < 0 || sy < 0 || dx < 0 || dy < 0 || sx >= WIDTH || sy >= HEIGHT || dx >= WIDTH || dy >= HEIGHT) continue;
                SetPixel(wanted.dc, dx, dy, blended(GetPixel(to.dc, dx, dy), seen(from, sx, sy, &to), rop));
            }
        }
        bool good = BitBlt(to.dc, x, y, width, height, from->dc, source_x, source_y, rop);
        for (int i = 0; i < WIDTH * HEIGHT; ++i) good &= GetPixel(to.dc, i % WIDTH, i / WIDTH) == GetPixel(wanted.dc, i % WIDTH, i / WIDTH);
        if (!good && ++failures < 10) fprintf(stderr, "blit %d: from %d bits%s to %d bits, rop %08x\n", n, from->depth, from == &to ? " (itself)" : "", to.depth, (unsigned)rop);
        const Picture all[] = {to, other, wanted};
        for (int i = 0; i < 3; ++i) DeleteDC(all[i].dc), DeleteObject(all[i].bitmap);
    }
    return failures != 0;
}
