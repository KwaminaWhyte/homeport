/* The headers as a C program uses them. */
#include <windows.h>
#include <d3d8.h>

int draw_from_c(IDirect3DDevice8 *device)
{
    IDirect3D8 *d3d = NULL;
    IDirect3DTexture8 *texture = NULL;
    IUnknown *same = NULL;
    D3DCAPS8 caps;
    int wrong = 0;
    wrong += FAILED(IDirect3DDevice8_GetDirect3D(device, &d3d)) || IDirect3D8_GetAdapterCount(d3d) != 1;
    wrong += FAILED(IDirect3D8_GetDeviceCaps(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps)) || caps.VertexShaderVersion != D3DVS_VERSION(1, 1);
    wrong += FAILED(IDirect3DDevice8_CreateTexture(device, 8, 8, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture));
    wrong += IDirect3DTexture8_GetType(texture) != D3DRTYPE_TEXTURE;
    wrong += FAILED(IDirect3DTexture8_QueryInterface(texture, &IID_IDirect3DBaseTexture8, (void **)&same)) || (void *)same != (void *)texture;
    IUnknown_Release(same);
    wrong += IDirect3DTexture8_Release(texture) != 0;
    IDirect3D8_Release(d3d);
    wrong += FAILED(IDirect3DDevice8_Clear(device, 0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(255, 255, 0), 1.0f, 0));
    return wrong;
}
