// Direct3D 8 for converted games: what d3d8.dll exports, adapters, devices and swap chains. D3DX 8 was only ever a static
// library, so it is in the program itself and needs no bridge.
#include "bridge_d3d8.h"
#include "../../kit/src/window/pace.h"

namespace {

void bridge_Direct3DCreate8(Cpu *c) { finish(c, d3d8_number(Direct3DCreate8(argument(c, 0)), "IDirect3D8"), 1); }
void bridge_DebugSetMute(Cpu *c)
{
    DebugSetMute();
    finish(c, 0, 0);
}
// The message is on the program's heap: it gives it to HeapFree.
void give_message(uint32_t to, char *message)
{
    if (to) M32(to) = message ? guest_copy(message, strlen(message) + 1) : 0;
    if (message) HeapFree(GetProcessHeap(), 0, message);
}
void bridge_ValidatePixelShader(Cpu *c)
{
    char *message = nullptr;
    HRESULT result = ValidatePixelShader(d3d8_place<DWORD>(argument(c, 0)), d3d8_place<D3DCAPS8>(argument(c, 1)), static_cast<BOOL>(argument(c, 2)), &message);
    give_message(argument(c, 3), message);
    finish(c, static_cast<uint32_t>(result), 4);
}
void bridge_ValidateVertexShader(Cpu *c)
{
    char *message = nullptr;
    HRESULT result = ValidateVertexShader(d3d8_place<DWORD>(argument(c, 0)), d3d8_place<DWORD>(argument(c, 1)), d3d8_place<D3DCAPS8>(argument(c, 2)),
                                          static_cast<BOOL>(argument(c, 3)), &message);
    give_message(argument(c, 4), message);
    finish(c, static_cast<uint32_t>(result), 5);
}

void GetAdapterMonitor(Cpu *c)
{
    HMONITOR monitor = d3d8_this<IDirect3D8>(c)->GetAdapterMonitor(argument(c, 1));
    finish_method(c, monitor ? number_of(monitor) : 0, 1);
}
void CreateDevice(Cpu *c)
{
    uint32_t parameters = argument(c, 5), out = argument(c, 6);
    D3DPRESENT_PARAMETERS host = d3d8_read_present(parameters);
    IDirect3DDevice8 *device = nullptr;
    HRESULT result = d3d8_this<IDirect3D8>(c)->CreateDevice(argument(c, 1), static_cast<D3DDEVTYPE>(argument(c, 2)), d3d8_window(argument(c, 3)), argument(c, 4),
                                                            parameters ? &host : nullptr, out ? &device : nullptr);
    if (SUCCEEDED(result)) d3d8_write_present(parameters, host);
    if (out) M32(out) = d3d8_number(device, "IDirect3DDevice8");
    finish_method(c, static_cast<uint32_t>(result), 6);
}

void device_GetCreationParameters(Cpu *c)
{
    uint32_t out = argument(c, 1);
    D3DDEVICE_CREATION_PARAMETERS made = {};
    HRESULT result = d3d8_this<IDirect3DDevice8>(c)->GetCreationParameters(out ? &made : nullptr);
    if (SUCCEEDED(result) && out) {
        M32(out) = made.AdapterOrdinal, M32(out + 4) = made.DeviceType;
        M32(out + 8) = made.hFocusWindow ? number_of(made.hFocusWindow) : 0, M32(out + 12) = made.BehaviorFlags;
    }
    finish_method(c, static_cast<uint32_t>(result), 1);
}
void device_CreateAdditionalSwapChain(Cpu *c)
{
    uint32_t parameters = argument(c, 1), out = argument(c, 2);
    D3DPRESENT_PARAMETERS host = d3d8_read_present(parameters);
    IDirect3DSwapChain8 *chain = nullptr;
    HRESULT result = d3d8_this<IDirect3DDevice8>(c)->CreateAdditionalSwapChain(parameters ? &host : nullptr, out ? &chain : nullptr);
    if (SUCCEEDED(result)) d3d8_write_present(parameters, host);
    if (out) M32(out) = d3d8_number(chain, "IDirect3DSwapChain8");
    finish_method(c, static_cast<uint32_t>(result), 2);
}
void device_Reset(Cpu *c)
{
    uint32_t parameters = argument(c, 1);
    D3DPRESENT_PARAMETERS host = d3d8_read_present(parameters);
    HRESULT result = d3d8_this<IDirect3DDevice8>(c)->Reset(parameters ? &host : nullptr);
    if (SUCCEEDED(result)) d3d8_write_present(parameters, host);
    finish_method(c, static_cast<uint32_t>(result), 1);
}
// The dirty region is only a hint, and its memory differs from the kit's.
template <class T> void present(Cpu *c)
{
    HRESULT result = d3d8_this<T>(c)->Present(d3d8_place<RECT>(argument(c, 1)), d3d8_place<RECT>(argument(c, 2)), d3d8_window(argument(c, 3)), nullptr);
    kit_pace_rest(SUCCEEDED(result));
    finish_method(c, static_cast<uint32_t>(result), 4);
}
void device_GetTexture(Cpu *c)
{
    uint32_t out = argument(c, 2);
    IDirect3DBaseTexture8 *texture = nullptr;
    HRESULT result = d3d8_this<IDirect3DDevice8>(c)->GetTexture(argument(c, 1), out ? &texture : nullptr);
    if (out) M32(out) = d3d8_texture_number(texture);
    finish_method(c, static_cast<uint32_t>(result), 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_d3d8_device) {
    {"Direct3DCreate8", bridge_Direct3DCreate8}, {"DebugSetMute", bridge_DebugSetMute},
    {"ValidatePixelShader", bridge_ValidatePixelShader}, {"ValidateVertexShader", bridge_ValidateVertexShader},
    // IDirect3D8
    {"IDirect3D8::QueryInterface", com_query},
    {"IDirect3D8::AddRef", com_addref},
    {"IDirect3D8::Release", com_release},
    {"IDirect3D8::RegisterSoftwareDevice", method<3, HRESULT, Place>},
    {"IDirect3D8::GetAdapterCount", method<4, DWORD>},
    {"IDirect3D8::GetAdapterIdentifier", method<5, HRESULT, DWORD, DWORD, Place>},
    {"IDirect3D8::GetAdapterModeCount", method<6, DWORD, DWORD>},
    {"IDirect3D8::EnumAdapterModes", method<7, HRESULT, DWORD, DWORD, Place>},
    {"IDirect3D8::GetAdapterDisplayMode", method<8, HRESULT, DWORD, Place>},
    {"IDirect3D8::CheckDeviceType", method<9, HRESULT, DWORD, DWORD, DWORD, DWORD, BOOL>},
    {"IDirect3D8::CheckDeviceFormat", method<10, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD>},
    {"IDirect3D8::CheckDeviceMultiSampleType", method<11, HRESULT, DWORD, DWORD, DWORD, BOOL, DWORD>},
    {"IDirect3D8::CheckDepthStencilMatch", method<12, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD>},
    {"IDirect3D8::GetDeviceCaps", method<13, HRESULT, DWORD, DWORD, Place>},
    {"IDirect3D8::GetAdapterMonitor", GetAdapterMonitor},
    {"IDirect3D8::CreateDevice", CreateDevice},
    // IDirect3DDevice8
    {"IDirect3DDevice8::QueryInterface", com_query},
    {"IDirect3DDevice8::AddRef", com_addref},
    {"IDirect3DDevice8::Release", com_release},
    {"IDirect3DDevice8::TestCooperativeLevel", method<3, HRESULT>},
    {"IDirect3DDevice8::GetAvailableTextureMem", method<4, DWORD>},
    {"IDirect3DDevice8::ResourceManagerDiscardBytes", method<5, HRESULT, DWORD>},
    {"IDirect3DDevice8::GetDirect3D", method<6, HRESULT, Out<Name_IDirect3D8>>},
    {"IDirect3DDevice8::GetDeviceCaps", method<7, HRESULT, Place>},
    {"IDirect3DDevice8::GetDisplayMode", method<8, HRESULT, Place>},
    {"IDirect3DDevice8::GetCreationParameters", device_GetCreationParameters},
    {"IDirect3DDevice8::SetCursorProperties", method<10, HRESULT, DWORD, DWORD, Object>},
    {"IDirect3DDevice8::SetCursorPosition", method<11, void, DWORD, DWORD, DWORD>},
    {"IDirect3DDevice8::ShowCursor", method<12, BOOL, BOOL>},
    {"IDirect3DDevice8::CreateAdditionalSwapChain", device_CreateAdditionalSwapChain},
    {"IDirect3DDevice8::Reset", device_Reset},
    {"IDirect3DDevice8::Present", present<IDirect3DDevice8>},
    {"IDirect3DDevice8::GetBackBuffer", method<16, HRESULT, DWORD, DWORD, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::GetRasterStatus", method<17, HRESULT, Place>},
    {"IDirect3DDevice8::SetGammaRamp", method<18, void, DWORD, Place>},
    {"IDirect3DDevice8::GetGammaRamp", method<19, void, Place>},
    {"IDirect3DDevice8::CreateTexture", method<20, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DTexture8>>},
    {"IDirect3DDevice8::CreateVolumeTexture", method<21, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DVolumeTexture8>>},
    {"IDirect3DDevice8::CreateCubeTexture", method<22, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DCubeTexture8>>},
    {"IDirect3DDevice8::CreateVertexBuffer", method<23, HRESULT, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DVertexBuffer8>>},
    {"IDirect3DDevice8::CreateIndexBuffer", method<24, HRESULT, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DIndexBuffer8>>},
    {"IDirect3DDevice8::CreateRenderTarget", method<25, HRESULT, DWORD, DWORD, DWORD, DWORD, BOOL, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::CreateDepthStencilSurface", method<26, HRESULT, DWORD, DWORD, DWORD, DWORD, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::CreateImageSurface", method<27, HRESULT, DWORD, DWORD, DWORD, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::CopyRects", method<28, HRESULT, Object, Place, DWORD, Object, Place>},
    {"IDirect3DDevice8::UpdateTexture", method<29, HRESULT, Object, Object>},
    {"IDirect3DDevice8::GetFrontBuffer", method<30, HRESULT, Object>},
    {"IDirect3DDevice8::SetRenderTarget", method<31, HRESULT, Object, Object>},
    {"IDirect3DDevice8::GetRenderTarget", method<32, HRESULT, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::GetDepthStencilSurface", method<33, HRESULT, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DDevice8::BeginScene", method<34, HRESULT>},
    {"IDirect3DDevice8::EndScene", method<35, HRESULT>},
    {"IDirect3DDevice8::Clear", method<36, HRESULT, DWORD, Place, DWORD, DWORD, float, DWORD>},
    {"IDirect3DDevice8::SetTransform", method<37, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::GetTransform", method<38, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::MultiplyTransform", method<39, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::SetViewport", method<40, HRESULT, Place>},
    {"IDirect3DDevice8::GetViewport", method<41, HRESULT, Place>},
    {"IDirect3DDevice8::SetMaterial", method<42, HRESULT, Place>},
    {"IDirect3DDevice8::GetMaterial", method<43, HRESULT, Place>},
    {"IDirect3DDevice8::SetLight", method<44, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::GetLight", method<45, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::LightEnable", method<46, HRESULT, DWORD, BOOL>},
    {"IDirect3DDevice8::GetLightEnable", method<47, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::SetClipPlane", method<48, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::GetClipPlane", method<49, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::SetRenderState", method<50, HRESULT, DWORD, DWORD>},
    {"IDirect3DDevice8::GetRenderState", method<51, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::BeginStateBlock", method<52, HRESULT>},
    {"IDirect3DDevice8::EndStateBlock", method<53, HRESULT, Place>},
    {"IDirect3DDevice8::ApplyStateBlock", method<54, HRESULT, DWORD>},
    {"IDirect3DDevice8::CaptureStateBlock", method<55, HRESULT, DWORD>},
    {"IDirect3DDevice8::DeleteStateBlock", method<56, HRESULT, DWORD>},
    {"IDirect3DDevice8::CreateStateBlock", method<57, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::SetClipStatus", method<58, HRESULT, Place>},
    {"IDirect3DDevice8::GetClipStatus", method<59, HRESULT, Place>},
    {"IDirect3DDevice8::GetTexture", device_GetTexture},
    {"IDirect3DDevice8::SetTexture", method<61, HRESULT, DWORD, Object>},
    {"IDirect3DDevice8::GetTextureStageState", method<62, HRESULT, DWORD, DWORD, Place>},
    {"IDirect3DDevice8::SetTextureStageState", method<63, HRESULT, DWORD, DWORD, DWORD>},
    {"IDirect3DDevice8::ValidateDevice", method<64, HRESULT, Place>},
    {"IDirect3DDevice8::GetInfo", method<65, HRESULT, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::SetPaletteEntries", method<66, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::GetPaletteEntries", method<67, HRESULT, DWORD, Place>},
    {"IDirect3DDevice8::SetCurrentTexturePalette", method<68, HRESULT, DWORD>},
    {"IDirect3DDevice8::GetCurrentTexturePalette", method<69, HRESULT, Place>},
    {"IDirect3DDevice8::DrawPrimitive", method<70, HRESULT, DWORD, DWORD, DWORD>},
    {"IDirect3DDevice8::DrawIndexedPrimitive", method<71, HRESULT, DWORD, DWORD, DWORD, DWORD, DWORD>},
    {"IDirect3DDevice8::DrawPrimitiveUP", method<72, HRESULT, DWORD, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::DrawIndexedPrimitiveUP", method<73, HRESULT, DWORD, DWORD, DWORD, DWORD, Place, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::ProcessVertices", method<74, HRESULT, DWORD, DWORD, DWORD, Object, DWORD>},
    {"IDirect3DDevice8::CreateVertexShader", method<75, HRESULT, Place, Place, Place, DWORD>},
    {"IDirect3DDevice8::SetVertexShader", method<76, HRESULT, DWORD>},
    {"IDirect3DDevice8::GetVertexShader", method<77, HRESULT, Place>},
    {"IDirect3DDevice8::DeleteVertexShader", method<78, HRESULT, DWORD>},
    {"IDirect3DDevice8::SetVertexShaderConstant", method<79, HRESULT, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::GetVertexShaderConstant", method<80, HRESULT, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::GetVertexShaderDeclaration", method<81, HRESULT, DWORD, Place, Place>},
    {"IDirect3DDevice8::GetVertexShaderFunction", method<82, HRESULT, DWORD, Place, Place>},
    {"IDirect3DDevice8::SetStreamSource", method<83, HRESULT, DWORD, Object, DWORD>},
    {"IDirect3DDevice8::GetStreamSource", method<84, HRESULT, DWORD, Out<Name_IDirect3DVertexBuffer8>, Place>},
    {"IDirect3DDevice8::SetIndices", method<85, HRESULT, Object, DWORD>},
    {"IDirect3DDevice8::GetIndices", method<86, HRESULT, Out<Name_IDirect3DIndexBuffer8>, Place>},
    {"IDirect3DDevice8::CreatePixelShader", method<87, HRESULT, Place, Place>},
    {"IDirect3DDevice8::SetPixelShader", method<88, HRESULT, DWORD>},
    {"IDirect3DDevice8::GetPixelShader", method<89, HRESULT, Place>},
    {"IDirect3DDevice8::DeletePixelShader", method<90, HRESULT, DWORD>},
    {"IDirect3DDevice8::SetPixelShaderConstant", method<91, HRESULT, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::GetPixelShaderConstant", method<92, HRESULT, DWORD, Place, DWORD>},
    {"IDirect3DDevice8::GetPixelShaderFunction", method<93, HRESULT, DWORD, Place, Place>},
    {"IDirect3DDevice8::DrawRectPatch", method<94, HRESULT, DWORD, Place, Place>},
    {"IDirect3DDevice8::DrawTriPatch", method<95, HRESULT, DWORD, Place, Place>},
    {"IDirect3DDevice8::DeletePatch", method<96, HRESULT, DWORD>},
    // IDirect3DSwapChain8
    {"IDirect3DSwapChain8::QueryInterface", com_query},
    {"IDirect3DSwapChain8::AddRef", com_addref},
    {"IDirect3DSwapChain8::Release", com_release},
    {"IDirect3DSwapChain8::Present", present<IDirect3DSwapChain8>},
    {"IDirect3DSwapChain8::GetBackBuffer", method<4, HRESULT, DWORD, DWORD, Out<Name_IDirect3DSurface8>>},
    {nullptr, nullptr},
};
