// Direct3D 3 to 7 for converted games: the devices.
#include "bridge_d3d7.h"

template <class I> static void device_EnumTextureFormats(Cpu *c)
{
    constexpr bool pixels = std::is_same_v<I, IDirect3DDevice3> || std::is_same_v<I, IDirect3DDevice7>; // the older ones tell whole descriptions
    Listener listener(argument(c, 1), argument(c, 2), DESC2_SIZE);
    auto device = static_cast<I *>(com_object(argument(c, 0)));
    HRESULT result;
    if constexpr (pixels) result = device->EnumTextureFormats(listener.callback ? tell_format : nullptr, &listener);
    else result = device->EnumTextureFormats(listener.callback ? Listener::desc<DDSURFACEDESC> : nullptr, &listener);
    finish(c, static_cast<uint32_t>(result), 3);
}

// A mask says which argument is an address of plain memory, such as vertices; 1 is the first.
#define MEMORY_METHOD(I, name, mask) {#I "::" #name, automatic_method<I, &I::name, mask>}
#define FORMATS(I) {#I "::EnumTextureFormats", device_EnumTextureFormats<I>}
#define DRAWING_2_3(I) \
    METHOD(I, BeginScene), METHOD(I, EndScene), METHOD(I, GetDirect3D), METHOD(I, SetCurrentViewport), METHOD(I, GetCurrentViewport), \
    METHOD(I, SetRenderTarget), METHOD(I, GetRenderTarget), METHOD(I, Begin), MEMORY_METHOD(I, BeginIndexed, 4), MEMORY_METHOD(I, Vertex, 1), \
    METHOD(I, Index), METHOD(I, End), METHOD(I, GetRenderState), METHOD(I, SetRenderState), METHOD(I, GetLightState), METHOD(I, SetLightState), \
    METHOD(I, SetTransform), METHOD(I, GetTransform), METHOD(I, MultiplyTransform), MEMORY_METHOD(I, DrawPrimitive, 4), \
    MEMORY_METHOD(I, DrawIndexedPrimitive, 4), METHOD(I, SetClipStatus), METHOD(I, GetClipStatus)
#define DRAWING_3_7(I) \
    METHOD(I, DrawPrimitiveStrided), METHOD(I, DrawIndexedPrimitiveStrided), METHOD(I, DrawPrimitiveVB), METHOD(I, DrawIndexedPrimitiveVB), \
    METHOD(I, ComputeSphereVisibility), METHOD(I, GetTexture), METHOD(I, SetTexture), METHOD(I, GetTextureStageState), METHOD(I, SetTextureStageState), \
    METHOD(I, ValidateDevice)

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_d3d7_device) {
    UNKNOWN(IDirect3DDevice), METHOD(IDirect3DDevice, Initialize), METHOD(IDirect3DDevice, GetCaps), METHOD(IDirect3DDevice, SwapTextureHandles),
    METHOD(IDirect3DDevice, CreateExecuteBuffer), METHOD(IDirect3DDevice, GetStats), METHOD(IDirect3DDevice, Execute), METHOD(IDirect3DDevice, AddViewport),
    METHOD(IDirect3DDevice, DeleteViewport), METHOD(IDirect3DDevice, NextViewport), METHOD(IDirect3DDevice, Pick), METHOD(IDirect3DDevice, GetPickRecords),
    FORMATS(IDirect3DDevice), METHOD(IDirect3DDevice, CreateMatrix), METHOD(IDirect3DDevice, SetMatrix), METHOD(IDirect3DDevice, GetMatrix),
    METHOD(IDirect3DDevice, DeleteMatrix), METHOD(IDirect3DDevice, BeginScene), METHOD(IDirect3DDevice, EndScene), METHOD(IDirect3DDevice, GetDirect3D),

    UNKNOWN(IDirect3DDevice2), METHOD(IDirect3DDevice2, GetCaps), METHOD(IDirect3DDevice2, SwapTextureHandles), METHOD(IDirect3DDevice2, GetStats),
    METHOD(IDirect3DDevice2, AddViewport), METHOD(IDirect3DDevice2, DeleteViewport), METHOD(IDirect3DDevice2, NextViewport), FORMATS(IDirect3DDevice2),
    DRAWING_2_3(IDirect3DDevice2),

    UNKNOWN(IDirect3DDevice3), METHOD(IDirect3DDevice3, GetCaps), METHOD(IDirect3DDevice3, GetStats), METHOD(IDirect3DDevice3, AddViewport),
    METHOD(IDirect3DDevice3, DeleteViewport), METHOD(IDirect3DDevice3, NextViewport), FORMATS(IDirect3DDevice3),
    DRAWING_2_3(IDirect3DDevice3), DRAWING_3_7(IDirect3DDevice3),

    UNKNOWN(IDirect3DDevice7), METHOD(IDirect3DDevice7, GetCaps), FORMATS(IDirect3DDevice7), METHOD(IDirect3DDevice7, BeginScene), METHOD(IDirect3DDevice7, EndScene),
    METHOD(IDirect3DDevice7, GetDirect3D), METHOD(IDirect3DDevice7, SetRenderTarget), METHOD(IDirect3DDevice7, GetRenderTarget), METHOD(IDirect3DDevice7, Clear),
    METHOD(IDirect3DDevice7, SetTransform), METHOD(IDirect3DDevice7, GetTransform), METHOD(IDirect3DDevice7, SetViewport), METHOD(IDirect3DDevice7, MultiplyTransform),
    METHOD(IDirect3DDevice7, GetViewport), METHOD(IDirect3DDevice7, SetMaterial), METHOD(IDirect3DDevice7, GetMaterial), METHOD(IDirect3DDevice7, SetLight),
    METHOD(IDirect3DDevice7, GetLight), METHOD(IDirect3DDevice7, SetRenderState), METHOD(IDirect3DDevice7, GetRenderState), METHOD(IDirect3DDevice7, BeginStateBlock),
    METHOD(IDirect3DDevice7, EndStateBlock), METHOD(IDirect3DDevice7, PreLoad), MEMORY_METHOD(IDirect3DDevice7, DrawPrimitive, 4),
    MEMORY_METHOD(IDirect3DDevice7, DrawIndexedPrimitive, 4), METHOD(IDirect3DDevice7, SetClipStatus), METHOD(IDirect3DDevice7, GetClipStatus),
    DRAWING_3_7(IDirect3DDevice7), METHOD(IDirect3DDevice7, ApplyStateBlock), METHOD(IDirect3DDevice7, CaptureStateBlock), METHOD(IDirect3DDevice7, DeleteStateBlock),
    METHOD(IDirect3DDevice7, CreateStateBlock), METHOD(IDirect3DDevice7, Load), METHOD(IDirect3DDevice7, LightEnable), METHOD(IDirect3DDevice7, GetLightEnable),
    METHOD(IDirect3DDevice7, SetClipPlane), METHOD(IDirect3DDevice7, GetClipPlane), MEMORY_METHOD(IDirect3DDevice7, GetInfo, 2),
    {nullptr, nullptr},
};
