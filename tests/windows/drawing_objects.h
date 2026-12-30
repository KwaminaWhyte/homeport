// ID3DXSprite, ID3DXLine and ID3DXFont, the same checks for the kit's own code, a 32-bit and a 64-bit program: they draw on a
// screen of 64 by 64 and read it back. Whoever includes this has what shader_constants.h asks for, and HANDLE and Rect.
#pragma once
#ifdef CONSTANTS_API
extern "C" {
CONSTANTS_API(int) D3DXCreateSprite(void *, void **);
CONSTANTS_API(int) D3DXCreateLine(void *, void **);
CONSTANTS_API(int) D3DXCreateFontA(void *, int, u32, u32, u32, int, u32, u32, u32, u32, const char *, void **);
CONSTANTS_API(int) D3DXCreateFontW(void *, int, u32, u32, u32, int, u32, u32, u32, u32, const wchar_t *, void **);
CONSTANTS_API(int) D3DXCreateFontIndirectA(void *, const void *, void **);
CONSTANTS_API(int) GetTextExtentPoint32A(HANDLE, const char *, int, void *);
}
#endif
namespace drawing_objects {
#define APART __attribute__((noinline)) // one large converted function takes the memory checks' compiler ten minutes

enum : u32 { BLACK = 0xff000000, WHITE = 0xffffffff, RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, LINEAR_FRAME = 0x144 };
enum : u32 { SAVE_NOTHING = 1, NO_STATES = 2, OBJECT_SPACE = 4, BILLBOARD = 8, BLEND = 16, BY_TEXTURE = 32, NEAR_FIRST = 64, FAR_FIRST = 128, NO_REFERENCE = 256 };
enum : u32 { TOP = 0, CENTER = 1, RIGHT = 2, VCENTER = 4, BOTTOM = 8, WRAP = 16, ONE_LINE = 32, TABS = 64, NO_CLIP = 256, MEASURE = 1024 };
struct Bits { int pitch; unsigned char *bits; };
struct Vector { float x, y, z; };
struct Flat { float x, y; };
struct Spot { int x, y; };
struct Matrix { float m[16]; };
static const Matrix SAME = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

static u32 screen[64 * 64];
static u32 at(int x, int y) { return screen[y * 64 + x] & 0xffffff; }
static bool is(int x, int y, u32 colour) { return at(x, y) == (colour & 0xffffff); }
static bool near_to(int x, int y, u32 colour, int steps)
{
    for (int shift = 0; shift < 24; shift += 8) {
        const int apart = (int)(at(x, y) >> shift & 255) - (int)(colour >> shift & 255);
        if (apart > steps || apart < -steps) return false;
    }
    return true;
}
static APART void read_screen(void *device)
{
    void *back = nullptr, *copy = nullptr;
    Bits locked = {};
    for (u32 &p : screen) p = 0xdead;
    call<18>(device, 0u, 0u, 0u, &back);
    call<36>(device, 64u, 64u, 22u, 2u, &copy, (void *)nullptr);
    if (back && copy && call<32>(device, back, copy) == 0 && call<13>(copy, &locked, (const Rect *)nullptr, 16u) == 0) {
        for (int i = 0; i < 64 * 64; ++i) screen[i] = ((const u32 *)(locked.bits + i / 64 * locked.pitch))[i % 64];
        call<14>(copy);
    }
    if (copy) call<2, u32>(copy);
    if (back) call<2, u32>(back);
}
static void begin(void *device) { call<43>(device, 0u, (const Rect *)nullptr, 1u, (u32)BLACK, 1.0f, 0u), call<41>(device); }
static void finish(void *device) { call<42>(device), read_screen(device); }

// The smallest box around everything that is not black.
struct Box { int left, top, right, bottom; };
static APART Box drawn_box()
{
    Box b = {64, 64, 0, 0};
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            if (!at(x, y)) continue;
            if (x < b.left) b.left = x;
            if (y < b.top) b.top = y;
            if (x >= b.right) b.right = x + 1;
            if (y >= b.bottom) b.bottom = y + 1;
        }
    }
    return b;
}
static bool nothing() { return drawn_box().right == 0; }
static bool same(const Box &a, const Box &b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

static APART void *picture_of(void *device, u32 a, u32 b, u32 c, u32 d) // 8 by 8, in four squares
{
    void *texture = nullptr;
    Bits locked = {};
    if (call<23>(device, 8u, 8u, 1u, 0u, 21u, 1u, &texture, (void *)nullptr) != 0 || !texture) return nullptr;
    call<19>(texture, 0u, &locked, (const Rect *)nullptr, 0u);
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) ((u32 *)(locked.bits + y * locked.pitch))[x] = y < 4 ? (x < 4 ? a : b) : x < 4 ? c : d;
    call<20>(texture, 0u);
    return texture;
}
static u32 references(void *object) { return call<1, u32>(object), call<2, u32>(object); }

static APART void check_sprite(void *device)
{
    void *sprite = nullptr, *owner = nullptr;
    say("a sprite", D3DXCreateSprite(device, &sprite) == 0 && sprite && D3DXCreateSprite(nullptr, &owner) < 0 && !owner);
    if (!sprite) return;
    say("its device", call<3>(sprite, &owner) == 0 && owner == device);
    if (owner) call<2, u32>(owner);
    void *four = picture_of(device, RED, GREEN, BLUE, WHITE), *grey = picture_of(device, 0x80ffffff, 0x80ffffff, 0, WHITE);
    const Vector place = {10, 12, 0}, none = {0, 0, 0};
    const auto draw = [&](void *texture, const Rect *from, const Vector *center, const Vector *position, u32 colour) { return call<9>(sprite, texture, from, center, position, colour); };
    say("no drawing before Begin", draw(four, nullptr, nullptr, &place, WHITE) < 0 && call<10>(sprite) < 0 && call<11>(sprite) < 0);

    u32 blend = 9, fvf = 0;
    void *texture = nullptr;
    call<57>(device, 27u, 0u), call<57>(device, 19u, 3u), call<89>(device, (u32)LINEAR_FRAME), call<65>(device, 0u, grey);
    begin(device);
    say("Begin and Draw", call<8>(sprite, 0u) == 0 && call<8>(sprite, 0u) < 0 && draw(four, nullptr, nullptr, &place, WHITE) == 0 && draw(nullptr, nullptr, nullptr, &place, WHITE) < 0);
    say("End", call<11>(sprite) == 0);
    finish(device);
    const Box box = drawn_box(), wanted = {10, 12, 18, 20};
    say("each pixel of the picture is one of the screen", same(box, wanted) && is(10, 12, RED) && is(13, 15, RED) && is(14, 12, GREEN) && is(17, 15, GREEN) && is(10, 16, BLUE) && is(13, 19, BLUE) && is(14, 16, WHITE)
        && is(17, 19, WHITE));
    call<58>(device, 19u, &blend), call<90>(device, &fvf), call<64>(device, 0u, &texture);
    say("the device is as before", blend == 3 && fvf == LINEAR_FRAME && texture == grey);
    if (texture) call<2, u32>(texture);
    call<65>(device, 0u, (void *)nullptr);

    begin(device), call<8>(sprite, (u32)BLEND);
    const Rect corner = {4, 0, 8, 8};
    const Vector middle = {2, 4, 0}, spot = {30, 30, 0};
    draw(four, &corner, &middle, &spot, 0xff80ff80), draw(grey, nullptr, nullptr, &none, 0xffff0000);
    call<11>(sprite), finish(device);
    say("a part of the picture, by its middle", is(28, 26, GREEN) && is(31, 29, GREEN) && near_to(28, 30, 0x80ff80, 1) && near_to(31, 33, 0x80ff80, 1) && is(27, 30, BLACK) && is(32, 30, BLACK) && is(30, 25, BLACK) && is(30, 34, BLACK));
    say("half clear, and nothing at all", near_to(1, 1, 0x800000, 1) && is(1, 5, BLACK) && is(5, 5, RED));

    Matrix twice = SAME, found = {};
    twice.m[0] = 2, twice.m[5] = 3, twice.m[12] = 20, twice.m[13] = 5;
    say("a transform", call<5>(sprite, &twice) == 0 && call<4>(sprite, &found) == 0 && found.m[0] == 2 && found.m[13] == 5 && call<5>(sprite, (void *)nullptr) < 0);
    const Vector inner = {3, 4, 0};
    begin(device), call<8>(sprite, 0u), draw(four, nullptr, nullptr, &inner, WHITE), call<11>(sprite), finish(device);
    const Box larger = {26, 17, 42, 41};
    say("it moves and stretches", same(drawn_box(), larger) && is(27, 18, RED) && is(40, 18, GREEN) && is(27, 39, BLUE));
    const Matrix quarter = {{0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 32, 32, 0, 1}};
    begin(device), call<5>(sprite, &quarter), call<8>(sprite, 0u), draw(four, nullptr, nullptr, nullptr, WHITE), call<11>(sprite), finish(device);
    const Box turned = {24, 32, 32, 40};
    say("it turns", same(drawn_box(), turned) && is(31, 32, RED) && is(31, 39, GREEN) && is(24, 32, BLUE) && is(24, 39, WHITE));
    call<5>(sprite, &SAME);

    void *red = picture_of(device, RED, RED, RED, RED), *green = picture_of(device, GREEN, GREEN, GREEN, GREEN);
    const Vector front = {8, 8, .2f}, behind = {8, 8, .8f};
    const u32 before = references(red);
    begin(device), call<8>(sprite, (u32)FAR_FIRST), draw(red, nullptr, nullptr, &front, WHITE), draw(green, nullptr, nullptr, &behind, WHITE);
    say("it keeps the picture until it is drawn", references(red) == before + 1 && call<10>(sprite) == 0 && references(red) <= before + 1);
    call<11>(sprite), finish(device);
    say("the farthest first", is(10, 10, RED) && references(red) == before);
    begin(device), call<8>(sprite, (u32)(NEAR_FIRST | NO_REFERENCE)), draw(red, nullptr, nullptr, &front, WHITE), draw(green, nullptr, nullptr, &behind, WHITE);
    say("without a reference when asked", references(red) == before);
    call<11>(sprite), finish(device);
    say("the nearest first", is(10, 10, GREEN));
    begin(device), call<8>(sprite, (u32)BY_TEXTURE);
    for (int i = 0; i < 8; ++i) {
        const Vector p = {(float)(i * 8), (float)(i * 8), 0};
        draw(i & 1 ? red : green, nullptr, nullptr, &p, WHITE);
    }
    call<11>(sprite), finish(device);
    say("sorted by picture", is(0, 0, GREEN) && is(9, 9, RED) && is(63, 63, RED) && is(50, 50, GREEN));

    // In the space of a scene: 1 unit is 1 pixel, y goes up, and 0 is in the middle.
    Matrix scene = SAME, side = {{0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 0, 1}};
    scene.m[0] = scene.m[5] = 1.0f / 32, scene.m[10] = 1.0f / 64, scene.m[14] = .5f, scene.m[12] = -1.0f / 64, scene.m[13] = 1.0f / 64;
    const Vector flat_middle = {4, 4, 0};
    call<44>(device, 256u, &SAME), call<44>(device, 2u, &SAME), call<44>(device, 3u, &scene);
    begin(device), call<8>(sprite, (u32)OBJECT_SPACE), draw(four, nullptr, &flat_middle, &none, WHITE), call<11>(sprite), finish(device);
    const Box center = {28, 28, 36, 36};
    say("in the space of a scene", same(drawn_box(), center) && is(29, 34, RED) && is(29, 29, BLUE) && is(34, 34, GREEN));
    call<44>(device, 2u, &side);
    begin(device), call<8>(sprite, (u32)OBJECT_SPACE), draw(four, nullptr, &flat_middle, &none, WHITE), call<11>(sprite), finish(device);
    say("seen from the side it is gone", nothing());
    call<7>(sprite, &SAME, &side);
    begin(device), call<8>(sprite, (u32)(OBJECT_SPACE | BILLBOARD)), draw(four, nullptr, &flat_middle, &none, WHITE), call<11>(sprite), finish(device);
    say("unless it faces the viewer", same(drawn_box(), center) && is(29, 34, RED) && is(34, 34, GREEN));
    call<44>(device, 2u, &SAME), call<44>(device, 3u, &SAME);

    call<57>(device, 19u, 3u), call<8>(sprite, (u32)(SAVE_NOTHING | BLEND)), call<11>(sprite), call<58>(device, 19u, &blend);
    say("the settings stay when asked", blend == 5);
    call<57>(device, 19u, 3u), call<8>(sprite, (u32)(NO_STATES | BLEND)), call<58>(device, 19u, &blend), call<11>(sprite);
    say("or are not touched", blend == 3);
    call<57>(device, 27u, 0u);
    say("a lost device", call<12>(sprite) == 0 && call<13>(sprite) == 0);
    void *const pictures[] = {four, grey, red, green};
    for (void *t : pictures) say("the picture ends", call<2, u32>(t) == 0);
    say("the sprite ends", call<2, u32>(sprite) == 0);
}

static APART void check_line(void *device)
{
    void *line = nullptr;
    say("a line", D3DXCreateLine(device, &line) == 0 && line);
    if (!line) return;
    say("its settings", call<12, float>(line) == 1.0f && call<11>(line, 4.5f) == 0 && call<12, float>(line) == 4.5f && call<11>(line, 0.0f) < 0 && call<10, float>(line) == 1.0f && call<9>(line, -1.0f) < 0
        && call<8, u32>(line) == ~0u && !call<14>(line) && !call<16>(line));
    call<11>(line, 1.0f);
    const auto picture = [&](const Flat *points, u32 count, u32 colour) { begin(device), call<4>(line), call<5>(line, points, count, colour), call<17>(line), finish(device); };
    const Flat corner[3] = {{10, 20}, {30, 20}, {30, 40}}, tall[2] = {{40, 10}, {40, 30}}, slope[2] = {{10, 10}, {50, 30}}, away[2] = {{-1e6f, 8}, {1e6f, 8}};
    picture(corner, 3, RED);
    int red = 0;
    for (int i = 0; i < 64 * 64; ++i) red += screen[i] << 8 == RED << 8;
    say("two pieces, one pixel wide", is(10, 20, RED) && is(29, 20, RED) && is(20, 19, BLACK) && is(20, 21, BLACK) && is(9, 20, BLACK) && is(30, 20, RED) && is(30, 39, RED) && is(29, 30, BLACK) && is(31, 30, BLACK) && red == 40);
    call<11>(line, 6.0f), picture(tall, 2, 0x8000ff00);
    const Box wide = {37, 10, 43, 30};
    say("six wide, half clear", same(drawn_box(), wide) && near_to(40, 20, 0x008000, 1));
    begin(device), call<5>(line, tall, 2u, (u32)WHITE), finish(device);
    say("without Begin and End", same(drawn_box(), wide) && is(40, 20, WHITE) && call<17>(line) < 0);

    call<11>(line, 1.0f), call<7>(line, 0x0000f00fu), picture(away, 2, WHITE);
    call<7>(line, 0x0000f00fu);
    const Flat flat[2] = {{0, 8}, {64, 8}};
    picture(flat, 2, WHITE);
    bool right = call<8, u32>(line) == 0xf00f;
    for (int x = 0; x < 64; ++x) right &= is(x, 8, 0xf00fu >> x % 32 & 1 ? WHITE : BLACK);
    say("a pattern, the lowest bit first", right);
    call<9>(line, 2.0f), picture(flat, 2, WHITE), right = true;
    for (int x = 0; x < 64; ++x) right &= is(x, 8, 0xf00fu >> x / 2 % 32 & 1 ? WHITE : BLACK);
    say("a pattern twice as long", right);
    const Flat pieces[3] = {{0, 8}, {3, 8}, {64, 8}};
    picture(pieces, 3, WHITE), right = true;
    for (int x = 0; x < 64; ++x) right &= is(x, 8, 0xf00fu >> x / 2 % 32 & 1 ? WHITE : BLACK);
    say("it goes on in the next piece", right);
    call<9>(line, 1.0f), call<7>(line, ~0u);

    call<11>(line, 3.0f), call<13>(line, 1), picture(slope, 2, WHITE);
    int soft = 0;
    for (int i = 0; i < 64 * 64; ++i) soft += (screen[i] & 255) > 0 && (screen[i] & 255) < 255;
    say("soft edges", call<14>(line) && is(30, 20, WHITE) && soft > 40);
    call<13>(line, 0), call<15>(line, 1), picture(slope, 2, WHITE);
    right = call<16>(line) != 0;
    for (int x = 12; x < 48; ++x) {
        int high = 0;
        for (int y = 0; y < 64; ++y) high += is(x, y, WHITE);
        right &= high == 3;
    }
    say("the width that OpenGL gives", right);
    call<15>(line, 0), call<11>(line, 1.0f);

    const Vector scene[2] = {{-.5f, .25f, .5f}, {.5f, .25f, .5f}}, behind[2] = {{0, 0, -1}, {0, 0, 1}};
    begin(device), call<6>(line, scene, 2u, &SAME, (u32)BLUE), finish(device);
    say("in the space of a scene", is(16, 24, BLUE) && is(47, 24, BLUE) && is(15, 24, BLACK) && is(48, 24, BLACK) && is(30, 23, BLACK) && is(30, 25, BLACK));
    const Matrix deep = {{1, 0, 0, 0, 0, 1, 0, 0, .5f, 0, 1, 1, 0, 0, 0, 1}}; // it goes aside with its depth, and through the viewer
    begin(device), call<6>(line, behind, 2u, &deep, (u32)BLUE), finish(device);
    const Box ahead = drawn_box();
    say("only what lies before the viewer", ahead.left == 32 && ahead.right == 40 && ahead.top == 32 && ahead.bottom == 33);
    say("what is no line", call<5>(line, (const Flat *)nullptr, 2u, (u32)RED) < 0 && call<6>(line, scene, 2u, (const Matrix *)nullptr, (u32)RED) < 0 && call<5>(line, tall, 1u, (u32)RED) == 0);
    say("a lost device", call<18>(line) == 0 && call<19>(line) == 0);
    say("the line ends", call<2, u32>(line) == 0);
}

struct Description { int height; u32 width, weight, mips; int italic; unsigned char set, precision, quality, pitch; char face[32]; };
static APART void check_font(void *device)
{
    void *font = nullptr, *sprite = nullptr, *bold = nullptr;
    say("a font", D3DXCreateFontA(device, 16, 0, 400, 1, 0, 1, 0, 0, 0, "Arial", &font) == 0 && font);
    if (!font) return;
    Description d = {}, given = {-20, 0, 700, 1, 0, 1, 0, 4, 0, "Arial"};
    u16 wide[44] = {};
    say("its description", call<4>(font, &d) == 0 && d.height == 16 && d.weight == 400 && d.mips == 1 && d.face[0] == 'A' && d.face[4] == 'l' && !d.face[5] && call<5>(font, wide) == 0
        && wide[12] == 'A' && wide[16] == 'l' && !wide[17]);
    int metrics[14] = {}, wide_metrics[15] = {};
    say("its measures", call<6>(font, metrics) && metrics[0] == 16 && metrics[1] > 8 && metrics[1] + metrics[2] == 16 && call<7>(font, wide_metrics) && wide_metrics[0] == 16 && wide_metrics[5] == metrics[5]);
    HANDLE dc = call<8, HANDLE>(font);
    Spot size = {};
    Rect r = {5, 7, 6, 8};
    const u32 white = WHITE;
    const auto text = [&](const char *what, Rect where, u32 format, u32 colour = WHITE) {
        begin(device);
        const int high = call<14>(font, (void *)nullptr, what, -1, &where, format, colour);
        finish(device);
        return high;
    };
    say("its device context", dc && GetTextExtentPoint32A(dc, "Hello", 5, &size) && size.y == 16);
    say("the room for a text", call<14>(font, (void *)nullptr, "Hello", -1, &r, (u32)MEASURE, white) == 16 && r.left == 5 && r.top == 7 && r.right == 5 + size.x && r.bottom == 23);
    const int width = r.right - r.left;
    say("for three lines", call<14>(font, (void *)nullptr, "Hello\r\nyou\n!", -1, &r, (u32)MEASURE, white) == 48 && r.right == 5 + size.x && r.bottom == 7 + 48);
    say("for a part of it", call<14>(font, (void *)nullptr, "Hello you", 5, &r, (u32)MEASURE, white) == 16 && r.right == 5 + size.x);
    say("in wide letters", call<15>(font, (void *)nullptr, L"Hello", -1, &r, (u32)MEASURE, white) == 16 && r.right == 5 + size.x);
    r = {0, 0, size.x + 2, 8};
    say("broken between words", call<14>(font, (void *)nullptr, "Hello Hello  Hello", -1, &r, (u32)(MEASURE | WRAP), white) == 48 && r.right == size.x && r.bottom == 48);

    const Rect all = {2, 3, 62, 61};
    say("text is drawn", text("Hello", all, TOP) == 16);
    const Box first = drawn_box();
    say("in its place", first.left >= 2 && first.left <= 5 && first.top >= 3 && first.top < 10 && first.right <= 2 + width + 1 && first.right > width - 4 && first.bottom <= 19 && first.bottom > 12);
    int full = 0, other = 0;
    text("HHH", all, TOP, RED);
    for (int i = 0; i < 64 * 64; ++i) full += (screen[i] & 0xffffff) == 0xff0000, other += (screen[i] & 0xffff) != 0;
    say("in its colour", full > 10 && !other);
    text("Hello", all, RIGHT);
    Box b = drawn_box();
    say("at the right", b.right - first.right == 60 - width && b.top == first.top);
    text("Hello", all, CENTER);
    b = drawn_box();
    say("in the middle", b.left - first.left == (60 - width) / 2);
    say("at the bottom", text("Hello", all, BOTTOM | ONE_LINE) == 58 && (b = drawn_box()).top - first.top == 58 - 16);
    say("halfway down", text("Hello", all, VCENTER | ONE_LINE) == 21 + 16 && (b = drawn_box()).top - first.top == 21);
    text("Hello\nHello", all, TOP);
    b = drawn_box();
    say("on two lines", b.top == first.top && b.bottom == first.bottom + 16);
    Rect narrow = {2, 3, 12, 9};
    text("Hello", narrow, TOP);
    b = drawn_box();
    say("cut off at the edges", b.left == first.left && b.right == 12 && b.bottom == 9 && b.top >= first.top && b.top <= first.top + 2);
    text("Hello", narrow, NO_CLIP);
    say("or not", same(drawn_box(), first));
    Spot one = {};
    GetTextExtentPoint32A(dc, "a", 1, &one), r = all;
    call<14>(font, (void *)nullptr, "a\ta\ta", -1, &r, (u32)(MEASURE | TABS), white);
    say("tabs", r.right - r.left == metrics[5] * 16 + one.x);
    say("no text", text("", all, TOP) == 0 && nothing() && call<14>(font, (void *)nullptr, (const char *)nullptr, -1, &r, 0u, white) == 0);

    D3DXCreateSprite(device, &sprite);
    Matrix moved = SAME;
    moved.m[12] = 7, moved.m[13] = 20;
    call<5>(sprite, &moved), begin(device), call<8>(sprite, (u32)BLEND);
    r = all;
    say("through a sprite", call<14>(font, sprite, "Hello", -1, &r, 0u, white) == 16);
    call<11>(sprite), finish(device), b = drawn_box();
    say("with its transform", b.left == first.left + 7 && b.top == first.top + 20 && b.right == first.right + 7 && b.bottom == first.bottom + 20);
    call<2, u32>(sprite);

    void *texture = nullptr;
    Rect box = {};
    Spot cell = {}, letter = {};
    GetTextExtentPoint32A(dc, "H", 1, &letter);
    say("letters made beforehand", call<10>(font, 32u, 126u) == 0 && call<12>(font, "Hello", -1) == 0 && call<13>(font, L"Hello", -1) == 0 && call<11>(font, 0u, 20u) == 0);
    u32 matching = 0;
    for (u32 glyph = 0; glyph < 60 && !matching; ++glyph) {
        if (texture) call<2, u32>(texture);
        texture = nullptr;
        if (call<9>(font, glyph, &texture, &box, &cell) == 0 && texture && cell.x == letter.x && box.right - box.left > 6) matching = glyph;
    }
    say("one glyph and its picture", matching && texture && box.bottom > box.top && cell.y == 0);
    if (texture) call<2, u32>(texture);

    say("a bold font by its description", D3DXCreateFontIndirectA(device, &given, &bold) == 0 && bold && call<6>(bold, metrics) && metrics[0] - metrics[3] == 20);
    void *third = nullptr;
    say("one by a wide name, with smaller pictures", D3DXCreateFontW(device, 40, 0, 400, 0, 1, 1, 0, 3, 0, L"Arial", &third) == 0 && third);
    if (third) {
        r = {0, 0, 64, 64}, begin(device), call<14>(third, (void *)nullptr, "W", -1, &r, 0u, white), finish(device);
        int soft = 0;
        for (int i = 0; i < 64 * 64; ++i) soft += (screen[i] & 255) > 0 && (screen[i] & 255) < 255;
        say("with hard edges", !nothing() && !soft);
        call<2, u32>(third);
    }
    say("a lost device", call<16>(font) == 0 && call<17>(font) == 0 && text("Hello", all, TOP) == 16 && same(drawn_box(), first));
    if (bold) call<2, u32>(bold);
    say("the font ends", call<2, u32>(font) == 0);
}

static void check(void *device)
{
    void *states = nullptr; // sprites that save nothing leave their states behind: this puts back what was there
    say("the states before", call<59>(device, 1u, &states) == 0 && states);
    const u32 before = references(device);
    call<57>(device, 7u, 0u); // no depth
    check_sprite(device), check_line(device), check_font(device);
    say("they let go of the device", references(device) == before);
    if (states) say("the states as they were", call<5>(states) == 0 && call<2, u32>(states) == 0);
}

}
