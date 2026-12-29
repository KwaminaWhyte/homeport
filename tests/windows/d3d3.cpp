// A 32-bit Windows program that uses Direct3D 3: a device that is asked of a surface, and pictures drawn by execute buffers.
#include "d3d3.h"

static void drawing()
{
    void *background = nullptr, *material = nullptr, *light = nullptr;
    OldMaterial blue = {80, {0, 0, 1, 1}}, read = {80};
    u32 blue_handle = 0, handle = 0, valid = 0;
    say("materials", call<6>(d3d, &background, (void *)nullptr) == 0 && call<4>(background, &blue) == 0 && call<5>(background, &read) == 0 && read.diffuse[2] == 1
        && call<6>(background, device, &blue_handle) == 0 && blue_handle);
    say("the background", call<8>(viewport, blue_handle) == 0 && call<9>(viewport, &handle, &valid) == 0 && handle == blue_handle && valid);
    say("BeginScene", call<19>(device) == 0);
    say("Clear", clear() && pixel(32, 32) == 0xff);

    Screen four[4];
    corners(four, 0, 0, 32, 64, RED);
    say("an execute buffer draws", run(four, COPIED, {Extra{RENDER_STATE, CULL, 1}, Extra{RENDER_STATE, Z_ENABLE, 0}}) && pixel(16, 32) == 0xff0000 && pixel(48, 32) == 0xff);

    u32 matrices[3] = {}, world = 0;
    Matrix half = {{.5f, 0, 0, 0, 0, .5f, 0, 0, 0, 0, 1, 0, .5f, 0, 0, 1}}, back = {};
    say("matrices", call<15>(device, &matrices[0]) == 0 && call<15>(device, &world) == 0 && matrices[0] && world && call<16>(device, matrices[0], &SAME) == 0
        && call<16>(device, world, &half) == 0 && call<17>(device, world, &back) == 0 && back.m[12] == .5f);
    clear();
    say("vertices with their colour are moved", run(WHITE_WHOLE, MOVED, {Extra{TRANSFORM_STATE, 1, world}, Extra{TRANSFORM_STATE, 2, matrices[0]}, Extra{TRANSFORM_STATE, 3, matrices[0]}})
        && pixel(48, 32) == 0xffffff && pixel(24, 32) == 0xff);

    Screen moved[4] = {};
    TransformData transform = {52, WHITE_WHOLE, 32, moved, 32};
    u32 outside = 9;
    say("TransformVertices", call<6>(viewport, 4u, &transform, 2u, &outside) == 0 && transform.in == WHITE_WHOLE && transform.out == moved && moved[0].x == 32 && moved[3].x == 64 && moved[3].y == 48 && !outside);

    OldLight sun = SUN, same = {76};
    say("a material and a light", call<6>(d3d, &material, (void *)nullptr) == 0 && call<4>(material, &GREY) == 0 && call<6>(material, device, &handle) == 0 && handle
        && call<5>(d3d, &light, (void *)nullptr) == 0 && call<4>(light, &sun) == 0 && call<5>(light, &same) == 0 && same.color[1] == .5f && call<13>(viewport, light) == 0);
    clear();
    say("a lit square", run(WHOLE, LIT_AND_MOVED, {Extra{TRANSFORM_STATE, 1, matrices[0]}, Extra{LIGHT_STATE, 1, handle}, Extra{LIGHT_STATE, 2, 0}}) && near_to(pixel(32, 32), 0xff80ff));
    void *next = nullptr;
    say("NextLight", call<15>(viewport, (void *)nullptr, &next, 2u) == 0 && next == light && call<14>(viewport, light) == 0);
    release(next), release(light), release(material);

    static const u16 colours[] = {0xf800, 0x7e0, 0x1f, 0xffe0};
    void *source = make_surface<Desc1>(draw, 2, 2, TEXTURE | SYSTEM_MEMORY, &RGB565), *there = make_surface<Desc1>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &RGB565);
    void *from = nullptr, *texture = nullptr;
    u32 texture_handle = 0;
    say("a texture", source && there && fill_pixels<Desc1>(source, colours, 4, 2) && query(source, TEXTURE1, &from) && query(there, TEXTURE1, &texture) && call<6>(texture, from) == 0
        && call<4>(texture, device, &texture_handle) == 0 && texture_handle);
    corners(four, 0, 0, 64, 64, WHITE);
    say("it is drawn", run(four, COPIED, {Extra{RENDER_STATE, 1, texture_handle}, Extra{RENDER_STATE, 17, 1}, Extra{RENDER_STATE, 18, 1}}) && pixel(16, 16) == 0xff0000 && pixel(48, 16) == 0xff00 && pixel(48, 48) == 0xffff00);
    const u32 key[2] = {0x7e0, 0x7e0};
    clear();
    say("a colour key", call<29>(there, 8u, key) == 0 && run(four, COPIED, {Extra{RENDER_STATE, COLOR_KEY, 1}}) && pixel(16, 16) == 0xff0000 && pixel(48, 16) == 0xff);
    run(four, COPIED, {Extra{RENDER_STATE, COLOR_KEY, 0}, Extra{RENDER_STATE, 1, 0}});
    release(texture), release(from), release(there), release(source);

    clear();
    corners(four, 0, 0, 64, 64, RED, .3f);
    run(four, COPIED, {Extra{RENDER_STATE, Z_ENABLE, 1}, Extra{RENDER_STATE, Z_FUNCTION, 4}});
    corners(four, 0, 0, 32, 64, GREEN, .6f);
    run(four, COPIED, {Extra{}});
    say("depth", pixel(16, 32) == 0xff0000);
    clear();
    corners(four, 0, 0, 64, 64, 0x80ff0000);
    say("blending", run(four, COPIED, {Extra{RENDER_STATE, Z_ENABLE, 0}, Extra{RENDER_STATE, BLEND, 1}, Extra{RENDER_STATE, SOURCE_BLEND, 5}, Extra{RENDER_STATE, DEST_BLEND, 6}}) && near_to(pixel(32, 32), 0x80007f));

    Effects fill = {100};
    fill.color = 0xff00ff;
    const Rect part = {8, 8, 24, 24};
    say("a 2D fill over 3D", call<5>(target, &part, (void *)nullptr, (const Rect *)nullptr, 0x1000400u, &fill) == 0 && pixel(16, 16) == 0xff00ff);
    say("EndScene", call<20>(device) == 0);
    u32 stats[6] = {24};
    say("GetStats", call<7>(device, stats) == 0 && stats[0] == 24);
    say("DeleteMatrix", call<18>(device, world) == 0 && call<18>(device, matrices[0]) == 0);
    release(background);
}

extern "C" void __stdcall start()
{
    begin();
    drawing();
    release(buffer);
    say("DeleteViewport", call<10>(device, viewport) == 0);
    release(viewport), release(device), release(depth), release(target), release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
