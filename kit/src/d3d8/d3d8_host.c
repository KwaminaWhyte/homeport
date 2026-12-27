/* Direct3DCreate8 for the kit's windows. DXVK's Direct3D 8 draws with its Direct3D 9, which learns about windows from
 * the Direct3D 9 host; so there is no second host here, only what d3d8.dll itself exports. */
#include "kit_d3d8_host.h"

#include <d3d8.h>

#include <stdio.h>
#include <string.h>

IDirect3D8 *WINAPI Direct3DCreate8(UINT sdk_version) { return kit_dxvk_create_d3d8(sdk_version, kit_d3d9_prepared_host()); }

void WINAPI DebugSetMute(void) {}

/* The message is always given when there is a place for it, and is empty when it was not wanted or nothing is wrong. */
static HRESULT answer(const char *problem, BOOL want_message, char **message)
{
    if (message) {
        const char *text = problem && want_message ? problem : "";
        *message = HeapAlloc(GetProcessHeap(), 0, strlen(text) + 1);
        if (*message) strcpy(*message, text);
    }
    return problem ? E_FAIL : S_OK;
}

static HRESULT validate(const DWORD *shader, DWORD first, DWORD last, DWORD device, const char *kind, BOOL want_message, char **message)
{
    char problem[96];
    if (shader[0] >= first && shader[0] <= last && shader[0] <= device) return answer(NULL, want_message, message);
    snprintf(problem, sizeof problem, "%s shader version %u.%u is not one this %s can run", kind,
             (unsigned)D3DSHADER_VERSION_MAJOR(shader[0]), (unsigned)D3DSHADER_VERSION_MINOR(shader[0]),
             shader[0] >= first && shader[0] <= last ? "device" : "version of Direct3D");
    return answer(problem, want_message, message);
}

HRESULT WINAPI ValidatePixelShader(const DWORD *shader, const D3DCAPS8 *caps, BOOL want_message, char **message)
{
    if (!shader) return E_FAIL;
    return validate(shader, D3DPS_VERSION(1, 0), D3DPS_VERSION(1, 4), caps ? caps->PixelShaderVersion : ~0u, "Pixel", want_message, message);
}

HRESULT WINAPI ValidateVertexShader(const DWORD *shader, const DWORD *declaration, const D3DCAPS8 *caps, BOOL want_message,
    char **message)
{
    (void)declaration;
    if (!shader) return answer("There is no vertex shader", want_message, message);
    return validate(shader, D3DVS_VERSION(1, 0), D3DVS_VERSION(1, 1), caps ? caps->VertexShaderVersion : ~0u, "Vertex", want_message, message);
}
