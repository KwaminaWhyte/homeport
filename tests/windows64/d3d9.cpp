// Direct3D 9 and D3DX: objects of Windows, whose methods have numbers with a point and up to 15 arguments.
#include "objects.h"
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct Locked { int pitch; u8 *bits; };
struct Vertex { float x, y, z, w; u32 colour; };
struct Viewport { u32 x, y, width, height; float near_, far_; };
struct Matrix { float m[4][4]; };
struct Vector { float x, y, z; };
struct ImageInfo { u32 width, height, depth, mips, format, resource_type, file_format; };
static_assert(sizeof(Present) == 64 && sizeof(Locked) == 16, "as on 64-bit Windows");
API void *Direct3DCreate9(u32);
API Matrix *D3DXMatrixPerspectiveFovLH(Matrix *, float, float, float, float);
API Matrix *D3DXMatrixInverse(Matrix *, float *, const Matrix *);
API float D3DXMatrixDeterminant(const Matrix *);
API Vector *D3DXVec3TransformCoord(Vector *, const Vector *, const Matrix *);
API int D3DXCreateTextureFromFileInMemoryEx(void *, const void *, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, ImageInfo *, void *, void **);
API int D3DXLoadSurfaceFromMemory(void *, const void *, const Rect *, const void *, u32, u32, const void *, const Rect *, u32, u32);
enum : u32 { XRGB = 22, ARGB = 21, SYSTEM_MEMORY = 2, MANAGED = 1 };

static void *device, *target, *memory;
static u32 pixel(int x, int y)
{
    Locked locked = {};
    if (call<32>(device, target, memory) || call<13>(memory, &locked, (Rect *)nullptr, 0x10u)) return 0xdead;
    const u32 value = *(u32 *)(locked.bits + y * locked.pitch + 4 * x) & 0xffffff;
    call<14>(memory);
    return value;
}
static bool near(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

extern "C" void start()
{
    HANDLE window = make_window(64, 64);
    void *d3d = Direct3DCreate9(32);
    say("Direct3D 9", d3d && call<4, u32>(d3d) >= 1);
    if (!d3d) ExitProcess(1);
    Present present = {64, 64, XRGB, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, 0x80000000u};
    say("a device", call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device) == 0 && device);
    if (!device) ExitProcess(1);
    void *same = nullptr;
    say("it knows what made it", call<6>(device, &same) == 0 && same == d3d && release(same) >= 1);
    say("a picture to draw to", call<28>(device, 64u, 64u, (u32)XRGB, 0u, 0u, 0, &target, (HANDLE *)nullptr) == 0 && call<37>(device, 0u, target) == 0);
    say("and one to read", call<36>(device, 64u, 64u, (u32)XRGB, (u32)SYSTEM_MEMORY, &memory, (HANDLE *)nullptr) == 0);

    call<43>(device, 0u, (void *)nullptr, 1u, 0xff102030u, 1.0f, 0u);
    call<41>(device);
    const Vertex corners[3] = {{4, 4, 0.5f, 1, 0xffff0000}, {60, 4, 0.5f, 1, 0xffff0000}, {4, 60, 0.5f, 1, 0xffff0000}};
    call<89>(device, 0x44u); // places on the screen, with a colour
    call<57>(device, 22u, 1u);
    say("DrawPrimitiveUP", call<83>(device, 4u, 1u, corners, (u32)sizeof(Vertex)) == 0);
    Vertex square[4] = {{40, 40, 0.5f, 1, 0xff00ff00}, {60, 40, 0.5f, 1, 0xff00ff00}, {40, 60, 0.5f, 1, 0xff00ff00}, {60, 60, 0.5f, 1, 0xff00ff00}};
    const u16 order[6] = {0, 1, 2, 2, 1, 3};
    say("DrawIndexedPrimitiveUP, nine arguments", call<84>(device, 4u, 0u, 4u, 2u, order, 101u, square, (u32)sizeof(Vertex)) == 0);
    call<42>(device);
    say("a triangle, a square and what is behind them", pixel(10, 10) == 0xff0000 && pixel(50, 50) == 0x00ff00 && pixel(62, 20) == 0x102030);

    Viewport view = {1, 2, 30, 40, 0.25f, 0.75f}, found = {};
    say("a structure with numbers", call<47>(device, &view) == 0 && call<48>(device, &found) == 0 && found.width == 30 && found.far_ == 0.75f);
    Matrix matrix, inverse;
    float size = 0;
    say("D3DX: four numbers in a call, one that comes back", D3DXMatrixPerspectiveFovLH(&matrix, 1.5707963f, 2, 1, 101) == &matrix && near(matrix.m[0][0], 0.5f) && near(matrix.m[1][1], 1) &&
        near(matrix.m[2][2], 1.01f) && near(D3DXMatrixDeterminant(&matrix), 0.505f) && D3DXMatrixInverse(&inverse, &size, &matrix) && near(size, 0.505f));
    const Vector at = {2, 3, 1};
    Vector out;
    say("a point through it", D3DXVec3TransformCoord(&out, &at, &matrix) == &out && near(out.x, 1) && near(out.y, 3) && near(out.z, 0));

    static u8 bitmap[54 + 16] = {'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0};
    for (int i = 0; i < 16; ++i) bitmap[54 + i] = (u8)(i % 8 < 3 ? 0x40 : i % 8 < 6 ? 0x80 : 0);
    ImageInfo info = {};
    void *texture = nullptr;
    Locked locked = {};
    say("a texture from a file in memory, 15 arguments", D3DXCreateTextureFromFileInMemoryEx(device, bitmap, sizeof bitmap, 2, 2, 1, 0, ARGB, MANAGED, 1, 1, 0, &info, nullptr, &texture) == 0 &&
        info.width == 2 && info.file_format == 0 && call<19>(texture, 0u, &locked, (Rect *)nullptr, 0u) == 0 && *(u32 *)locked.bits == 0xff404040 && ((u32 *)locked.bits)[1] == 0xff808080);
    call<20>(texture, 0u);
    void *level = nullptr;
    const u32 dots[4] = {1, 2, 3, 0xff112233};
    const Rect all = {0, 0, 2, 2};
    say("ten arguments", call<18>(texture, 0u, &level) == 0 && D3DXLoadSurfaceFromMemory(level, nullptr, nullptr, dots, ARGB, 8, nullptr, &all, 1, 0) == 0 &&
        call<13>(level, &locked, (Rect *)nullptr, 0u) == 0 && *(u32 *)(locked.bits + locked.pitch + 4) == 0xff112233);
    call<14>(level);
    Own own = {own_table, 1, 0};
    say("Windows keeps an object of the program's", call<4>(level, &MINE, &own, 8u, 1u) == 0 && own.count == 2 && call<4>(texture, &MINE, &own, 8u, 1u) == 0 && own.count == 3);
    release(level), release(texture);
    say("and lets it go", own.count == 1);
    say("shown", call<17>(device, (Rect *)nullptr, (Rect *)nullptr, (HANDLE) nullptr, (void *)nullptr) == 0);
    release(memory), release(target), release(device);
    say("everything is let go", release(d3d) == 0);
    ExitProcess(failures);
}
