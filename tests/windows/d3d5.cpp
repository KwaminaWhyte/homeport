// A 32-bit Windows program that uses Direct3D 5: DrawPrimitive with its three kinds of vertices, and textures by their numbers.
enum { SIX = 0 };
#include "d3d5_and_6.h"

static void its_texture(void *texture)
{
    u32 handle = 0;
    if (texture) call<3>(texture, device, &handle);
    state(1, handle), state(17, 1), state(18, 1);
}

extern "C" void __stdcall start()
{
    begin("d3d5");
    Heard formats = {};
    say("EnumTextureFormats", call<9>(device, (void *)hear_texture_desc, &formats) == 0 && formats.calls > 3 && formats.whole && formats.formats);
    drawing();
    textures();
    finish();
}
