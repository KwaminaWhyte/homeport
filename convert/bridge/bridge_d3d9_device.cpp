// Direct3D 9 devices, state blocks and swap chains for converted games.
#include "bridge_d3d9.h"
#include "../../kit/src/window/pace.h"

namespace {

void bridge_IDirect3DDevice9_GetCreationParameters(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    D3DDEVICE_CREATION_PARAMETERS made = {};
    HRESULT hr = device->GetCreationParameters(out ? &made : nullptr);
    if (SUCCEEDED(hr) && out) {
        M32(out + 0) = made.AdapterOrdinal, M32(out + 4) = static_cast<uint32_t>(made.DeviceType);
        M32(out + 8) = made.hFocusWindow ? number_of(made.hFocusWindow) : 0, M32(out + 12) = made.BehaviorFlags;
    }
    finish_method(c, static_cast<uint32_t>(hr), 1);
}
void bridge_IDirect3DDevice9Ex_GetCreationParameters(Cpu *c) { bridge_IDirect3DDevice9_GetCreationParameters(c); }
void bridge_IDirect3DDevice9_CreateAdditionalSwapChain(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 1), out = argument(c, 2);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    IDirect3DSwapChain9 *chain = nullptr;
    HRESULT hr = device->CreateAdditionalSwapChain(params_at ? &params : nullptr, out ? &chain : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    if (out) M32(out) = wrap_d3d9(chain, "IDirect3DSwapChain9");
    finish_method(c, static_cast<uint32_t>(hr), 2);
}
void bridge_IDirect3DDevice9Ex_CreateAdditionalSwapChain(Cpu *c) { bridge_IDirect3DDevice9_CreateAdditionalSwapChain(c); }
void bridge_IDirect3DDevice9_Reset(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 1);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    HRESULT hr = device->Reset(params_at ? &params : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    finish_method(c, static_cast<uint32_t>(hr), 1);
}
void bridge_IDirect3DDevice9Ex_Reset(Cpu *c) { bridge_IDirect3DDevice9_Reset(c); }
void bridge_IDirect3DDevice9_Present(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    auto *src = argument(c, 1) ? pointer<const RECT>(argument(c, 1)) : nullptr;
    auto *dst = argument(c, 2) ? pointer<const RECT>(argument(c, 2)) : nullptr;
    HWND window = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    HRESULT hr = device->Present(src, dst, window, nullptr);
    kit_pace_rest(SUCCEEDED(hr));
    finish_method(c, static_cast<uint32_t>(hr), 4);
}
void bridge_IDirect3DDevice9Ex_Present(Cpu *c) { bridge_IDirect3DDevice9_Present(c); }
void bridge_IDirect3DDevice9Ex_PresentEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9Ex *>(d3d9_object(argument(c, 0)));
    auto *src = argument(c, 1) ? pointer<const RECT>(argument(c, 1)) : nullptr;
    auto *dst = argument(c, 2) ? pointer<const RECT>(argument(c, 2)) : nullptr;
    HWND window = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    HRESULT hr = device->PresentEx(src, dst, window, nullptr, argument(c, 5));
    kit_pace_rest(SUCCEEDED(hr));
    finish_method(c, static_cast<uint32_t>(hr), 5);
}
void bridge_IDirect3DDevice9_DrawRectPatch(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    auto *segments = argument(c, 2) ? pointer<const float>(argument(c, 2)) : nullptr;
    auto *info = argument(c, 3) ? pointer<const D3DRECTPATCH_INFO>(argument(c, 3)) : nullptr;
    HRESULT hr = device->DrawRectPatch(argument(c, 1), segments, info);
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3DDevice9Ex_DrawRectPatch(Cpu *c) { bridge_IDirect3DDevice9_DrawRectPatch(c); }
void bridge_IDirect3DDevice9_DrawTriPatch(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    auto *segments = argument(c, 2) ? pointer<const float>(argument(c, 2)) : nullptr;
    auto *info = argument(c, 3) ? pointer<const D3DTRIPATCH_INFO>(argument(c, 3)) : nullptr;
    HRESULT hr = device->DrawTriPatch(argument(c, 1), segments, info);
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3DDevice9Ex_DrawTriPatch(Cpu *c) { bridge_IDirect3DDevice9_DrawTriPatch(c); }
void bridge_IDirect3DDevice9Ex_CheckResourceResidency(Cpu *c)
{
    finish_method(c, static_cast<uint32_t>(S_OK), 2);
}
void bridge_IDirect3DDevice9Ex_ResetEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9Ex *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 1);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    D3DDISPLAYMODEEX *mode = argument(c, 2) ? pointer<D3DDISPLAYMODEEX>(argument(c, 2)) : nullptr;
    HRESULT hr = device->ResetEx(params_at ? &params : nullptr, mode);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    finish_method(c, static_cast<uint32_t>(hr), 2);
}
void bridge_IDirect3DSwapChain9_Present(Cpu *c)
{
    auto *chain = static_cast<IDirect3DSwapChain9 *>(d3d9_object(argument(c, 0)));
    auto *src = argument(c, 1) ? pointer<const RECT>(argument(c, 1)) : nullptr;
    auto *dst = argument(c, 2) ? pointer<const RECT>(argument(c, 2)) : nullptr;
    HWND window = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    HRESULT hr = chain->Present(src, dst, window, nullptr, argument(c, 5));
    kit_pace_rest(SUCCEEDED(hr));
    finish_method(c, static_cast<uint32_t>(hr), 5);
}
void bridge_IDirect3DSwapChain9Ex_Present(Cpu *c) { bridge_IDirect3DSwapChain9_Present(c); }
void bridge_IDirect3DSwapChain9_GetPresentParameters(Cpu *c)
{
    auto *chain = static_cast<IDirect3DSwapChain9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    D3DPRESENT_PARAMETERS params = {};
    HRESULT hr = chain->GetPresentParameters(out ? &params : nullptr);
    if (SUCCEEDED(hr)) write_present(out, params);
    finish_method(c, static_cast<uint32_t>(hr), 1);
}
void bridge_IDirect3DSwapChain9Ex_GetPresentParameters(Cpu *c) { bridge_IDirect3DSwapChain9_GetPresentParameters(c); }
void bridge_IDirect3DSwapChain9Ex_GetPresentStats(Cpu *c)
{
    auto *chain = static_cast<IDirect3DSwapChain9Ex *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    D3DPRESENTSTATS stats = {};
    HRESULT hr = chain->GetPresentStats(out ? &stats : nullptr);
    if (SUCCEEDED(hr) && out) {
        M32(out + 0) = stats.PresentCount, M32(out + 4) = stats.PresentRefreshCount, M32(out + 8) = stats.SyncRefreshCount;
        uint64_t qpc = static_cast<uint64_t>(stats.SyncQPCTime.QuadPart), gpu = static_cast<uint64_t>(stats.SyncGPUTime.QuadPart);
        M32(out + 12) = static_cast<uint32_t>(qpc), M32(out + 16) = static_cast<uint32_t>(qpc >> 32);
        M32(out + 20) = static_cast<uint32_t>(gpu), M32(out + 24) = static_cast<uint32_t>(gpu >> 32);
    }
    finish_method(c, static_cast<uint32_t>(hr), 1);
}

} // namespace

BRIDGE_TABLE(guest_bridge_d3d9_device) {
    // IDirect3DDevice9
    { "IDirect3DDevice9::QueryInterface", com_query },
    { "IDirect3DDevice9::AddRef", com_addref },
    { "IDirect3DDevice9::Release", com_release },
    { "IDirect3DDevice9::TestCooperativeLevel", method<3, HRESULT> },
    { "IDirect3DDevice9::GetAvailableTextureMem", method<4, UINT> },
    { "IDirect3DDevice9::EvictManagedResources", method<5, HRESULT> },
    { "IDirect3DDevice9::GetDirect3D", method<6, HRESULT, Out<Name_IDirect3D9>> },
    { "IDirect3DDevice9::GetDeviceCaps", method<7, HRESULT, Place> },
    { "IDirect3DDevice9::GetDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3DDevice9::GetCreationParameters", bridge_IDirect3DDevice9_GetCreationParameters },
    { "IDirect3DDevice9::SetCursorProperties", method<10, HRESULT, UINT, UINT, Object> },
    { "IDirect3DDevice9::SetCursorPosition", method<11, void, int, int, DWORD> },
    { "IDirect3DDevice9::ShowCursor", method<12, BOOL, BOOL> },
    { "IDirect3DDevice9::CreateAdditionalSwapChain", bridge_IDirect3DDevice9_CreateAdditionalSwapChain },
    { "IDirect3DDevice9::GetSwapChain", method<14, HRESULT, UINT, Out<Name_IDirect3DSwapChain9>> },
    { "IDirect3DDevice9::GetNumberOfSwapChains", method<15, UINT> },
    { "IDirect3DDevice9::Reset", bridge_IDirect3DDevice9_Reset },
    { "IDirect3DDevice9::Present", bridge_IDirect3DDevice9_Present },
    { "IDirect3DDevice9::GetBackBuffer", method<18, HRESULT, UINT, UINT, D3DBACKBUFFER_TYPE, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9::GetRasterStatus", method<19, HRESULT, UINT, Place> },
    { "IDirect3DDevice9::SetDialogBoxMode", method<20, HRESULT, BOOL> },
    { "IDirect3DDevice9::SetGammaRamp", method<21, void, UINT, DWORD, Place> },
    { "IDirect3DDevice9::GetGammaRamp", method<22, void, UINT, Place> },
    { "IDirect3DDevice9::CreateTexture", method<23, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DTexture9>, SharedOut> },
    { "IDirect3DDevice9::CreateVolumeTexture", method<24, HRESULT, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DVolumeTexture9>, SharedOut> },
    { "IDirect3DDevice9::CreateCubeTexture", method<25, HRESULT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DCubeTexture9>, SharedOut> },
    { "IDirect3DDevice9::CreateVertexBuffer", method<26, HRESULT, UINT, DWORD, DWORD, D3DPOOL, Out<Name_IDirect3DVertexBuffer9>, SharedOut> },
    { "IDirect3DDevice9::CreateIndexBuffer", method<27, HRESULT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DIndexBuffer9>, SharedOut> },
    { "IDirect3DDevice9::CreateRenderTarget", method<28, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9::CreateDepthStencilSurface", method<29, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9::UpdateSurface", method<30, HRESULT, Object, Place, Object, Place> },
    { "IDirect3DDevice9::UpdateTexture", method<31, HRESULT, Object, Object> },
    { "IDirect3DDevice9::GetRenderTargetData", method<32, HRESULT, Object, Object> },
    { "IDirect3DDevice9::GetFrontBufferData", method<33, HRESULT, UINT, Object> },
    { "IDirect3DDevice9::StretchRect", method<34, HRESULT, Object, Place, Object, Place, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DDevice9::ColorFill", method<35, HRESULT, Object, Place, D3DCOLOR> },
    { "IDirect3DDevice9::CreateOffscreenPlainSurface", method<36, HRESULT, UINT, UINT, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9::SetRenderTarget", method<37, HRESULT, DWORD, Object> },
    { "IDirect3DDevice9::GetRenderTarget", method<38, HRESULT, DWORD, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9::SetDepthStencilSurface", method<39, HRESULT, Object> },
    { "IDirect3DDevice9::GetDepthStencilSurface", method<40, HRESULT, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9::BeginScene", method<41, HRESULT> },
    { "IDirect3DDevice9::EndScene", method<42, HRESULT> },
    { "IDirect3DDevice9::Clear", method<43, HRESULT, DWORD, Place, DWORD, D3DCOLOR, float, DWORD> },
    { "IDirect3DDevice9::SetTransform", method<44, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9::GetTransform", method<45, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9::MultiplyTransform", method<46, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9::SetViewport", method<47, HRESULT, Place> },
    { "IDirect3DDevice9::GetViewport", method<48, HRESULT, Place> },
    { "IDirect3DDevice9::SetMaterial", method<49, HRESULT, Place> },
    { "IDirect3DDevice9::GetMaterial", method<50, HRESULT, Place> },
    { "IDirect3DDevice9::SetLight", method<51, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9::GetLight", method<52, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9::LightEnable", method<53, HRESULT, DWORD, BOOL> },
    { "IDirect3DDevice9::GetLightEnable", method<54, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9::SetClipPlane", method<55, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9::GetClipPlane", method<56, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9::SetRenderState", method<57, HRESULT, D3DRENDERSTATETYPE, DWORD> },
    { "IDirect3DDevice9::GetRenderState", method<58, HRESULT, D3DRENDERSTATETYPE, Place> },
    { "IDirect3DDevice9::CreateStateBlock", method<59, HRESULT, D3DSTATEBLOCKTYPE, Out<Name_IDirect3DStateBlock9>> },
    { "IDirect3DDevice9::BeginStateBlock", method<60, HRESULT> },
    { "IDirect3DDevice9::EndStateBlock", method<61, HRESULT, Out<Name_IDirect3DStateBlock9>> },
    { "IDirect3DDevice9::SetClipStatus", method<62, HRESULT, Place> },
    { "IDirect3DDevice9::GetClipStatus", method<63, HRESULT, Place> },
    { "IDirect3DDevice9::GetTexture", method<64, HRESULT, DWORD, Out<Name_IDirect3DBaseTexture9>> },
    { "IDirect3DDevice9::SetTexture", method<65, HRESULT, DWORD, Object> },
    { "IDirect3DDevice9::GetTextureStageState", method<66, HRESULT, DWORD, D3DTEXTURESTAGESTATETYPE, Place> },
    { "IDirect3DDevice9::SetTextureStageState", method<67, HRESULT, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD> },
    { "IDirect3DDevice9::GetSamplerState", method<68, HRESULT, DWORD, D3DSAMPLERSTATETYPE, Place> },
    { "IDirect3DDevice9::SetSamplerState", method<69, HRESULT, DWORD, D3DSAMPLERSTATETYPE, DWORD> },
    { "IDirect3DDevice9::ValidateDevice", method<70, HRESULT, Place> },
    { "IDirect3DDevice9::SetPaletteEntries", method<71, HRESULT, UINT, Place> },
    { "IDirect3DDevice9::GetPaletteEntries", method<72, HRESULT, UINT, Place> },
    { "IDirect3DDevice9::SetCurrentTexturePalette", method<73, HRESULT, UINT> },
    { "IDirect3DDevice9::GetCurrentTexturePalette", method<74, HRESULT, Place> },
    { "IDirect3DDevice9::SetScissorRect", method<75, HRESULT, Place> },
    { "IDirect3DDevice9::GetScissorRect", method<76, HRESULT, Place> },
    { "IDirect3DDevice9::SetSoftwareVertexProcessing", method<77, HRESULT, BOOL> },
    { "IDirect3DDevice9::GetSoftwareVertexProcessing", method<78, BOOL> },
    { "IDirect3DDevice9::SetNPatchMode", method<79, HRESULT, float> },
    { "IDirect3DDevice9::GetNPatchMode", method<80, float> },
    { "IDirect3DDevice9::DrawPrimitive", method<81, HRESULT, D3DPRIMITIVETYPE, UINT, UINT> },
    { "IDirect3DDevice9::DrawIndexedPrimitive", method<82, HRESULT, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT> },
    { "IDirect3DDevice9::DrawPrimitiveUP", method<83, HRESULT, D3DPRIMITIVETYPE, UINT, Place, UINT> },
    { "IDirect3DDevice9::DrawIndexedPrimitiveUP", method<84, HRESULT, D3DPRIMITIVETYPE, UINT, UINT, UINT, Place, D3DFORMAT, Place, UINT> },
    { "IDirect3DDevice9::ProcessVertices", method<85, HRESULT, UINT, UINT, UINT, Object, Object, DWORD> },
    { "IDirect3DDevice9::CreateVertexDeclaration", method<86, HRESULT, Place, Out<Name_IDirect3DVertexDeclaration9>> },
    { "IDirect3DDevice9::SetVertexDeclaration", method<87, HRESULT, Object> },
    { "IDirect3DDevice9::GetVertexDeclaration", method<88, HRESULT, Out<Name_IDirect3DVertexDeclaration9>> },
    { "IDirect3DDevice9::SetFVF", method<89, HRESULT, DWORD> },
    { "IDirect3DDevice9::GetFVF", method<90, HRESULT, Place> },
    { "IDirect3DDevice9::CreateVertexShader", method<91, HRESULT, Place, Out<Name_IDirect3DVertexShader9>> },
    { "IDirect3DDevice9::SetVertexShader", method<92, HRESULT, Object> },
    { "IDirect3DDevice9::GetVertexShader", method<93, HRESULT, Out<Name_IDirect3DVertexShader9>> },
    { "IDirect3DDevice9::SetVertexShaderConstantF", method<94, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetVertexShaderConstantF", method<95, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::SetVertexShaderConstantI", method<96, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetVertexShaderConstantI", method<97, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::SetVertexShaderConstantB", method<98, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetVertexShaderConstantB", method<99, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::SetStreamSource", method<100, HRESULT, UINT, Object, UINT, UINT> },
    { "IDirect3DDevice9::GetStreamSource", method<101, HRESULT, UINT, Out<Name_IDirect3DVertexBuffer9>, Place, Place> },
    { "IDirect3DDevice9::SetStreamSourceFreq", method<102, HRESULT, UINT, UINT> },
    { "IDirect3DDevice9::GetStreamSourceFreq", method<103, HRESULT, UINT, Place> },
    { "IDirect3DDevice9::SetIndices", method<104, HRESULT, Object> },
    { "IDirect3DDevice9::GetIndices", method<105, HRESULT, Out<Name_IDirect3DIndexBuffer9>> },
    { "IDirect3DDevice9::CreatePixelShader", method<106, HRESULT, Place, Out<Name_IDirect3DPixelShader9>> },
    { "IDirect3DDevice9::SetPixelShader", method<107, HRESULT, Object> },
    { "IDirect3DDevice9::GetPixelShader", method<108, HRESULT, Out<Name_IDirect3DPixelShader9>> },
    { "IDirect3DDevice9::SetPixelShaderConstantF", method<109, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetPixelShaderConstantF", method<110, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::SetPixelShaderConstantI", method<111, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetPixelShaderConstantI", method<112, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::SetPixelShaderConstantB", method<113, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::GetPixelShaderConstantB", method<114, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9::DrawRectPatch", bridge_IDirect3DDevice9_DrawRectPatch },
    { "IDirect3DDevice9::DrawTriPatch", bridge_IDirect3DDevice9_DrawTriPatch },
    { "IDirect3DDevice9::DeletePatch", method<117, HRESULT, UINT> },
    { "IDirect3DDevice9::CreateQuery", method<118, HRESULT, D3DQUERYTYPE, Out<Name_IDirect3DQuery9>> },
    // IDirect3DDevice9Ex
    { "IDirect3DDevice9Ex::QueryInterface", com_query },
    { "IDirect3DDevice9Ex::AddRef", com_addref },
    { "IDirect3DDevice9Ex::Release", com_release },
    { "IDirect3DDevice9Ex::TestCooperativeLevel", method<3, HRESULT> },
    { "IDirect3DDevice9Ex::GetAvailableTextureMem", method<4, UINT> },
    { "IDirect3DDevice9Ex::EvictManagedResources", method<5, HRESULT> },
    { "IDirect3DDevice9Ex::GetDirect3D", method<6, HRESULT, Out<Name_IDirect3D9>> },
    { "IDirect3DDevice9Ex::GetDeviceCaps", method<7, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3DDevice9Ex::GetCreationParameters", bridge_IDirect3DDevice9Ex_GetCreationParameters },
    { "IDirect3DDevice9Ex::SetCursorProperties", method<10, HRESULT, UINT, UINT, Object> },
    { "IDirect3DDevice9Ex::SetCursorPosition", method<11, void, int, int, DWORD> },
    { "IDirect3DDevice9Ex::ShowCursor", method<12, BOOL, BOOL> },
    { "IDirect3DDevice9Ex::CreateAdditionalSwapChain", bridge_IDirect3DDevice9Ex_CreateAdditionalSwapChain },
    { "IDirect3DDevice9Ex::GetSwapChain", method<14, HRESULT, UINT, Out<Name_IDirect3DSwapChain9>> },
    { "IDirect3DDevice9Ex::GetNumberOfSwapChains", method<15, UINT> },
    { "IDirect3DDevice9Ex::Reset", bridge_IDirect3DDevice9Ex_Reset },
    { "IDirect3DDevice9Ex::Present", bridge_IDirect3DDevice9Ex_Present },
    { "IDirect3DDevice9Ex::GetBackBuffer", method<18, HRESULT, UINT, UINT, D3DBACKBUFFER_TYPE, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9Ex::GetRasterStatus", method<19, HRESULT, UINT, Place> },
    { "IDirect3DDevice9Ex::SetDialogBoxMode", method<20, HRESULT, BOOL> },
    { "IDirect3DDevice9Ex::SetGammaRamp", method<21, void, UINT, DWORD, Place> },
    { "IDirect3DDevice9Ex::GetGammaRamp", method<22, void, UINT, Place> },
    { "IDirect3DDevice9Ex::CreateTexture", method<23, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DTexture9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateVolumeTexture", method<24, HRESULT, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DVolumeTexture9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateCubeTexture", method<25, HRESULT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DCubeTexture9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateVertexBuffer", method<26, HRESULT, UINT, DWORD, DWORD, D3DPOOL, Out<Name_IDirect3DVertexBuffer9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateIndexBuffer", method<27, HRESULT, UINT, DWORD, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DIndexBuffer9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateRenderTarget", method<28, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9Ex::CreateDepthStencilSurface", method<29, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9Ex::UpdateSurface", method<30, HRESULT, Object, Place, Object, Place> },
    { "IDirect3DDevice9Ex::UpdateTexture", method<31, HRESULT, Object, Object> },
    { "IDirect3DDevice9Ex::GetRenderTargetData", method<32, HRESULT, Object, Object> },
    { "IDirect3DDevice9Ex::GetFrontBufferData", method<33, HRESULT, UINT, Object> },
    { "IDirect3DDevice9Ex::StretchRect", method<34, HRESULT, Object, Place, Object, Place, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DDevice9Ex::ColorFill", method<35, HRESULT, Object, Place, D3DCOLOR> },
    { "IDirect3DDevice9Ex::CreateOffscreenPlainSurface", method<36, HRESULT, UINT, UINT, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DSurface9>, SharedOut> },
    { "IDirect3DDevice9Ex::SetRenderTarget", method<37, HRESULT, DWORD, Object> },
    { "IDirect3DDevice9Ex::GetRenderTarget", method<38, HRESULT, DWORD, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9Ex::SetDepthStencilSurface", method<39, HRESULT, Object> },
    { "IDirect3DDevice9Ex::GetDepthStencilSurface", method<40, HRESULT, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DDevice9Ex::BeginScene", method<41, HRESULT> },
    { "IDirect3DDevice9Ex::EndScene", method<42, HRESULT> },
    { "IDirect3DDevice9Ex::Clear", method<43, HRESULT, DWORD, Place, DWORD, D3DCOLOR, float, DWORD> },
    { "IDirect3DDevice9Ex::SetTransform", method<44, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9Ex::GetTransform", method<45, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9Ex::MultiplyTransform", method<46, HRESULT, D3DTRANSFORMSTATETYPE, Place> },
    { "IDirect3DDevice9Ex::SetViewport", method<47, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetViewport", method<48, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetMaterial", method<49, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetMaterial", method<50, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetLight", method<51, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9Ex::GetLight", method<52, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9Ex::LightEnable", method<53, HRESULT, DWORD, BOOL> },
    { "IDirect3DDevice9Ex::GetLightEnable", method<54, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9Ex::SetClipPlane", method<55, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9Ex::GetClipPlane", method<56, HRESULT, DWORD, Place> },
    { "IDirect3DDevice9Ex::SetRenderState", method<57, HRESULT, D3DRENDERSTATETYPE, DWORD> },
    { "IDirect3DDevice9Ex::GetRenderState", method<58, HRESULT, D3DRENDERSTATETYPE, Place> },
    { "IDirect3DDevice9Ex::CreateStateBlock", method<59, HRESULT, D3DSTATEBLOCKTYPE, Out<Name_IDirect3DStateBlock9>> },
    { "IDirect3DDevice9Ex::BeginStateBlock", method<60, HRESULT> },
    { "IDirect3DDevice9Ex::EndStateBlock", method<61, HRESULT, Out<Name_IDirect3DStateBlock9>> },
    { "IDirect3DDevice9Ex::SetClipStatus", method<62, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetClipStatus", method<63, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetTexture", method<64, HRESULT, DWORD, Out<Name_IDirect3DBaseTexture9>> },
    { "IDirect3DDevice9Ex::SetTexture", method<65, HRESULT, DWORD, Object> },
    { "IDirect3DDevice9Ex::GetTextureStageState", method<66, HRESULT, DWORD, D3DTEXTURESTAGESTATETYPE, Place> },
    { "IDirect3DDevice9Ex::SetTextureStageState", method<67, HRESULT, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD> },
    { "IDirect3DDevice9Ex::GetSamplerState", method<68, HRESULT, DWORD, D3DSAMPLERSTATETYPE, Place> },
    { "IDirect3DDevice9Ex::SetSamplerState", method<69, HRESULT, DWORD, D3DSAMPLERSTATETYPE, DWORD> },
    { "IDirect3DDevice9Ex::ValidateDevice", method<70, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetPaletteEntries", method<71, HRESULT, UINT, Place> },
    { "IDirect3DDevice9Ex::GetPaletteEntries", method<72, HRESULT, UINT, Place> },
    { "IDirect3DDevice9Ex::SetCurrentTexturePalette", method<73, HRESULT, UINT> },
    { "IDirect3DDevice9Ex::GetCurrentTexturePalette", method<74, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetScissorRect", method<75, HRESULT, Place> },
    { "IDirect3DDevice9Ex::GetScissorRect", method<76, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetSoftwareVertexProcessing", method<77, HRESULT, BOOL> },
    { "IDirect3DDevice9Ex::GetSoftwareVertexProcessing", method<78, BOOL> },
    { "IDirect3DDevice9Ex::SetNPatchMode", method<79, HRESULT, float> },
    { "IDirect3DDevice9Ex::GetNPatchMode", method<80, float> },
    { "IDirect3DDevice9Ex::DrawPrimitive", method<81, HRESULT, D3DPRIMITIVETYPE, UINT, UINT> },
    { "IDirect3DDevice9Ex::DrawIndexedPrimitive", method<82, HRESULT, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT> },
    { "IDirect3DDevice9Ex::DrawPrimitiveUP", method<83, HRESULT, D3DPRIMITIVETYPE, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::DrawIndexedPrimitiveUP", method<84, HRESULT, D3DPRIMITIVETYPE, UINT, UINT, UINT, Place, D3DFORMAT, Place, UINT> },
    { "IDirect3DDevice9Ex::ProcessVertices", method<85, HRESULT, UINT, UINT, UINT, Object, Object, DWORD> },
    { "IDirect3DDevice9Ex::CreateVertexDeclaration", method<86, HRESULT, Place, Out<Name_IDirect3DVertexDeclaration9>> },
    { "IDirect3DDevice9Ex::SetVertexDeclaration", method<87, HRESULT, Object> },
    { "IDirect3DDevice9Ex::GetVertexDeclaration", method<88, HRESULT, Out<Name_IDirect3DVertexDeclaration9>> },
    { "IDirect3DDevice9Ex::SetFVF", method<89, HRESULT, DWORD> },
    { "IDirect3DDevice9Ex::GetFVF", method<90, HRESULT, Place> },
    { "IDirect3DDevice9Ex::CreateVertexShader", method<91, HRESULT, Place, Out<Name_IDirect3DVertexShader9>> },
    { "IDirect3DDevice9Ex::SetVertexShader", method<92, HRESULT, Object> },
    { "IDirect3DDevice9Ex::GetVertexShader", method<93, HRESULT, Out<Name_IDirect3DVertexShader9>> },
    { "IDirect3DDevice9Ex::SetVertexShaderConstantF", method<94, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetVertexShaderConstantF", method<95, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::SetVertexShaderConstantI", method<96, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetVertexShaderConstantI", method<97, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::SetVertexShaderConstantB", method<98, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetVertexShaderConstantB", method<99, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::SetStreamSource", method<100, HRESULT, UINT, Object, UINT, UINT> },
    { "IDirect3DDevice9Ex::GetStreamSource", method<101, HRESULT, UINT, Out<Name_IDirect3DVertexBuffer9>, Place, Place> },
    { "IDirect3DDevice9Ex::SetStreamSourceFreq", method<102, HRESULT, UINT, UINT> },
    { "IDirect3DDevice9Ex::GetStreamSourceFreq", method<103, HRESULT, UINT, Place> },
    { "IDirect3DDevice9Ex::SetIndices", method<104, HRESULT, Object> },
    { "IDirect3DDevice9Ex::GetIndices", method<105, HRESULT, Out<Name_IDirect3DIndexBuffer9>> },
    { "IDirect3DDevice9Ex::CreatePixelShader", method<106, HRESULT, Place, Out<Name_IDirect3DPixelShader9>> },
    { "IDirect3DDevice9Ex::SetPixelShader", method<107, HRESULT, Object> },
    { "IDirect3DDevice9Ex::GetPixelShader", method<108, HRESULT, Out<Name_IDirect3DPixelShader9>> },
    { "IDirect3DDevice9Ex::SetPixelShaderConstantF", method<109, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetPixelShaderConstantF", method<110, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::SetPixelShaderConstantI", method<111, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetPixelShaderConstantI", method<112, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::SetPixelShaderConstantB", method<113, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::GetPixelShaderConstantB", method<114, HRESULT, UINT, Place, UINT> },
    { "IDirect3DDevice9Ex::DrawRectPatch", bridge_IDirect3DDevice9Ex_DrawRectPatch },
    { "IDirect3DDevice9Ex::DrawTriPatch", bridge_IDirect3DDevice9Ex_DrawTriPatch },
    { "IDirect3DDevice9Ex::DeletePatch", method<117, HRESULT, UINT> },
    { "IDirect3DDevice9Ex::CreateQuery", method<118, HRESULT, D3DQUERYTYPE, Out<Name_IDirect3DQuery9>> },
    { "IDirect3DDevice9Ex::SetConvolutionMonoKernel", method<119, HRESULT, UINT, UINT, Place, Place> },
    { "IDirect3DDevice9Ex::ComposeRects", method<120, HRESULT, Object, Object, Object, UINT, Object, D3DCOMPOSERECTSOP, int, int> },
    { "IDirect3DDevice9Ex::PresentEx", bridge_IDirect3DDevice9Ex_PresentEx },
    { "IDirect3DDevice9Ex::GetGPUThreadPriority", method<122, HRESULT, Place> },
    { "IDirect3DDevice9Ex::SetGPUThreadPriority", method<123, HRESULT, INT> },
    { "IDirect3DDevice9Ex::WaitForVBlank", method<124, HRESULT, UINT> },
    { "IDirect3DDevice9Ex::CheckResourceResidency", bridge_IDirect3DDevice9Ex_CheckResourceResidency },
    { "IDirect3DDevice9Ex::SetMaximumFrameLatency", method<126, HRESULT, UINT> },
    { "IDirect3DDevice9Ex::GetMaximumFrameLatency", method<127, HRESULT, Place> },
    { "IDirect3DDevice9Ex::CheckDeviceState", method<128, HRESULT, WindowHandle> },
    { "IDirect3DDevice9Ex::CreateRenderTargetEx", method<129, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut, DWORD> },
    { "IDirect3DDevice9Ex::CreateOffscreenPlainSurfaceEx", method<130, HRESULT, UINT, UINT, D3DFORMAT, D3DPOOL, Out<Name_IDirect3DSurface9>, SharedOut, DWORD> },
    { "IDirect3DDevice9Ex::CreateDepthStencilSurfaceEx", method<131, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, Out<Name_IDirect3DSurface9>, SharedOut, DWORD> },
    { "IDirect3DDevice9Ex::ResetEx", bridge_IDirect3DDevice9Ex_ResetEx },
    { "IDirect3DDevice9Ex::GetDisplayModeEx", method<133, HRESULT, UINT, Place, Place> },
    // IDirect3DStateBlock9
    { "IDirect3DStateBlock9::QueryInterface", com_query },
    { "IDirect3DStateBlock9::AddRef", com_addref },
    { "IDirect3DStateBlock9::Release", com_release },
    { "IDirect3DStateBlock9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DStateBlock9::Capture", method<4, HRESULT> },
    { "IDirect3DStateBlock9::Apply", method<5, HRESULT> },
    // IDirect3DSwapChain9
    { "IDirect3DSwapChain9::QueryInterface", com_query },
    { "IDirect3DSwapChain9::AddRef", com_addref },
    { "IDirect3DSwapChain9::Release", com_release },
    { "IDirect3DSwapChain9::Present", bridge_IDirect3DSwapChain9_Present },
    { "IDirect3DSwapChain9::GetFrontBufferData", method<4, HRESULT, Object> },
    { "IDirect3DSwapChain9::GetBackBuffer", method<5, HRESULT, UINT, D3DBACKBUFFER_TYPE, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DSwapChain9::GetRasterStatus", method<6, HRESULT, Place> },
    { "IDirect3DSwapChain9::GetDisplayMode", method<7, HRESULT, Place> },
    { "IDirect3DSwapChain9::GetDevice", method<8, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DSwapChain9::GetPresentParameters", bridge_IDirect3DSwapChain9_GetPresentParameters },
    // IDirect3DSwapChain9Ex
    { "IDirect3DSwapChain9Ex::QueryInterface", com_query },
    { "IDirect3DSwapChain9Ex::AddRef", com_addref },
    { "IDirect3DSwapChain9Ex::Release", com_release },
    { "IDirect3DSwapChain9Ex::Present", bridge_IDirect3DSwapChain9Ex_Present },
    { "IDirect3DSwapChain9Ex::GetFrontBufferData", method<4, HRESULT, Object> },
    { "IDirect3DSwapChain9Ex::GetBackBuffer", method<5, HRESULT, UINT, D3DBACKBUFFER_TYPE, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DSwapChain9Ex::GetRasterStatus", method<6, HRESULT, Place> },
    { "IDirect3DSwapChain9Ex::GetDisplayMode", method<7, HRESULT, Place> },
    { "IDirect3DSwapChain9Ex::GetDevice", method<8, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DSwapChain9Ex::GetPresentParameters", bridge_IDirect3DSwapChain9Ex_GetPresentParameters },
    { "IDirect3DSwapChain9Ex::GetLastPresentCount", method<10, HRESULT, Place> },
    { "IDirect3DSwapChain9Ex::GetPresentStats", bridge_IDirect3DSwapChain9Ex_GetPresentStats },
    { "IDirect3DSwapChain9Ex::GetDisplayModeEx", method<12, HRESULT, Place, Place> },
    {nullptr, nullptr},
};
