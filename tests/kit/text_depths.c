/* Text has the same soft edges in a 16-bit bitmap as in a 32-bit one, in the nearest lower colors that 16 bits hold. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>

enum { WIDTH = 160, HEIGHT = 32 };

static HDC make(int depth, DWORD green, COLORREF back)
{
    struct { BITMAPINFOHEADER header; DWORD masks[3]; } info = {{sizeof info.header, WIDTH, -HEIGHT, 1, (WORD)depth, green ? BI_BITFIELDS : BI_RGB, 0, 0, 0, 0, 0},
                                                              {green == 0x7e0 ? 0xf800 : 0x7c00, green, 0x1f}};
    void *bits;
    HDC dc = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateDIBSection(NULL, (BITMAPINFO *)&info, DIB_RGB_COLORS, &bits, NULL, 0));
    SelectObject(dc, CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial"));
    for (int i = 0; i < WIDTH * HEIGHT; ++i) SetPixel(dc, i % WIDTH, i / WIDTH, back);
    return dc;
}

/* While the program has smoothing off, a font that asks for no quality has hard edges, as an engine needs that cuts letters out by color. */
static int soft_ones(int quality)
{
    HDC dc = make(32, 0, 0);
    int soft = 0;
    SelectObject(dc, CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, (DWORD)quality, 0, "Arial"));
    SetTextColor(dc, 0xffffff), SetBkColor(dc, 0);
    TextOutA(dc, 2, 4, "Soft edges, 16", 14);
    for (int i = 0; i < WIDTH * HEIGHT; ++i) soft += GetPixel(dc, i % WIDTH, i / WIDTH) % 0xffffff != 0;
    return soft;
}
static bool settings(void)
{
    BOOL before = FALSE, off = TRUE, after = FALSE;
    const bool usual = SystemParametersInfoA(SPI_GETFONTSMOOTHING, 0, &before, 0) && before && soft_ones(DEFAULT_QUALITY);
    const bool hard = SystemParametersInfoA(SPI_SETFONTSMOOTHING, FALSE, NULL, 0) && SystemParametersInfoW(SPI_GETFONTSMOOTHING, 0, &off, 0) && !off && !soft_ones(DEFAULT_QUALITY) &&
                      soft_ones(ANTIALIASED_QUALITY);
    return usual && hard && SystemParametersInfoW(SPI_SETFONTSMOOTHING, TRUE, NULL, 0) && SystemParametersInfoA(SPI_GETFONTSMOOTHING, 0, &after, 0) && after && soft_ones(DEFAULT_QUALITY);
}

static int kept(int level, int bits) { level >>= 8 - bits; return level << (8 - bits) | level >> (2 * bits - 8); }

int main(void)
{
    static const DWORD greens[] = {0, 0x3e0, 0x7e0};
    static const COLORREF colors[] = {0, 0xffffff};
    int failures = settings() ? 0 : (fprintf(stderr, "the setting for smooth fonts\n"), 1);
    for (int n = 0; n < 12; ++n) {
        DWORD green = greens[n % 3];
        COLORREF back = colors[n / 3 % 2], text = colors[1 - n / 3 % 2];
        HDC dcs[] = {make(32, 0, back), make(16, green, back)};
        for (int i = 0; i < 2; ++i) {
            SetTextColor(dcs[i], text), SetBkColor(dcs[i], back), SetBkMode(dcs[i], n < 6 ? TRANSPARENT : OPAQUE);
            TextOutA(dcs[i], 2, 4, "Soft edges, 16", 14);
        }
        int wrong = 0, soft = 0;
        for (int i = 0; i < WIDTH * HEIGHT; ++i) {
            COLORREF full = GetPixel(dcs[0], i % WIDTH, i / WIDTH), seen = GetPixel(dcs[1], i % WIDTH, i / WIDTH);
            soft += full != back && full != text;
            wrong += seen != RGB(kept(GetRValue(full), 5), kept(GetGValue(full), green == 0x7e0 ? 6 : 5), kept(GetBValue(full), 5));
        }
        if (wrong || !soft) ++failures, fprintf(stderr, "text %d, green %03x: %d points differ, %d soft ones\n", n, (unsigned)green, wrong, soft);
    }
    return failures != 0;
}
