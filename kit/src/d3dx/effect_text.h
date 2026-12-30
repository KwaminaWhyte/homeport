/* Effects as text: the programs' own compiler of shaders makes a compiled effect of one. Native games have no such compiler. */
#ifndef KIT_D3DX_EFFECT_TEXT_H
#define KIT_D3DX_EFFECT_TEXT_H

#include "../../include_d3d9/d3dx9effect.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/* False with a message when the text is wrong, or asks for what the compiler cannot do. `folder`: where its file is, or "". */
extern bool (*kit_d3dx_effect_text)(const char *text, size_t bytes, const D3DXMACRO *defines, LPD3DXINCLUDE include, const char *folder, std::vector<uint32_t> &file, std::string &error);

#endif
