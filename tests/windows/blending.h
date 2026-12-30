// What msimg32.dll adds to GDI, the same checks for a 32-bit and a 64-bit program: AlphaBlend, TransparentBlt and GradientFill.
// MSIMG_API is how Windows' functions are declared; whoever includes this has u32, u16, HANDLE and say(text, right).
#pragma once
struct Vertex { int x, y; u16 red, green, blue, alpha; };
struct BlendWay { unsigned char operation, flags, constant, alpha; };
MSIMG_API(int) AlphaBlend(HANDLE, int, int, int, int, HANDLE, int, int, int, int, BlendWay);
MSIMG_API(int) TransparentBlt(HANDLE, int, int, int, int, HANDLE, int, int, int, int, u32);
MSIMG_API(int) GradientFill(HANDLE, Vertex *, u32, void *, u32, u32);

// `to` draws on `there`, `from` on `here`: rows of 40 pixels of 32 bits, the first at the top.
static void check_blending(HANDLE to, u32 *there, HANDLE from, u32 *here)
{
    const auto is = [&](int x, int y, u32 rgb) { return (there[y * 40 + x] & 0xffffff) == rgb; };
    const auto start = [&] { for (int i = 0; i < 1600; ++i) there[i] = 0x0000ff, here[i] = 0xff0000; };
    start();
    say("half of a picture over another", AlphaBlend(to, 4, 4, 8, 8, from, 0, 0, 8, 8, {0, 0, 128, 0}) && is(3, 4, 0x0000ff) && is(4, 4, 0x80007f) && is(11, 11, 0x80007f) && is(12, 12, 0x0000ff));
    start();
    here[0] = 0x80800000, here[1] = 0, here[40] = 0xff00ff00, here[41] = 0xffffffff; // colours are given multiplied by their alpha
    say("each pixel with its own alpha", AlphaBlend(to, 0, 0, 2, 2, from, 0, 0, 2, 2, {0, 0, 255, 1}) && is(0, 0, 0x80007f) && is(1, 0, 0x0000ff) && is(0, 1, 0x00ff00) && is(1, 1, 0xffffff));
    say("not from beyond the picture", !AlphaBlend(to, 0, 0, 8, 8, from, 36, 0, 8, 8, {0, 0, 128, 0}) && !AlphaBlend(to, 0, 0, 8, 8, from, 0, 0, 8, 8, {1, 0, 128, 0}));

    start();
    here[0] = here[41] = 0x00ff00;
    say("a colour that is left out", TransparentBlt(to, 2, 2, 4, 4, from, 0, 0, 2, 2, 0x00ff00) && is(2, 2, 0x0000ff) && is(4, 2, 0xff0000) && is(3, 5, 0xff0000) && is(5, 5, 0x0000ff) && is(6, 6, 0x0000ff));

    start();
    Vertex corners[4] = {{0, 0, 0, 0xff00, 0, 0}, {16, 4, 0xff00, 0, 0, 0}, {20, 0, 0, 0, 0, 0}, {36, 16, 0, 0, 0xff00, 0}};
    u32 boxes[4] = {0, 1, 2, 3};
    say("colours that change across", GradientFill(to, corners, 4, boxes, 2, 0) && is(0, 0, 0x00ff00) && is(8, 3, 0x7f7f00) && is(15, 0, 0xef0f00) && is(16, 0, 0x0000ff) && is(8, 4, 0x0000ff) && is(20, 9, 0) && is(28, 9, 0x00007f));
    start();
    say("and down", GradientFill(to, corners, 4, boxes + 2, 1, 1) && is(20, 0, 0) && is(35, 8, 0x00007f) && is(35, 15, 0x0000ef) && is(35, 16, 0x0000ff));
    start();
    Vertex two[4] = {{0, 0, 0, 0, 0, 0}, {32, 0, 0xff00, 0, 0, 0}, {0, 32, 0, 0xff00, 0, 0}, {32, 32, 0xff00, 0xff00, 0, 0}};
    u32 triangles[6] = {0, 1, 2, 1, 3, 2};
    bool right = GradientFill(to, two, 4, triangles, 2, 2) != 0;
    for (int y = 0; y < 34; ++y)
        for (int x = 0; x < 34; ++x) right = right && is(x, y, x < 32 && y < 32 ? (u32)(x * 0xff00 / 32 >> 8) << 16 | (u32)(y * 0xff00 / 32 >> 8) << 8 : 0x0000ff);
    say("two triangles make one square, each pixel once", right);
    boxes[1] = 4;
    say("no corner that is not there", !GradientFill(to, corners, 4, boxes, 2, 0) && !GradientFill(to, corners, 4, triangles, 1, 3));
}
