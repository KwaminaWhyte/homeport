// What d3d10.dll has around shaders: blobs, signatures and profiles. D3D10CompileShader is in bridge_d3dcompiler.cpp, reflection in
// bridge_d3d11_reflect.cpp.
#include "bridge_d3d11.h"
#include "dxbc.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

void bridge_D3D10CreateBlob(Cpu *c)
{
    uint32_t out = argument(c, 1);
    if (out) M32(out) = bridge_blob(nullptr, argument(c, 0));
    finish(c, static_cast<uint32_t>(out ? S_OK : E_INVALIDARG), 2);
}

// (shader, bytes, colour, comments, text)
void bridge_D3D10DisassembleShader(Cpu *c)
{
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    std::fprintf(stderr, "D3D10DisassembleShader: there is no disassembler here\n");
    finish(c, static_cast<uint32_t>(E_NOTIMPL), 5);
}

// The best profile of a device: 4.1 from feature level 10.1 on.
void profile_of(Cpu *c, const char *name_4_0, const char *name_4_1)
{
    void *device = native_object(argument(c, 0));
    uint32_t level = device ? vtable_slot<uint32_t (STDMETHODCALLTYPE *)(void *)>(device, 100)(device) : 0;
    static std::array<uint32_t, 6> texts; // one for each name, kept: the program does not free them
    const char *name = level >= 0xa100 ? name_4_1 : name_4_0;
    uint32_t &text = texts[(name[0] == 'v' ? 0 : name[0] == 'g' ? 2 : 4) + (level >= 0xa100)];
    if (!text && (text = guest_alloc(7))) memcpy(&M8(text), name, 7);
    finish(c, device ? text : 0, 1);
}
void bridge_D3D10GetVertexShaderProfile(Cpu *c) { profile_of(c, "vs_4_0", "vs_4_1"); }
void bridge_D3D10GetGeometryShaderProfile(Cpu *c) { profile_of(c, "gs_4_0", "gs_4_1"); }
void bridge_D3D10GetPixelShaderProfile(Cpu *c) { profile_of(c, "ps_4_0", "ps_4_1"); }

// -- Signatures ---------------------------------------------------------------

// A container with only the signatures of a shader, which is all CreateInputLayout looks at.
void signature_blob(Cpu *c, bool input, bool output)
{
    uint32_t from = argument(c, 0), length = argument(c, 1), out = argument(c, 2);
    if (out) M32(out) = 0;
    std::vector<std::vector<uint8_t>> chunks, kept;
    if (from && length >= 32) chunks = dxbc_chunks(&M8(from), length);
    for (const auto &chunk : chunks) if ((input && dxbc_is(chunk, "ISGN")) || (output && (dxbc_is(chunk, "OSGN") || dxbc_is(chunk, "OSG5")))) kept.push_back(chunk);
    if (kept.size() != size_t{input} + size_t{output} || !out) {
        finish(c, static_cast<uint32_t>(!out || chunks.empty() ? E_INVALIDARG : E_FAIL), 3);
        return;
    }
    const std::vector<uint8_t> whole = dxbc_container(kept);
    M32(out) = bridge_blob(whole.data(), static_cast<uint32_t>(whole.size()));
    finish(c, 0, 3);
}
void bridge_D3D10GetInputSignatureBlob(Cpu *c) { signature_blob(c, true, false); }
void bridge_D3D10GetOutputSignatureBlob(Cpu *c) { signature_blob(c, false, true); }
void bridge_D3D10GetInputAndOutputSignatureBlob(Cpu *c) { signature_blob(c, true, true); }

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3d10_shader) {
    {"D3D10CreateBlob", bridge_D3D10CreateBlob},
    {"D3D10DisassembleShader", bridge_D3D10DisassembleShader},
    {"D3D10GetVertexShaderProfile", bridge_D3D10GetVertexShaderProfile},
    {"D3D10GetGeometryShaderProfile", bridge_D3D10GetGeometryShaderProfile},
    {"D3D10GetPixelShaderProfile", bridge_D3D10GetPixelShaderProfile},
    {"D3D10GetInputSignatureBlob", bridge_D3D10GetInputSignatureBlob},
    {"D3D10GetOutputSignatureBlob", bridge_D3D10GetOutputSignatureBlob},
    {"D3D10GetInputAndOutputSignatureBlob", bridge_D3D10GetInputAndOutputSignatureBlob},
    {nullptr, nullptr}
};
