/* Shapes, brushes, raster operations, regions, clip areas and origins: their points on a small picture. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { SIZE_X = 24, SIZE_Y = 16, WHITE = 0xffffff, RED = 0xff0000, GREEN = 0x00ff00, BLUE = 0x0000ff };
static uint32_t *pixels;
static HDC dc;
static uint32_t at(int x, int y) { return pixels[y * SIZE_X + x] & 0xffffff; }
static void clear(void) { for (int i = 0; i < SIZE_X * SIZE_Y; ++i) pixels[i] = WHITE; }
static int count(uint32_t color)
{
    int found = 0;
    for (int i = 0; i < SIZE_X * SIZE_Y; ++i) found += (pixels[i] & 0xffffff) == color;
    return found;
}
/* The picture against rows of letters: . white, r g b k. */
static bool looks(const char *const *rows, int left, int top, int line)
{
    bool same = true;
    for (int y = 0; rows[y]; ++y) {
        for (int x = 0; rows[y][x]; ++x) {
            uint32_t color = at(left + x, top + y);
            char letter = color == WHITE ? '.' : color == RED ? 'r' : color == GREEN ? 'g' : color == BLUE ? 'b' : color == 0 ? 'k' : '?';
            same &= letter == rows[y][x];
        }
    }
    if (same && !getenv("SHOW")) return true;
    fprintf(stderr, "line %d has\n", line);
    for (int y = 0; y < SIZE_Y; ++y) {
        for (int x = 0; x < SIZE_X; ++x) {
            uint32_t color = at(x, y);
            fputc(color == WHITE ? '.' : color == RED ? 'r' : color == GREEN ? 'g' : color == BLUE ? 'b' : color == 0 ? 'k' : '?', stderr);
        }
        fputc('\n', stderr);
    }
    return same;
}
#define LOOKS(left, top, ...) CHECK(looks((const char *const[]){__VA_ARGS__, NULL}, left, top, __LINE__))

static void shapes(void)
{
    HPEN red = CreatePen(PS_SOLID, 1, RGB(255, 0, 0)), blue3 = CreatePen(PS_SOLID, 3, RGB(0, 0, 255));
    HBRUSH green = CreateSolidBrush(RGB(0, 255, 0));
    SelectObject(dc, red), SelectObject(dc, green);
    clear();
    CHECK(Ellipse(dc, 1, 1, 11, 9));
    LOOKS(1, 1, "...rrrr...", ".rrggggrr.", "rggggggggr", "rggggggggr", "rggggggggr", "rggggggggr", ".rrggggrr.", "...rrrr...");
    clear();
    CHECK(RoundRect(dc, 0, 0, 12, 8, 6, 6));
    LOOKS(0, 0, ".rrrrrrrrrr.", "rggggggggggr", "rggggggggggr", "rggggggggggr", "rggggggggggr", "rggggggggggr", "rggggggggggr", ".rrrrrrrrrr.");
    /* A closed shape: its lower and right edges are drawn by the pen alone. */
    const POINT triangle[] = {{2, 2}, {12, 2}, {2, 12}};
    clear();
    CHECK(Polygon(dc, triangle, 3));
    CHECK(at(2, 2) == RED && at(12, 2) == RED && at(2, 12) == RED && at(3, 3) == GREEN && at(7, 7) == RED && at(8, 7) == WHITE && at(3, 10) == GREEN);
    CHECK(count(RED) == 30);
    /* A line of several parts leaves its last point out, and does not move the position. */
    POINT place;
    MoveToEx(dc, 5, 6, NULL);
    clear();
    CHECK(Polyline(dc, triangle, 3) && at(2, 2) == RED && at(11, 2) == RED && at(12, 2) == RED && at(2, 12) == WHITE && at(2, 7) == WHITE);
    CHECK(GetCurrentPositionEx(dc, &place) && place.x == 5 && place.y == 6);
    CHECK(PolylineTo(dc, triangle, 3) && GetCurrentPositionEx(dc, &place) && place.x == 2 && place.y == 12);
    CHECK(!Polyline(dc, triangle, 1));
    /* A star drawn in one stroke: the middle is empty with one way of filling, and full with the other. */
    const POINT star[] = {{10, 0}, {15, 15}, {1, 5}, {19, 5}, {5, 15}};
    SelectObject(dc, GetStockObject(NULL_PEN));
    clear();
    CHECK(SetPolyFillMode(dc, WINDING) == ALTERNATE && Polygon(dc, star, 5) && at(10, 8) == GREEN);
    clear();
    CHECK(SetPolyFillMode(dc, ALTERNATE) == WINDING && Polygon(dc, star, 5) && at(10, 8) == WHITE && at(10, 3) == GREEN);
    /* A quarter of a pie, from the right side to the top. */
    SelectObject(dc, red);
    clear();
    CHECK(Pie(dc, 0, 0, 16, 16, 16, 8, 8, 0));
    CHECK(at(10, 5) == GREEN && at(5, 5) == WHITE && at(10, 11) == WHITE && at(5, 11) == WHITE && at(13, 2) == RED && at(8, 3) == RED && at(12, 8) == RED);
    clear();
    CHECK(Arc(dc, 0, 0, 16, 16, 16, 8, 8, 0) && at(13, 2) == RED && !count(GREEN) && at(2, 2) == WHITE && at(2, 13) == WHITE);
    clear();
    CHECK(Chord(dc, 0, 0, 16, 16, 16, 8, 8, 0) && at(12, 4) == GREEN && at(8, 7) == WHITE && at(9, 6) == WHITE);
    /* A wide pen lies on both sides of the edge. */
    SelectObject(dc, blue3), SelectObject(dc, GetStockObject(NULL_BRUSH));
    clear();
    CHECK(Ellipse(dc, 2, 2, 14, 14) && at(8, 1) == BLUE && at(8, 2) == BLUE && at(8, 3) == BLUE && at(8, 4) == WHITE && at(8, 0) == WHITE);
    /* Dashes, with and without the background between them. */
    HPEN dots = CreatePen(PS_DOT, 1, RGB(255, 0, 0));
    SelectObject(dc, dots);
    SetBkColor(dc, RGB(0, 0, 255));
    clear();
    MoveToEx(dc, 0, 0, NULL), LineTo(dc, 9, 0);
    SetBkMode(dc, TRANSPARENT);
    MoveToEx(dc, 0, 2, NULL), LineTo(dc, 9, 2);
    LOOKS(0, 0, "rrrbbbrrr.", "..........", "rrr...rrr.");
    SetBkMode(dc, OPAQUE), SetBkColor(dc, RGB(255, 255, 255));
    SelectObject(dc, GetStockObject(BLACK_PEN)), SelectObject(dc, GetStockObject(WHITE_BRUSH));
    DeleteObject(red), DeleteObject(blue3), DeleteObject(green), DeleteObject(dots);
}

static void brushes(void)
{
    LOGBRUSH about;
    LOGPEN pen;
    HBRUSH cross = CreateHatchBrush(HS_CROSS, RGB(255, 0, 0));
    RECT all = {0, 0, 8, 8};
    CHECK(cross && GetObjectA(cross, sizeof about, &about) == sizeof about && about.lbStyle == BS_HATCHED && about.lbHatch == HS_CROSS && about.lbColor == RGB(255, 0, 0));
    clear();
    FillRect(dc, &all, cross);
    CHECK(count(RED) == 15);
    /* A pattern of two colors takes the DC's, and starts at the brush origin. */
    static const BYTE bits[] = {0x80, 0, 0x40, 0};
    HBITMAP small = CreateBitmap(2, 2, 1, 1, bits);
    HBRUSH checked = CreatePatternBrush(small);
    CHECK(checked);
    DeleteObject(small);
    SetTextColor(dc, RGB(0, 0, 255)), SetBkColor(dc, RGB(0, 255, 0));
    SelectObject(dc, checked);
    clear();
    CHECK(PatBlt(dc, 0, 0, 4, 2, PATCOPY));
    LOOKS(0, 0, "gbgb.", "bgbg.");
    POINT before;
    CHECK(SetBrushOrgEx(dc, 1, 0, &before) && !before.x && !before.y && GetBrushOrgEx(dc, &before) && before.x == 1);
    CHECK(PatBlt(dc, 0, 0, 4, 2, PATCOPY));
    LOOKS(0, 0, "bgbg.", "gbgb.");
    SetBrushOrgEx(dc, 0, 0, NULL);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    SetTextColor(dc, 0), SetBkColor(dc, RGB(255, 255, 255));
    HPEN made = CreatePenIndirect(&(LOGPEN){PS_SOLID, {4, 9}, RGB(1, 2, 3)});
    CHECK(GetObjectA(made, sizeof pen, &pen) == sizeof pen && pen.lopnWidth.x == 4 && pen.lopnColor == RGB(1, 2, 3));
    HPEN joined = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | 0x200, 5, &(LOGBRUSH){BS_SOLID, RGB(9, 9, 9), 0}, 0, NULL);
    CHECK(joined && GetObjectType(joined) == OBJ_PEN);
    CHECK(!ExtCreatePen(PS_COSMETIC, 5, &(LOGBRUSH){BS_SOLID, 0, 0}, 0, NULL));
    CHECK(CreateBrushIndirect(&(LOGBRUSH){BS_NULL, 0, 0}) == GetStockObject(NULL_BRUSH) && UnrealizeObject(checked));
    DeleteObject(cross), DeleteObject(checked), DeleteObject(made), DeleteObject(joined);
}

static void operations(void)
{
    HPEN red = CreatePen(PS_SOLID, 1, RGB(255, 0, 0));
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    SelectObject(dc, red);
    /* Drawn twice with XOR, a line is gone. */
    clear();
    CHECK(SetROP2(dc, R2_XORPEN) == R2_COPYPEN && GetROP2(dc) == R2_XORPEN);
    MoveToEx(dc, 0, 0, NULL), LineTo(dc, 5, 0);
    CHECK(at(2, 0) == 0x00ffff);
    MoveToEx(dc, 0, 0, NULL), LineTo(dc, 5, 0);
    CHECK(count(WHITE) == SIZE_X * SIZE_Y);
    CHECK(!SetROP2(dc, 0) && !SetROP2(dc, 17) && GetROP2(dc) == R2_XORPEN);
    SetROP2(dc, R2_COPYPEN);
    /* All sixteen mixes against their formulas, on red over blue. */
    for (int mode = R2_BLACK; mode <= R2_WHITE; ++mode) {
        uint32_t p = RED, d = BLUE, want = 0;
        for (int i = 0; i < 4; ++i) if ((mode - 1) >> i & 1) want |= (i & 2 ? p : ~p) & (i & 1 ? d : ~d);
        pixels[0] = BLUE;
        SetROP2(dc, mode);
        MoveToEx(dc, 0, 0, NULL), LineTo(dc, 1, 0);
        CHECK(at(0, 0) == (want & 0xffffff));
    }
    SetROP2(dc, R2_COPYPEN);
    SelectObject(dc, GetStockObject(BLACK_PEN));

    /* Raster operations with a source and a pattern. */
    HDC other = CreateCompatibleDC(dc);
    HBITMAP picture = CreateCompatibleBitmap(dc, 4, 4), mask = CreateBitmap(4, 4, 1, 1, NULL);
    SelectObject(other, picture);
    SetPixel(other, 0, 0, RGB(255, 0, 0)), SetPixel(other, 1, 0, RGB(0, 255, 0));
    clear();
    SelectObject(dc, blue);
    CHECK(BitBlt(dc, 0, 0, 2, 1, other, 0, 0, MERGECOPY) && at(0, 0) == 0 && at(1, 0) == 0);
    CHECK(BitBlt(dc, 0, 0, 2, 1, other, 0, 0, PATPAINT) && at(0, 0) == (BLUE | 0x00ffff) && at(1, 0) == (BLUE | 0xff00ff));
    CHECK(BitBlt(dc, 4, 4, 2, 2, NULL, 0, 0, PATCOPY) && at(4, 4) == BLUE && at(5, 5) == BLUE);
    pixels[0] = 0xffff00;
    CHECK(BitBlt(dc, 0, 0, 1, 1, other, 0, 0, SRCERASE) && at(0, 0) == 0x000000);
    /* The mask chooses between two of them. */
    HDC mono = CreateCompatibleDC(NULL);
    SelectObject(mono, mask);
    PatBlt(mono, 0, 0, 4, 4, BLACKNESS);
    SetPixel(mono, 1, 0, RGB(255, 255, 255));
    PatBlt(other, 0, 0, 4, 4, WHITENESS);
    clear();
    PatBlt(dc, 0, 0, 4, 4, PATCOPY);
    CHECK(MaskBlt(dc, 0, 0, 4, 4, other, 0, 0, mask, 0, 0, MAKEROP4(SRCCOPY, 0x00AA0029)) && at(1, 0) == WHITE && at(0, 0) == BLUE && at(2, 0) == BLUE);
    CHECK(!MaskBlt(dc, 0, 0, 4, 4, other, 0, 0, picture, 0, 0, SRCCOPY));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    DeleteDC(other), DeleteDC(mono), DeleteObject(picture), DeleteObject(mask), DeleteObject(red), DeleteObject(blue);
}

static void clips(void)
{
    RECT box, part = {0, 0, 4, 4};
    HRGN round = CreateEllipticRgn(0, 0, 13, 13), copy = CreateRectRgn(0, 0, 1, 1), sharp = CreatePolygonRgn((const POINT[]){{0, 0}, {8, 0}, {0, 8}}, 3, ALTERNATE);
    CHECK(GetRgnBox(round, &box) == COMPLEXREGION && box.right == 12 && box.bottom == 12 && PtInRegion(round, 6, 6) && !PtInRegion(round, 0, 0));
    CHECK(PtInRegion(sharp, 0, 0) && PtInRegion(sharp, 1, 6) && !PtInRegion(sharp, 6, 6) && RectInRegion(sharp, &part));
    CHECK(CombineRgn(copy, round, NULL, RGN_COPY) == COMPLEXREGION && EqualRgn(copy, round) && OffsetRgn(copy, 3, 2) == COMPLEXREGION && !EqualRgn(copy, round));
    CHECK(GetRgnBox(copy, &box) && box.left == 3 && box.top == 2);
    BYTE room[4096];
    DWORD size = GetRegionData(round, sizeof room, (RGNDATA *)room);
    HRGN again = ExtCreateRegion(NULL, size, (const RGNDATA *)room);
    CHECK(size && again && EqualRgn(again, round) && !ExtCreateRegion(NULL, 40, (const RGNDATA *)room));

    CHECK(GetClipBox(dc, &box) == SIMPLEREGION && box.right == SIZE_X && box.bottom == SIZE_Y && GetClipRgn(dc, copy) == 0);
    /* A hole in the clip area keeps what lies there, whatever draws. */
    CHECK(ExcludeClipRect(dc, 4, 4, 8, 8) == COMPLEXREGION && GetClipRgn(dc, copy) == 1);
    CHECK(RectVisible(dc, &part) && !RectVisible(dc, &(RECT){5, 5, 7, 7}) && RectVisible(dc, &(RECT){5, 5, 9, 9}) && PtVisible(dc, 0, 0) && !PtVisible(dc, 4, 4));
    clear();
    PatBlt(dc, 0, 0, SIZE_X, SIZE_Y, BLACKNESS);
    CHECK(count(WHITE) == 16 && at(4, 4) == WHITE && at(3, 4) == 0);
    HDC other = CreateCompatibleDC(dc);
    HBITMAP picture = CreateCompatibleBitmap(dc, 16, 16);
    SelectObject(other, picture);
    PatBlt(other, 0, 0, 16, 16, DSTINVERT);
    CHECK(GetPixel(other, 3, 3) == RGB(255, 255, 255));
    clear();
    PatBlt(other, 0, 0, 16, 16, BLACKNESS);
    CHECK(BitBlt(dc, 0, 0, 16, 16, other, 0, 0, SRCCOPY) && at(5, 5) == WHITE && at(8, 8) == 0 && count(WHITE) == 16 + 8 * 16);
    CHECK(StretchBlt(dc, 0, 0, SIZE_X, SIZE_Y, other, 0, 0, 2, 2, SRCCOPY) && count(WHITE) == 16);
    CHECK(SetPixel(dc, 5, 5, 0) == CLR_INVALID && GetPixel(dc, 5, 5) == CLR_INVALID);
    CHECK(IntersectClipRect(dc, 5, 5, 6, 6) == NULLREGION && GetClipBox(dc, &box) == NULLREGION && !box.right);
    SelectClipRgn(dc, NULL);
    CHECK(ExtSelectClipRgn(dc, round, RGN_AND) == COMPLEXREGION && ExtSelectClipRgn(dc, NULL, RGN_COPY) == SIMPLEREGION);
    clear();
    CHECK(FillRgn(dc, sharp, GetStockObject(BLACK_BRUSH)) && at(0, 0) == 0 && at(7, 0) == 0 && at(7, 7) == WHITE);
    CHECK(InvertRgn(dc, sharp) && count(WHITE) == SIZE_X * SIZE_Y);
    CHECK(SetRectRgn(copy, 1, 1, 7, 7) && FrameRgn(dc, copy, GetStockObject(BLACK_BRUSH), 1, 1) && count(0) == 20 && at(2, 2) == WHITE);
    DeleteDC(other), DeleteObject(picture), DeleteObject(round), DeleteObject(copy), DeleteObject(again), DeleteObject(sharp);
}

/* The page's origin moves pictures, points, shapes and clip boxes alike. */
static void origins(void)
{
    HDC other = CreateCompatibleDC(dc);
    HBITMAP picture = CreateCompatibleBitmap(dc, 4, 4);
    RECT box;
    POINT before;
    SelectObject(other, picture);
    PatBlt(other, 0, 0, 4, 4, BLACKNESS);
    clear();
    CHECK(SetViewportOrgEx(dc, 10, 5, &before) && !before.x);
    CHECK(BitBlt(dc, 0, 0, 2, 2, other, 0, 0, SRCCOPY) && at(10, 5) == 0 && at(11, 6) == 0 && at(0, 0) == WHITE && count(0) == 4);
    SetPixel(dc, 3, 0, RGB(255, 0, 0));
    CHECK(at(13, 5) == RED && GetPixel(dc, 3, 0) == RGB(255, 0, 0));
    CHECK(GetClipBox(dc, &box) && box.left == -10 && box.top == -5 && box.right == SIZE_X - 10);
    CHECK(SetWindowOrgEx(dc, 1, 1, NULL) && StretchBlt(dc, 1, 1, 1, 1, other, 0, 0, 4, 4, SRCCOPY));
    before = (POINT){10, 5};
    CHECK(DPtoLP(dc, &before, 1) && before.x == 1 && before.y == 1 && LPtoDP(dc, &before, 1) && before.x == 10 && before.y == 5);
    CHECK(OffsetViewportOrgEx(dc, 1, 1, &before) && before.x == 10 && GetViewportOrgEx(dc, &before) && before.x == 11);
    SetWindowOrgEx(dc, 0, 0, NULL), SetViewportOrgEx(dc, 0, 0, NULL);
    DeleteDC(other), DeleteObject(picture);
}

static void bits(void)
{
    static const BYTE rows[] = {0xf0, 0, 0x81, 0};
    BYTE back[8] = {0};
    BITMAP about;
    HBITMAP mono = CreateBitmap(8, 2, 1, 1, rows), deep = CreateBitmap(2, 1, 1, 16, (const WORD[]){0xf800, 0x001f});
    CHECK(mono && GetBitmapBits(mono, 0, NULL) == 4 && GetBitmapBits(mono, sizeof back, back) == 4 && !memcmp(back, rows, 4));
    HDC other = CreateCompatibleDC(NULL);
    HGDIOBJ old = SelectObject(other, mono);
    CHECK(GetPixel(other, 0, 0) == RGB(255, 255, 255) && GetPixel(other, 4, 0) == 0 && GetPixel(other, 7, 1) == RGB(255, 255, 255));
    SelectObject(other, deep);
    CHECK(GetPixel(other, 0, 0) == RGB(255, 0, 0) && GetPixel(other, 1, 0) == RGB(0, 0, 255) && GetObjectA(deep, sizeof about, &about) && about.bmBitsPixel == 16);
    SelectObject(other, old);
    /* Reading a table of colors, and filling out from a point. */
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), 4, 4, 1, 1, BI_RGB, 0, 0, 0, 2, 0}, {{1, 2, 3, 0}}};
    BYTE room[sizeof info + sizeof(RGBQUAD)] = {0};
    RGBQUAD colors[4] = {{0}};
    memcpy(room, &info, sizeof info);
    void *unused;
    HBITMAP two = CreateDIBSection(NULL, (const BITMAPINFO *)room, DIB_RGB_COLORS, &unused, NULL, 0);
    SelectObject(other, two);
    CHECK(GetDIBColorTable(other, 0, 4, colors) == 2 && colors[0].rgbRed == 3 && colors[0].rgbBlue == 1);
    DeleteDC(other), DeleteObject(mono), DeleteObject(deep), DeleteObject(two);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    clear();
    Rectangle(dc, 2, 2, 8, 8);
    SelectObject(dc, red);
    CHECK(FloodFill(dc, 4, 4, 0) && count(RED) == 16 && at(1, 1) == WHITE && ExtFloodFill(dc, 0, 0, RGB(255, 255, 255), FLOODFILLSURFACE) && !count(WHITE));
    CHECK(!FloodFill(dc, 2, 2, 0));
    /* Round a hole, which stays as it is, and up to the edge of a clip area that is no rectangle. */
    SelectObject(dc, GetStockObject(WHITE_BRUSH)), clear();
    Rectangle(dc, 0, 0, 12, 12), Rectangle(dc, 4, 4, 8, 8);
    SelectObject(dc, red);
    CHECK(FloodFill(dc, 1, 1, 0) && count(RED) == 100 - 16 && at(5, 5) == WHITE && at(4, 4) == 0 && at(12, 5) == WHITE && at(10, 10) == RED);
    clear();
    HRGN left = CreateRectRgn(0, 0, 4, SIZE_Y), right = CreateRectRgn(8, 0, 12, 4), both = CreateRectRgn(0, 0, 1, 1);
    CHECK(CombineRgn(both, left, right, RGN_OR) == COMPLEXREGION && SelectClipRgn(dc, both) == COMPLEXREGION);
    CHECK(ExtFloodFill(dc, 1, 1, RGB(255, 255, 255), FLOODFILLSURFACE) && count(RED) == 4 * SIZE_Y && at(9, 1) == WHITE); /* the other half is not reached */
    CHECK(!ExtFloodFill(dc, 5, 1, RGB(255, 255, 255), FLOODFILLSURFACE));
    SelectClipRgn(dc, NULL), DeleteObject(left), DeleteObject(right), DeleteObject(both);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    DeleteObject(red);
}

/* The three modes, that SaveDC keeps, and the small calls. */
static void modes(void)
{
    CHECK(GetROP2(dc) == R2_COPYPEN && GetPolyFillMode(dc) == ALTERNATE && GetStretchBltMode(dc) == BLACKONWHITE);
    int saved = SaveDC(dc);
    CHECK(saved && SetROP2(dc, R2_NOT) == R2_COPYPEN && SetPolyFillMode(dc, WINDING) == ALTERNATE && SetStretchBltMode(dc, COLORONCOLOR) == BLACKONWHITE);
    CHECK(GetROP2(dc) == R2_NOT && GetPolyFillMode(dc) == WINDING && GetStretchBltMode(dc) == COLORONCOLOR);
    CHECK(!SetPolyFillMode(dc, 3) && !SetStretchBltMode(dc, 0) && GetPolyFillMode(dc) == WINDING && GetStretchBltMode(dc) == COLORONCOLOR);
    CHECK(RestoreDC(dc, saved) && GetROP2(dc) == R2_COPYPEN && GetPolyFillMode(dc) == ALTERNATE && GetStretchBltMode(dc) == BLACKONWHITE);
    clear();
    CHECK(SetPixelV(dc, 3, 3, RGB(255, 0, 0)) && at(3, 3) == RED && !SetPixelV(dc, SIZE_X, 0, 0));
    CHECK(InvertRect(dc, &(RECT){3, 3, 5, 5}) && at(3, 3) == 0x00ffff && at(4, 4) == 0 && at(5, 5) == WHITE && count(WHITE) == SIZE_X * SIZE_Y - 4);
    CHECK(InvertRect(dc, &(RECT){3, 3, 5, 5}) && at(3, 3) == RED && at(4, 4) == WHITE);
}

int main(void)
{
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), SIZE_X, -SIZE_Y, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    dc = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0));
    modes();
    shapes();
    brushes();
    operations();
    clips();
    origins();
    bits();
    if (!failures) puts("Shapes, brushes, clips and raster operations passed.");
    return failures;
}
