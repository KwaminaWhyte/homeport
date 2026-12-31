// D3DX for 32-bit programs: what comes out of their resources, textures that a function of theirs fills, volumes in files, and what
// draws into surfaces and environment maps.
#include "bridge_d3d9.h"
#include "../../kit/src/d3d9/d3dx_extra.h"
#include "../../kit/src/d3d9/d3dx_fill.h"

COM_INTERFACE(ID3DXBuffer)
COM_INTERFACE(ID3DXRenderToSurface)
COM_INTERFACE(ID3DXRenderToEnvMap)
COM_INTERFACE(IDirect3DDevice9)
SAME_LAYOUT(D3DXRTS_DESC, 20);
SAME_LAYOUT(D3DXRTE_DESC, 20);
SAME_LAYOUT(D3DVIEWPORT9, 24);
SAME_LAYOUT(D3DBOX, 24);

bool guest_find_resource(uint32_t module, uint32_t name, uint32_t type, uint32_t &address, uint32_t &size, bool wide); // bridge_extra.cpp

namespace {

// A call from a resource has a module and a name where the same call from memory has an address and a size: these are put there,
// and the other call does the rest. `at`: which arguments they are. `results`: a bit for each argument that is a place for a pointer.
struct FromResource {
    const char *memory;
    size_t at, arguments;
    uint32_t results;
    bool picture, wide;
};
template <const FromResource &What> void from_resource(Cpu *c)
{
    static const uint32_t function = bridge_address(What.memory);
    const uint32_t module = argument(c, What.at), name = argument(c, What.at + 1);
    uint32_t address = 0, size = 0;
    bool found = name && guest_find_resource(module, name, 10 /* RT_RCDATA */, address, size, What.wide) && size;
    if (!found && name && What.picture) found = guest_find_resource(module, name, 2 /* RT_BITMAP */, address, size, What.wide) && size;
    if (found) {
        const uint32_t place = c->esp + 4 + 4 * static_cast<uint32_t>(What.at);
        M32(place) = address, M32(place + 4) = size;
        return call_guest(c, function);
    }
    for (size_t i = 0; i < What.arguments; ++i)
        if (What.results >> i & 1 && argument(c, i)) M32(argument(c, i)) = 0;
    finish(c, static_cast<uint32_t>(name && (What.at == 0 || argument(c, 0)) ? D3DXERR_INVALIDDATA : D3DERR_INVALIDCALL), What.arguments);
}
#define RESOURCE(name, memory, at, arguments, results, picture) \
    constexpr FromResource name##_A = {memory, at, arguments, results, picture, false}, name##_W = {memory, at, arguments, results, picture, true};
RESOURCE(image_info, "D3DXGetImageInfoFromFileInMemory", 0, 3, 0, true)
RESOURCE(surface, "D3DXLoadSurfaceFromFileInMemory", 3, 9, 0, true)
RESOURCE(volume, "D3DXLoadVolumeFromFileInMemory", 3, 9, 0, true)
RESOURCE(texture, "D3DXCreateTextureFromFileInMemory", 1, 4, 1 << 3, true)
RESOURCE(texture_ex, "D3DXCreateTextureFromFileInMemoryEx", 1, 15, 1 << 14, true)
RESOURCE(cube, "D3DXCreateCubeTextureFromFileInMemory", 1, 4, 1 << 3, true)
RESOURCE(cube_ex, "D3DXCreateCubeTextureFromFileInMemoryEx", 1, 14, 1 << 13, true)
RESOURCE(volume_texture, "D3DXCreateVolumeTextureFromFileInMemory", 1, 4, 1 << 3, true)
RESOURCE(volume_texture_ex, "D3DXCreateVolumeTextureFromFileInMemoryEx", 1, 16, 1 << 15, true)
RESOURCE(effect, "D3DXCreateEffect", 1, 9, 3 << 7, false)
RESOURCE(effect_ex, "D3DXCreateEffectEx", 1, 10, 3 << 8, false)
RESOURCE(shader, "D3DXCompileShader", 0, 10, 7 << 7, false)
RESOURCE(assembled, "D3DXAssembleShader", 0, 7, 3 << 5, false)
RESOURCE(preprocessed, "D3DXPreprocessShader", 0, 6, 3 << 4, false)
#undef RESOURCE

// The program's function: the result, the place and the size stand in its own memory.
struct GuestFill {
    uint32_t function, data, place;
    static void call(void *user, float *out, const float *at, const float *size, UINT count)
    {
        const GuestFill &self = *static_cast<const GuestFill *>(user);
        std::memcpy(&M8(self.place), out, 16);
        std::memcpy(&M8(self.place + 16), at, count * 4), std::memcpy(&M8(self.place + 32), size, count * 4);
        const uint32_t arguments[] = {self.place, self.place + 16, self.place + 32, self.data};
        guest_callback(self.function, arguments, 4);
        std::memcpy(out, &M8(self.place), 16);
    }
};
template <D3DRESOURCETYPE Type> void fill(Cpu *c)
{
    GuestFill user = {argument(c, 1), argument(c, 2), guest_alloc(48)};
    const HRESULT hr = kit_d3dx_fill(static_cast<IDirect3DBaseTexture9 *>(d3d9_object(argument(c, 0))), Type, user.function ? GuestFill::call : nullptr, &user);
    guest_free(user.place);
    finish(c, static_cast<uint32_t>(hr), 3);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}

BRIDGE_TABLE(guest_bridge_d3dx_pictures) {
    {"D3DXGetImageInfoFromResourceA", from_resource<image_info_A>}, {"D3DXGetImageInfoFromResourceW", from_resource<image_info_W>},
    {"D3DXLoadSurfaceFromResourceA", from_resource<surface_A>}, {"D3DXLoadSurfaceFromResourceW", from_resource<surface_W>},
    {"D3DXLoadVolumeFromResourceA", from_resource<volume_A>}, {"D3DXLoadVolumeFromResourceW", from_resource<volume_W>},
    {"D3DXCreateTextureFromResourceA", from_resource<texture_A>}, {"D3DXCreateTextureFromResourceW", from_resource<texture_W>},
    {"D3DXCreateTextureFromResourceExA", from_resource<texture_ex_A>}, {"D3DXCreateTextureFromResourceExW", from_resource<texture_ex_W>},
    {"D3DXCreateCubeTextureFromResourceA", from_resource<cube_A>}, {"D3DXCreateCubeTextureFromResourceW", from_resource<cube_W>},
    {"D3DXCreateCubeTextureFromResourceExA", from_resource<cube_ex_A>}, {"D3DXCreateCubeTextureFromResourceExW", from_resource<cube_ex_W>},
    {"D3DXCreateVolumeTextureFromResourceA", from_resource<volume_texture_A>}, {"D3DXCreateVolumeTextureFromResourceW", from_resource<volume_texture_W>},
    {"D3DXCreateVolumeTextureFromResourceExA", from_resource<volume_texture_ex_A>}, {"D3DXCreateVolumeTextureFromResourceExW", from_resource<volume_texture_ex_W>},
    {"D3DXCreateEffectFromResourceA", from_resource<effect_A>}, {"D3DXCreateEffectFromResourceW", from_resource<effect_W>},
    {"D3DXCreateEffectFromResourceExA", from_resource<effect_ex_A>}, {"D3DXCreateEffectFromResourceExW", from_resource<effect_ex_W>},
    {"D3DXCompileShaderFromResourceA", from_resource<shader_A>}, {"D3DXCompileShaderFromResourceW", from_resource<shader_W>},
    {"D3DXAssembleShaderFromResourceA", from_resource<assembled_A>}, {"D3DXAssembleShaderFromResourceW", from_resource<assembled_W>},
    {"D3DXPreprocessShaderFromResourceA", from_resource<preprocessed_A>}, {"D3DXPreprocessShaderFromResourceW", from_resource<preprocessed_W>},
    {"D3DXFillTexture", fill<D3DRTYPE_TEXTURE>}, {"D3DXFillCubeTexture", fill<D3DRTYPE_CUBETEXTURE>}, {"D3DXFillVolumeTexture", fill<D3DRTYPE_VOLUMETEXTURE>},
    CALL(D3DXSaveVolumeToFileA), CALL(D3DXSaveVolumeToFileW), CALL(D3DXSaveVolumeToFileInMemory),
    CALL(D3DXCreateRenderToSurface), CALL(D3DXCreateRenderToEnvMap),

    UNKNOWN(ID3DXRenderToSurface), METHOD(ID3DXRenderToSurface, GetDevice), METHOD(ID3DXRenderToSurface, GetDesc), METHOD(ID3DXRenderToSurface, BeginScene),
    METHOD(ID3DXRenderToSurface, EndScene), METHOD(ID3DXRenderToSurface, OnLostDevice), METHOD(ID3DXRenderToSurface, OnResetDevice),
    UNKNOWN(ID3DXRenderToEnvMap), METHOD(ID3DXRenderToEnvMap, GetDevice), METHOD(ID3DXRenderToEnvMap, GetDesc), METHOD(ID3DXRenderToEnvMap, BeginCube),
    METHOD(ID3DXRenderToEnvMap, BeginSphere), METHOD(ID3DXRenderToEnvMap, BeginHemisphere), METHOD(ID3DXRenderToEnvMap, BeginParabolic), METHOD(ID3DXRenderToEnvMap, Face),
    METHOD(ID3DXRenderToEnvMap, End), METHOD(ID3DXRenderToEnvMap, OnLostDevice), METHOD(ID3DXRenderToEnvMap, OnResetDevice),
    {nullptr, nullptr},
};
