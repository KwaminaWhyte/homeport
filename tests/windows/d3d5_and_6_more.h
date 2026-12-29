// The rest of Direct3D 5 and 6: mipmaps, a window and a full screen.
#pragma once
#include "d3d5_and_6.h"
#include "old_pictures.h"

static void nearest_level(bool on); // set, or as it was
static bool attach(void *surface, u32 width, u32 height)
{
    if ((SIX ? call<8>(d3d, &HAL, surface, &device, (void *)nullptr) : call<8>(d3d, &HAL, surface, &device)) != 0 || !device) return false;
    OldViewport all = {44, 0, 0, width, height, -1, 1, 2, 2, 0, 1};
    if (call<6>(d3d, &viewport, (void *)nullptr) || call<6 + FROM_SWAP>(device, viewport) || call<17>(viewport, &all) || call<13 + FROM_SWAP>(device, viewport)) return false;
    state(CULL, 1), state(Z_ENABLE, 0);
    return true;
}
static void detach()
{
    call<7 + FROM_SWAP>(device, viewport), release(viewport), release(device);
    viewport = device = nullptr;
}
static void start_scene() { call<10 + FROM_SWAP>(device); }
static void stop_scene() { call<11 + FROM_SWAP>(device); }
static void wipe(u32 width, u32 height) { clear((int)width, (int)height); }
static void square(float left, float top, float right, float bottom, u32 colour) { quad(left, top, right, bottom, colour); }
static void texture_of(void *surface)
{
    static void *texture;
    void *old = texture;
    texture = nullptr;
    if (surface) query(surface, TEXTURE2, &texture);
    its_texture(texture), nearest_level(texture != nullptr);
    release(old);
}
static const Ways WAYS = {attach, detach, wipe, start_scene, stop_scene, square, texture_of};

static void in_every_version()
{
    light_elements(viewport);
    mipmaps<ItsDesc>(WAYS, draw, target);
    in_a_window<ItsDesc>(WAYS, draw, target);
}
static void finish_full_screen()
{
    detach();
    release(depth), release(target);
    full_screen<ItsDesc>(WAYS, draw, 16);
    full_screen<ItsDesc>(WAYS, draw, 32);
    say("the stack is as it was after each call", stack_kept);
    release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
