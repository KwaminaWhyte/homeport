/* Stand-ins for what d3d8.dll exports when a converted game has not linked kit_d3d8. */
#include <stdint.h>
#include "../../include_d3d8/d3d8.h"

#define WEAK __attribute__((weak))

WEAK IDirect3D8 *WINAPI Direct3DCreate8(UINT sdk)
{
    (void)sdk;
    return 0;
}
WEAK HRESULT WINAPI ValidatePixelShader(const DWORD *shader, const D3DCAPS8 *caps, BOOL want_message, char **message)
{
    (void)shader, (void)caps, (void)want_message;
    if (message) *message = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI ValidateVertexShader(const DWORD *shader, const DWORD *declaration, const D3DCAPS8 *caps, BOOL want_message,
    char **message)
{
    (void)shader, (void)declaration, (void)caps, (void)want_message;
    if (message) *message = 0;
    return (HRESULT)0x80004001u;
}
WEAK void WINAPI DebugSetMute(void) {}

/* The converter's bridge asks for this one by name. */
WEAK const GUID IID_IDirect3DBaseTexture8 = {0xb4211cfa, 0x51b9, 0x4a9f, {0xab, 0x78, 0xdb, 0x99, 0xb2, 0xbb, 0x67, 0x8e}};
