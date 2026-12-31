// Declarations shared between the Direct3D 9 bridge files.
#ifndef BRIDGE_D3D9_D3DX_H
#define BRIDGE_D3D9_D3DX_H

#include "bridge.h"

#include <vector>

bool read_guest_file(uint32_t path, bool wide, std::vector<BYTE> &bytes);
uint32_t make_buffer_number(const void *data, uint32_t bytes);
void set_output_error(uint32_t errors_out, const std::string &error);
void bridge_D3DXCompileShader(Cpu *c);
void bridge_D3DXCompileShaderFromFileA(Cpu *c);
void bridge_D3DXCompileShaderFromFileW(Cpu *c);
void bridge_D3DXAssembleShader(Cpu *c);
void bridge_D3DXAssembleShaderFromFileA(Cpu *c);
void bridge_D3DXAssembleShaderFromFileW(Cpu *c);

#endif
