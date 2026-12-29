// Optimize of a vertex buffer, which Direct3D 6 and 7 have: afterwards its memory is out of reach.
#pragma once
#include "careful.h"
#include "old_direct3d.h"

struct VertexBufferDesc { u32 size, caps, fvf, count; };
static bool optimized(void *made, void *device)
{
    enum : u32 { IS_OPTIMIZED = 0x8876080c, IS_LOCKED = 0x8876080e };
    void *memory = nullptr;
    say("a vertex buffer to be optimized", made && call<3>(made, 1u, &memory, (u32 *)nullptr) == 0 && memory);
    if (!memory) return false;
    memcpy(memory, WHITE_WHOLE, sizeof WHITE_WHOLE);
    say("not while it is locked", careful<7>(made, device, 0u) == IS_LOCKED);
    say("Optimize", call<4>(made) == 0 && careful<7>(made, device, 0u) == 0 && careful<7>(made, device, 0u) == IS_OPTIMIZED);
    Fenced<void *> place;
    Fenced<u32> size;
    place.value = &size, size.value = 0x55;
    say("its memory is out of reach", careful<3>(made, 1u, &place.value, &size.value) == IS_OPTIMIZED && place.kept() && size.kept());
    return true;
}
