// Direct3D 9 shaders written as instructions (vs_1_1 to ps_3_0) into their codes, as D3DXAssembleShader does.
#ifndef CONVERT_SHADER_ASSEMBLER_H
#define CONVERT_SHADER_ASSEMBLER_H

#include <cstdint>
#include <string>
#include <vector>

// The text has its #include files in it already. False with "(line): error: ..." when a line is wrong or not of that shader model.
bool shader_assemble(const std::string &text, std::vector<uint32_t> &code, std::string &error);

#endif
