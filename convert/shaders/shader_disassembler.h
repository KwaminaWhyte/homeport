// Direct3D 9 shaders and effects back into the text of their instructions, as D3DXDisassembleShader and D3DXDisassembleEffect give it.
#ifndef CONVERT_SHADER_DISASSEMBLER_H
#define CONVERT_SHADER_DISASSEMBLER_H

#include "../../kit/include_d3d9/d3dx9effect.h"

#include <cstddef>
#include <cstdint>
#include <string>

// False when this is no shader that ends within `words`. shader_assemble makes the same code of the text again. With `color` it is a
// page of HTML. `comments`, or null, stand at the top.
bool shader_disassemble(const uint32_t *code, size_t words, bool color, const char *comments, std::string &text);
// Each technique and pass with its shaders.
bool effect_disassemble(ID3DXEffect *effect, bool color, std::string &text);

#endif
