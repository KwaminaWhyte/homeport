// A 32-bit Windows program that uses Direct3D 6: vertices of any format, vertex buffers, and texture stages.
enum { SIX = 1 };
#include "d3d5_and_6.h"

struct BufferDesc { u32 size, caps, fvf, count; };
struct Stride { const void *data; u32 stride; };
struct Strided { Stride position, normal, diffuse, specular, texture[8]; };

static void its_texture(void *texture) { call<38>(device, 0u, texture), call<40>(device, 0u, 16u, 1u), call<40>(device, 0u, 17u, 1u); }
static long __stdcall hear_format(const Format *format, void *context)
{
    Heard *h = (Heard *)context;
    h->whole = (!h->calls || h->whole) && format->size == 32;
    h->formats = h->formats || (format->flags & 0x40 && format->bits == 16 && format->green == 0x7e0) || (format->flags & 0x400 && format->bits == 16);
    return ++h->calls, 1;
}

static void buffers()
{
    void *source = nullptr, *moved = nullptr, *memory = nullptr;
    BufferDesc desc = {16, 0, FVF_LVERTEX, 4}, screen = {16, 0, FVF_TLVERTEX, 4}, read = {16};
    u32 size = 0;
    say("CreateVertexBuffer", call<9>(d3d, &desc, &source, 0u, (void *)nullptr) == 0 && call<9>(d3d, &screen, &moved, 0u, (void *)nullptr) == 0 && source && moved);
    if (!source || !moved) return;
    say("GetVertexBufferDesc", call<6>(source, &read) == 0 && read.fvf == FVF_LVERTEX && read.count == 4);
    say("its memory", call<3>(source, 1u, &memory, &size) == 0 && memory && size >= sizeof WHITE_WHOLE);
    if (memory) memcpy(memory, WHITE_WHOLE, sizeof WHITE_WHOLE);
    call<4>(source);
    clear();
    say("DrawPrimitiveVB", call<34>(device, (u32)STRIP, source, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffffff);
    clear();
    say("DrawIndexedPrimitiveVB", call<35>(device, (u32)TRIANGLES, source, SQUARE, 6u, 0u) == 0 && pixel(32, 32) == 0xffffff);
    memory = nullptr;
    say("ProcessVertices", call<5>(moved, 1u, 0u, 4u, source, 0u, device, 0u) == 0 && call<3>(moved, 0x11u, &memory, (u32 *)nullptr) == 0 && memory
        && ((Screen *)memory)[3].x == 64 && ((Screen *)memory)[3].y == 64 && ((Screen *)memory)[0].colour == WHITE);
    call<4>(moved);
    clear();
    say("what it made can be drawn", call<34>(device, (u32)STRIP, moved, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffffff);
    release(source), release(moved);

    static const float places[] = {-1, 1, 0, 1, 1, 0, -1, -1, 0, 1, -1, 0};
    static const u32 colours[] = {GREEN, 0, GREEN, 0, GREEN, 0, GREEN, 0};
    Strided strided = {};
    strided.position = {places, 12}, strided.diffuse = {colours, 8};
    clear();
    say("strided vertices", call<32>(device, (u32)STRIP, 0x42u, &strided, 4u, 0u) == 0 && pixel(32, 32) == 0xff00);
    clear();
    say("with indices", call<33>(device, (u32)TRIANGLES, 0x42u, &strided, 4u, SQUARE, 6u, 0u) == 0 && pixel(32, 32) == 0xff00);
    const Rect all = {0, 0, 64, 64};
    say("Clear2", call<20>(viewport, 1u, &all, 3u, 0xff405060u, 1.0f, 0u) == 0 && pixel(32, 32) == 0x405060);
}

extern "C" void __stdcall start()
{
    begin("d3d6");
    Heard formats = {}, depths = {};
    say("EnumTextureFormats", call<8>(device, (void *)hear_format, &formats) == 0 && formats.calls > 3 && formats.whole && formats.formats);
    say("EnumZBufferFormats", call<10>(d3d, &HAL, (void *)hear_format, &depths) == 0 && depths.whole && depths.formats);
    drawing();
    textures();
    buffers();
    finish();
}
