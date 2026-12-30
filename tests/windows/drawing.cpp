// A 32-bit Windows program that draws with GDI in memory and reads the pixels back: shapes, ways to mix colours, clip areas, colour tables,
// icons, image lists and what GDI tells of its objects. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Point { int x, y; };
struct Size { int width, height; };
struct Rect { int left, top, right, bottom; };
struct Info { u32 size; int width, height; u16 planes, bits; u32 packing, bytes; int across, down; u32 used, important, colours[4]; };
struct Bitmap { int type, width, height, stride; u16 planes, bits; void *pixels; };
struct Section { Bitmap bitmap; Info info; u32 rest; };
struct Brush { u32 style, colour, hatch; };
struct Pen { u32 style; Point width; u32 colour; };
struct Icon { int is_icon; u32 x, y; HANDLE mask, colour; };
struct Image { HANDLE picture, mask; int unused[2]; Rect place; };
struct Region { u32 size, type, count, bytes; Rect bounds, parts[4]; };
static_assert(sizeof(Bitmap) == 24 && sizeof(Icon) == 20 && sizeof(Image) == 32 && sizeof(Pen) == 16, "as on Windows");

API HANDLE __stdcall CreateCompatibleDC(HANDLE);
API int __stdcall DeleteDC(HANDLE);
API HANDLE __stdcall CreateDIBSection(HANDLE, const Info *, u32, void **, HANDLE, u32);
API HANDLE __stdcall CreateBitmap(int, int, u32, u32, const void *);
API HANDLE __stdcall SelectObject(HANDLE, HANDLE);
API int __stdcall DeleteObject(HANDLE);
API HANDLE __stdcall GetStockObject(int);
API int __stdcall GetObjectA(HANDLE, int, void *);
API u32 __stdcall GetPixel(HANDLE, int, int);
API u32 __stdcall SetPixel(HANDLE, int, int, u32);
API int __stdcall PatBlt(HANDLE, int, int, int, int, u32);
API int __stdcall BitBlt(HANDLE, int, int, int, int, HANDLE, int, int, u32);
API int __stdcall MaskBlt(HANDLE, int, int, int, int, HANDLE, int, int, HANDLE, int, int, u32);
API HANDLE __stdcall CreateSolidBrush(u32);
API HANDLE __stdcall CreateHatchBrush(int, u32);
API HANDLE __stdcall CreateBrushIndirect(const Brush *);
API HANDLE __stdcall CreatePatternBrush(HANDLE);
API HANDLE __stdcall CreatePen(int, int, u32);
API HANDLE __stdcall CreatePenIndirect(const Pen *);
API int __stdcall Ellipse(HANDLE, int, int, int, int);
API int __stdcall Rectangle(HANDLE, int, int, int, int);
API int __stdcall RoundRect(HANDLE, int, int, int, int, int, int);
API int __stdcall Pie(HANDLE, int, int, int, int, int, int, int, int);
API int __stdcall Arc(HANDLE, int, int, int, int, int, int, int, int);
API int __stdcall Polygon(HANDLE, const Point *, int);
API int __stdcall Polyline(HANDLE, const Point *, int);
API int __stdcall PolyPolygon(HANDLE, const Point *, const int *, int);
API int __stdcall PolyBezier(HANDLE, const Point *, u32);
API int __stdcall SetROP2(HANDLE, int);
API int __stdcall SetBrushOrgEx(HANDLE, int, int, Point *);
API int __stdcall SetWindowOrgEx(HANDLE, int, int, Point *);
API int __stdcall GetWindowOrgEx(HANDLE, Point *);
API int __stdcall SetViewportOrgEx(HANDLE, int, int, Point *);
API int __stdcall MoveToEx(HANDLE, int, int, Point *);
API int __stdcall LineTo(HANDLE, int, int);
API int __stdcall GetCurrentPositionEx(HANDLE, Point *);
API int __stdcall ExcludeClipRect(HANDLE, int, int, int, int);
API int __stdcall IntersectClipRect(HANDLE, int, int, int, int);
API int __stdcall GetClipBox(HANDLE, Rect *);
API int __stdcall RectVisible(HANDLE, const Rect *);
API int __stdcall PtVisible(HANDLE, int, int);
API int __stdcall SelectClipRgn(HANDLE, HANDLE);
API int __stdcall ExtSelectClipRgn(HANDLE, HANDLE, int);
API HANDLE __stdcall CreateRectRgn(int, int, int, int);
API int __stdcall CombineRgn(HANDLE, HANDLE, HANDLE, int);
API int __stdcall OffsetRgn(HANDLE, int, int);
API int __stdcall EqualRgn(HANDLE, HANDLE);
API int __stdcall PtInRegion(HANDLE, int, int);
API u32 __stdcall GetRegionData(HANDLE, u32, Region *);
API HANDLE __stdcall ExtCreateRegion(const void *, u32, const Region *);
API u32 __stdcall GetDIBColorTable(HANDLE, u32, u32, u32 *);
API u32 __stdcall SetDIBColorTable(HANDLE, u32, u32, const u32 *);
API long __stdcall GetBitmapBits(HANDLE, long, void *);
API int __stdcall SetBkColor(HANDLE, u32);
API int __stdcall SetBkMode(HANDLE, int);
API int __stdcall SetTextColor(HANDLE, u32);
API int __stdcall GetCharABCWidthsA(HANDLE, u32, u32, int *);
API int __stdcall GetCharWidth32A(HANDLE, u32, u32, int *);
API int __stdcall GetTextExtentPointA(HANDLE, const char *, int, Size *);
API HANDLE __stdcall CreateIcon(HANDLE, int, int, u8, u8, const u8 *, const u8 *);
API HANDLE __stdcall CreateIconIndirect(const Icon *);
API int __stdcall GetIconInfo(HANDLE, Icon *);
API int __stdcall DrawIconEx(HANDLE, int, int, HANDLE, int, int, u32, HANDLE, u32);
API int __stdcall DestroyIcon(HANDLE);
API int __stdcall DrawEdge(HANDLE, Rect *, u32, u32);
API int __stdcall DrawFocusRect(HANDLE, const Rect *);
API int __stdcall FillRect(HANDLE, const Rect *, HANDLE);
API HANDLE __stdcall ImageList_Create(int, int, u32, int, int);
API int __stdcall ImageList_Destroy(HANDLE);
API int __stdcall ImageList_Add(HANDLE, HANDLE, HANDLE);
API int __stdcall ImageList_AddMasked(HANDLE, HANDLE, u32);
API int __stdcall ImageList_ReplaceIcon(HANDLE, int, HANDLE);
API int __stdcall ImageList_GetImageCount(HANDLE);
API int __stdcall ImageList_GetIconSize(HANDLE, int *, int *);
API int __stdcall ImageList_GetImageInfo(HANDLE, int, Image *);
API int __stdcall ImageList_Draw(HANDLE, int, HANDLE, int, int, u32);
API int __stdcall ImageList_Remove(HANDLE, int);
API u32 __stdcall ImageList_SetBkColor(HANDLE, u32);
API int __stdcall ImageList_Write(HANDLE, void *);
API HANDLE __stdcall ImageList_Read(void *);
API void __stdcall InitCommonControls();
API long __stdcall CreateStreamOnHGlobal(HANDLE, int, void **);

enum : u32 { BLACK = 0, WHITE = 0xffffff, RED = 0xff, GREEN = 0xff00, BLUE = 0xff0000, COPY = 0x00cc0020, PAT_COPY = 0x00f00021 };
static HANDLE dc;
static u32 *bits; // 40 by 40, its first row at the top
static HANDLE select_new(HANDLE object) { return SelectObject(dc, object); }
static void clear() { PatBlt(dc, 0, 0, 40, 40, 0x00ff0062 /* WHITENESS */); }
static u32 at(int x, int y) { return GetPixel(dc, x, y); }
static int count(u32 colour)
{
    int found = 0;
    for (int i = 0; i < 1600; ++i) found += (bits[i] & 0xffffff) == ((colour & 0xff) << 16 | (colour & 0xff00) | colour >> 16);
    return found;
}

static void shapes()
{
    HANDLE red = CreateSolidBrush(RED), none = GetStockObject(8 /* NULL_PEN */), old_pen = select_new(none), old_brush = select_new(red);
    Ellipse(dc, 5, 5, 35, 35);
    int area = count(RED);
    say("an ellipse", at(20, 20) == RED && at(6, 6) == WHITE && at(20, 6) == RED && area > 600 && area < 720);
    clear();
    const Point corners[] = {{5, 5}, {35, 5}, {5, 35}};
    Polygon(dc, corners, 3);
    say("a polygon", at(10, 10) == RED && at(30, 30) == WHITE && at(28, 6) == RED);
    clear();
    const Point frame[] = {{2, 2}, {38, 2}, {38, 38}, {2, 38}, {12, 12}, {28, 12}, {28, 28}, {12, 28}};
    const int counts[] = {4, 4};
    PolyPolygon(dc, frame, counts, 2);
    say("a hole in one", at(5, 5) == RED && at(20, 20) == WHITE);
    clear();
    Pie(dc, 0, 0, 40, 40, 40, 20, 20, 0); // from the right to the top, against the clock
    say("a quarter", at(28, 12) == RED && at(12, 12) == WHITE && at(12, 28) == WHITE && at(28, 28) == WHITE);
    clear();
    RoundRect(dc, 0, 0, 40, 40, 20, 20);
    say("round corners", at(20, 1) == RED && at(0, 0) == WHITE && at(1, 20) == RED);
    clear();
    select_new(old_pen), select_new(GetStockObject(5 /* NULL_BRUSH */));
    HANDLE blue = CreatePen(0, 1, BLUE);
    select_new(blue);
    Rectangle(dc, 4, 4, 14, 14);
    say("only its edge", at(4, 4) == BLUE && at(13, 13) == BLUE && at(8, 8) == WHITE && at(14, 14) == WHITE);
    clear();
    const Point path[] = {{0, 0}, {10, 0}, {10, 10}};
    Polyline(dc, path, 3);
    say("lines without the last point", at(5, 0) == BLUE && at(10, 5) == BLUE && at(10, 9) == BLUE && at(10, 10) == WHITE);
    Point now = {};
    MoveToEx(dc, 20, 20, nullptr), LineTo(dc, 30, 20);
    say("where the pen is", GetCurrentPositionEx(dc, &now) && now.x == 30 && now.y == 20 && at(29, 20) == BLUE && at(30, 20) == WHITE);
    clear();
    Arc(dc, 0, 0, 40, 40, 40, 20, 0, 20);
    say("half a circle", at(20, 0) == BLUE && at(20, 39) == WHITE && at(20, 20) == WHITE);
    clear();
    const Point curve[] = {{0, 20}, {10, 0}, {30, 0}, {39, 20}};
    PolyBezier(dc, curve, 4);
    say("a curve", at(0, 20) == BLUE && at(20, 20) == WHITE && (at(20, 5) == BLUE || at(19, 5) == BLUE || at(20, 4) == BLUE));
    select_new(old_pen), select_new(old_brush), DeleteObject(blue), DeleteObject(red);
}

static void mixing()
{
    clear();
    int before = SetROP2(dc, 7 /* R2_XORPEN */);
    HANDLE pen = CreatePen(0, 1, WHITE), old = select_new(pen);
    MoveToEx(dc, 0, 3, nullptr), LineTo(dc, 10, 3);
    bool black = at(5, 3) == BLACK;
    MoveToEx(dc, 0, 3, nullptr), LineTo(dc, 10, 3);
    say("a line that takes itself away", before == 13 && black && at(5, 3) == WHITE && SetROP2(dc, before) == 7);
    select_new(old), DeleteObject(pen);

    const u8 stripes[] = {0xaa, 0, 0xaa, 0, 0xaa, 0, 0xaa, 0, 0xaa, 0, 0xaa, 0, 0xaa, 0, 0xaa, 0};
    HANDLE pattern = CreateBitmap(8, 8, 1, 1, stripes), brush = CreatePatternBrush(pattern), first = select_new(brush);
    SetTextColor(dc, RED), SetBkColor(dc, GREEN);
    PatBlt(dc, 0, 0, 8, 8, PAT_COPY);
    say("a pattern of two colours", at(0, 0) == GREEN && at(1, 0) == RED);
    Point origin = {9, 9};
    SetBrushOrgEx(dc, 1, 0, &origin), PatBlt(dc, 0, 0, 8, 8, PAT_COPY);
    say("which starts elsewhere", !origin.x && at(0, 0) == RED && at(1, 0) == GREEN && SetBrushOrgEx(dc, 0, 0, nullptr));
    select_new(first), DeleteObject(brush);
    HANDLE hatch = CreateHatchBrush(2, BLUE); // falling to the right
    select_new(hatch), SetBkMode(dc, 1 /* TRANSPARENT */), clear(), PatBlt(dc, 0, 0, 8, 8, PAT_COPY);
    int lines = count(BLUE);
    say("a hatch", lines == 8 && count(WHITE) == 1592);
    select_new(first), DeleteObject(hatch), SetBkMode(dc, 2);

    clear();
    HANDLE source = CreateCompatibleDC(nullptr), picture = CreateBitmap(8, 8, 1, 32, nullptr), was = SelectObject(source, picture);
    const Rect whole = {0, 0, 8, 8};
    HANDLE blue = CreateSolidBrush(BLUE);
    FillRect(source, &whole, blue);
    say("only where the mask is set", MaskBlt(dc, 0, 0, 8, 8, source, 0, 0, pattern, 0, 0, 0xaacc0020 /* copy, or leave as it is */) && at(0, 0) == BLUE && at(1, 0) == WHITE && at(2, 0) == BLUE);
    SelectObject(source, was), DeleteDC(source), DeleteObject(picture), DeleteObject(blue), DeleteObject(pattern);

    clear();
    Rect box = {2, 2, 12, 12};
    say("a raised edge", DrawEdge(dc, &box, 5 /* EDGE_RAISED */, 0xf) && at(11, 11) != WHITE && at(6, 6) == WHITE);
    clear();
    DrawFocusRect(dc, &box);
    int dots = count(WHITE);
    DrawFocusRect(dc, &box);
    say("a dotted one, drawn twice", dots < 1600 && dots > 1570 && count(WHITE) == 1600);
}

static void places()
{
    clear();
    Point old = {9, 9};
    SetWindowOrgEx(dc, 100, 100, &old), SetPixel(dc, 101, 102, RED);
    say("another origin", !old.x && GetWindowOrgEx(dc, &old) && old.x == 100 && SetWindowOrgEx(dc, 0, 0, nullptr) && at(1, 2) == RED);
    SetViewportOrgEx(dc, 10, 10, nullptr), SetPixel(dc, 1, 1, BLUE), SetViewportOrgEx(dc, 0, 0, nullptr);
    say("and one of the paper", at(11, 11) == BLUE);

    clear();
    HANDLE red = CreateSolidBrush(RED);
    Rect box, all = {0, 0, 40, 40}, inside = {11, 11, 14, 14};
    IntersectClipRect(dc, 5, 5, 30, 30), ExcludeClipRect(dc, 10, 10, 20, 20);
    FillRect(dc, &all, red);
    say("a clip area with a hole", count(RED) == 625 - 100 && at(5, 5) == RED && at(12, 12) == 0xffffffff && at(30, 30) == 0xffffffff);
    say("what can be seen of it", GetClipBox(dc, &box) == 3 && box.left == 5 && box.right == 30 && !RectVisible(dc, &inside) && RectVisible(dc, &all) && !PtVisible(dc, 12, 12) && PtVisible(dc, 6, 6));
    SelectClipRgn(dc, nullptr), DeleteObject(red);

    HANDLE a = CreateRectRgn(0, 0, 10, 10), b = CreateRectRgn(20, 0, 30, 10), c = CreateRectRgn(0, 0, 1, 1);
    say("two regions in one", CombineRgn(c, a, b, 2) == 3 && PtInRegion(c, 25, 5) && !PtInRegion(c, 15, 5));
    Region data = {};
    u32 size = GetRegionData(c, 0, nullptr);
    say("as rectangles", size == 64 && GetRegionData(c, size, &data) == size && data.count == 2 && data.bounds.right == 30 && data.parts[1].left == 20);
    HANDLE again = ExtCreateRegion(nullptr, size, &data);
    say("and from them", again && EqualRgn(again, c) && OffsetRgn(again, 1, 0) == 3 && !EqualRgn(again, c));
    say("a clip area from one", ExtSelectClipRgn(dc, c, 5) == 3 && PtVisible(dc, 5, 5) && !PtVisible(dc, 15, 5));
    SelectClipRgn(dc, nullptr);
    DeleteObject(a), DeleteObject(b), DeleteObject(c), DeleteObject(again);
}

static void objects()
{
    Info info = {40, 4, 2, 1, 8, 0, 0, 0, 0, 3, 0, {0x112233, 0xff0000, 0x00ff00, 0}};
    u8 *pixels = nullptr;
    HANDLE own = CreateCompatibleDC(nullptr), picture = CreateDIBSection(nullptr, &info, 0, reinterpret_cast<void **>(&pixels), nullptr, 0), was = SelectObject(own, picture);
    u32 table[3] = {}, blue = 0x0000ff;
    say("a colour table", GetDIBColorTable(own, 0, 3, table) == 3 && table[0] == 0x112233 && table[2] == 0x00ff00);
    pixels[4] = 1; // the top row: the first one in memory is at the bottom
    bool red = GetPixel(own, 0, 0) == RED;
    say("changed under a picture", red && SetDIBColorTable(own, 1, 1, &blue) == 1 && GetPixel(own, 0, 0) == BLUE);
    Section about = {};
    say("all about it", GetObjectA(picture, 84, &about) == 84 && about.bitmap.pixels == pixels && about.bitmap.stride == 4 && about.info.bits == 8 && about.info.height == 2);
    u8 copied[8] = {};
    say("its bytes", GetBitmapBits(picture, 8, copied) == 8 && (copied[0] == 1 || copied[4] == 1));
    SelectObject(own, was), DeleteDC(own), DeleteObject(picture);

    const Brush solid = {0, GREEN, 0};
    const Pen thick = {0, {3, 0}, RED};
    HANDLE brush = CreateBrushIndirect(&solid), pen = CreatePenIndirect(&thick);
    Brush brush_is = {9, 9, 9};
    Pen pen_is = {};
    say("a brush and a pen", GetObjectA(brush, 12, &brush_is) == 12 && brush_is.colour == GREEN && !brush_is.style && GetObjectA(pen, 16, &pen_is) == 16 && pen_is.width.x == 3 && pen_is.colour == RED);
    DeleteObject(brush), DeleteObject(pen);

    int parts[3] = {}, width = 0;
    Size size = {};
    GetCharABCWidthsA(dc, 'W', 'W', parts), GetCharWidth32A(dc, 'W', 'W', &width), GetTextExtentPointA(dc, "W", 1, &size);
    say("how wide a letter is", width > 4 && parts[0] + parts[1] + parts[2] == width && size.width == width && size.height > 8);
    // A char below zero, handed over as it is. The last one is also the last number there is, where a careless loop never ends.
    int plain[4] = {-1, -1, -1, 77}, below[4] = {-2, -2, -2, 77}, wide[2] = {-1, 77}, wide_below[2] = {-2, 77};
    const u32 letters[] = {0xe9, 0xff};
    for (const u32 letter : letters) {
        const u32 same = letter | 0xffffff00u;
        say("a letter from a char below zero", GetCharABCWidthsA(dc, letter, letter, plain) && GetCharABCWidthsA(dc, same, same, below) && plain[1] == below[1] && plain[0] == below[0] && plain[2] == below[2]
            && below[3] == 77 && GetCharWidth32A(dc, letter, letter, wide) && GetCharWidth32A(dc, same, same, wide_below) && wide[0] == wide_below[0] && wide_below[1] == 77);
    }
}

static void icons()
{
    clear();
    u8 mask[32], inside[32 * 8];
    for (int i = 0; i < 32; ++i) mask[i] = i % 2 ? 0xff : 0; // the right half is clear
    for (int i = 0; i < 256; ++i) inside[i] = 0;
    HANDLE dark = CreateIcon(nullptr, 16, 16, 1, 1, mask, inside);
    say("an icon of two colours", dark && DrawIconEx(dc, 0, 0, dark, 16, 16, 0, nullptr, 3) && at(2, 2) == BLACK && at(12, 2) == WHITE);
    Icon about = {};
    Bitmap picture = {};
    say("its parts", GetIconInfo(dark, &about) && about.is_icon == 1 && about.x == 8 && about.mask && GetObjectA(about.mask, 24, &picture) == 24 && picture.width == 16 && picture.height == 32 && !about.colour);

    u32 colours[256];
    for (int i = 0; i < 256; ++i) colours[i] = i % 16 < 8 ? 0xff0000 : 0; // red, as a DIB has it; black where it is clear
    Icon made = {1, 0, 0, CreateBitmap(16, 16, 1, 1, mask), CreateBitmap(16, 16, 1, 32, colours)};
    HANDLE red = CreateIconIndirect(&made);
    clear();
    say("one in colour", red && DrawIconEx(dc, 0, 0, red, 32, 32, 0, nullptr, 3) && at(4, 4) == RED && at(15, 31) == RED && at(20, 4) == WHITE);

    InitCommonControls();
    HANDLE list = ImageList_Create(16, 16, 0x21 /* 32 bits and masks */, 2, 2);
    clear();
    say("a list of images", list && ImageList_ReplaceIcon(list, -1, red) == 0 && ImageList_GetImageCount(list) == 1 && ImageList_Draw(list, 0, dc, 20, 20, 1) && at(21, 21) == RED && at(34, 21) == WHITE);
    say("one by the colour that is clear", ImageList_AddMasked(list, made.colour, RED) == 1 && ImageList_Draw(list, 1, dc, 0, 0, 1) && at(3, 3) == WHITE);
    int width = 0, height = 0;
    Image image = {};
    say("what it knows", ImageList_GetIconSize(list, &width, &height) && width == 16 && height == 16 && ImageList_GetImageInfo(list, 1, &image) && image.picture && image.mask && image.place.right - image.place.left == 16);
    void *stream = nullptr;
    CreateStreamOnHGlobal(nullptr, 1, &stream);
    auto seek = (*reinterpret_cast<long(__stdcall ***)(void *, u32, u32, u32, void *)>(stream))[5];
    HANDLE copy = ImageList_Write(list, stream) && !seek(stream, 0, 0, 0, nullptr) ? ImageList_Read(stream) : nullptr;
    clear();
    say("written and read", copy && ImageList_GetImageCount(copy) == 2 && ImageList_Draw(copy, 0, dc, 0, 0, 1) && at(1, 1) == RED && at(12, 1) == WHITE);
    (*reinterpret_cast<u32(__stdcall ***)(void *)>(stream))[2](stream);
    say("and all of it gone", ImageList_Remove(list, 0) && ImageList_GetImageCount(list) == 1 && ImageList_Destroy(list) && ImageList_Destroy(copy) && DestroyIcon(red) && DestroyIcon(dark));
}

API int __stdcall DrawTextA(HANDLE, const char *, int, Rect *, u32);
API int __stdcall DrawTextExW(HANDLE, wchar_t *, int, Rect *, u32, u32 *);
static void wide_text()
{
    enum : u32 { ONLY_MEASURE = 0x400, TABS = 0x40 };
    Rect plain = {}, wide = {}, moved = {};
    wchar_t text[] = L"Score 12";
    u32 settings[5] = {20, 8, 6, 0, 0}; // a left margin
    int height = DrawTextA(dc, "Score", 5, &plain, ONLY_MEASURE), same_height = DrawTextExW(dc, text, 5, &wide, ONLY_MEASURE, nullptr);
    say("wide text is as big as the plain", height > 0 && height == same_height && plain.right > 0 && plain.right == wide.right && plain.bottom == wide.bottom);
    DrawTextExW(dc, text, 5, &moved, ONLY_MEASURE | TABS, settings);
    say("with a margin", moved.right > wide.right && settings[4] == 5);
}

#define MSIMG_API(type) API type __stdcall
#include "blending.h"
static void blending()
{
    Info info = {40, 40, -40, 1, 32, 0, 0, 0, 0, 0, 0, {}};
    HANDLE other = CreateCompatibleDC(nullptr);
    u32 *here = nullptr;
    HANDLE picture = CreateDIBSection(nullptr, &info, 0, reinterpret_cast<void **>(&here), nullptr, 0), old = SelectObject(other, picture);
    check_blending(dc, bits, other, here);
    SelectObject(other, old), DeleteObject(picture), DeleteDC(other);
    u8 low[8] = {0x00, 0xf8, 0, 0, 0, 0, 0, 0}; // one red pixel of 16 bits, and one that is black
    Info small = {40, 2, -2, 1, 16, 3, 0, 0, 0, 0, 0, {0xf800, 0x07e0, 0x001f}};
    void *pixels = nullptr;
    HANDLE dc_16 = CreateCompatibleDC(nullptr), deep = CreateDIBSection(nullptr, &small, 0, &pixels, nullptr, 0), before = SelectObject(dc_16, deep);
    for (int i = 0; i < 8; ++i) static_cast<u8 *>(pixels)[i] = low[i];
    clear();
    say("a picture of 16 bits blends too, but has no alpha of its own", AlphaBlend(dc, 0, 0, 2, 2, dc_16, 0, 0, 2, 2, {0, 0, 255, 0}) && at(0, 0) == RED && at(1, 1) == BLACK && !AlphaBlend(dc, 0, 0, 2, 2, dc_16, 0, 0, 2, 2, {0, 0, 255, 1}));
    SelectObject(dc_16, before), DeleteObject(deep), DeleteDC(dc_16);
}

extern "C" void start()
{
    Info info = {40, 40, -40, 1, 32, 0, 0, 0, 0, 0, 0, {}};
    dc = CreateCompatibleDC(nullptr);
    HANDLE picture = CreateDIBSection(nullptr, &info, 0, reinterpret_cast<void **>(&bits), nullptr, 0);
    SelectObject(dc, picture), clear();
    shapes(), mixing(), places(), objects(), icons(), wide_text(), blending();
    ExitProcess(failures);
}
