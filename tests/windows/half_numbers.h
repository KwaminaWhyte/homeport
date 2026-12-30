// D3DXFloat32To16Array and D3DXFloat16To32Array, the same checks for the kit's own code, a 32-bit and a 64-bit program. Whoever
// includes this has what shader_constants.h asks for.
#pragma once
#ifdef CONSTANTS_API
extern "C" {
CONSTANTS_API(void *) D3DXFloat32To16Array(void *, const float *, u32);
CONSTANTS_API(void *) D3DXFloat16To32Array(float *, const void *, u32);
}
#endif
static void check_half_numbers()
{
    static const float from[6] = {0, 1, -2, 0.5f, 65504, 0.333251953125f};
    static const unsigned short halves[6] = {0, 0x3c00, 0xc000, 0x3800, 0x7bff, 0x3555};
    unsigned short to[7] = {9, 9, 9, 9, 9, 9, 9};
    float back[7] = {9, 9, 9, 9, 9, 9, 9};
    bool same = D3DXFloat32To16Array(to, from, 6) == to && to[6] == 9;
    for (int i = 0; i < 6; ++i) same = same && to[i] == halves[i];
    say("numbers of 16 bits", same);
    same = D3DXFloat16To32Array(back, halves, 6) == back && back[6] == 9;
    for (int i = 0; i < 6; ++i) same = same && back[i] == from[i];
    say("and back", same);
}
