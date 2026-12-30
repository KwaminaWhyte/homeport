// D3DXCheckTextureRequirements and what D3DXCreateTexture makes of a format that no card has, for a 32-bit and a 64-bit program.
// Whoever includes this has u32, say(text, right), call<place in the table, result>(object, arguments...) and CONSTANTS_API.
#pragma once
extern "C" {
CONSTANTS_API(int) D3DXCheckTextureRequirements(void *, u32 *, u32 *, u32 *, u32, u32 *, u32);
CONSTANTS_API(int) D3DXCreateTexture(void *, u32, u32, u32, u32, u32, u32, void **);
}
static void check_texture_requirements(void *device)
{
    enum { RGB_24 = 20, XRGB = 22, MANAGED = 1 };
    u32 width = 6, height = 0, levels = 9, format = RGB_24;
    say("a texture's size, levels and format are corrected", D3DXCheckTextureRequirements(device, &width, &height, &levels, 0, &format, MANAGED) == 0 && width == 6 && height == 1 && levels == 3 && format == XRGB);
    void *texture = nullptr;
    struct { u32 format, type, usage, pool, samples, quality, width, height; } is = {};
    const bool made = D3DXCreateTexture(device, 60, 34, 6, 0, RGB_24, MANAGED, &texture) == 0 && texture;
    say("a texture of 24 bits becomes one of 32", made && call<13, u32>(texture) == 6 && call<17, int>(texture, 0u, &is) == 0 && is.format == XRGB && is.width == 60 && is.height == 34);
    if (made) call<2, u32>(texture);
}
