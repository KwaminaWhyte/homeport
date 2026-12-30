/* What an effect needs to draw, made from its file: shaders with the parameters that feed them, and settings that are worked out. */
#ifndef KIT_D3DX_EFFECT_PROGRAM_H
#define KIT_D3DX_EFFECT_PROGRAM_H

#include "effect_file.h"
#include "preshader.h"

struct KitEffectProgram {
    struct Link { size_t parameter; D3DXHANDLE constant; UINT index, each, count; }; /* registers; `each` for one element */
    struct Sampler { size_t parameter; UINT index, count; };

    ~KitEffectProgram() { if (table) table->Release(); if (shader) shader->Release(); }
    KitEffectProgram() = default;
    KitEffectProgram(const KitEffectProgram &) = delete;
    KitEffectProgram &operator=(const KitEffectProgram &) = delete;

    bool vertex = false;
    const DWORD *code = nullptr; /* in the file */
    IUnknown *shader = nullptr;
    ID3DXConstantTable *table = nullptr;
    std::vector<Link> constants, inputs; /* inputs: of what is worked out before */
    std::vector<Sampler> samplers;
    std::unique_ptr<KitPreshader> before;
};

#endif
