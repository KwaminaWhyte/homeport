/* Vertex shaders 1.1 with Direct3D 8's own declarations, and pixel shaders 1.1 to 1.4. The code is written out as tokens. */
#include "check.h"

#include <string.h>

static constexpr DWORD to(DWORD type, DWORD number, DWORD mask = D3DSP_WRITEMASK_ALL) { return 0x80000000u | type | mask | number; }
static constexpr DWORD from(DWORD type, DWORD number, DWORD swizzle = D3DSP_NOSWIZZLE) { return 0x80000000u | type | swizzle | number; }

/* oPos = v0 * c0..c3; oD0 = v5; oT0 = v7 */
static const DWORD vertex_code[] = {
    D3DVS_VERSION(1, 1),
    D3DSIO_M4x4, to(D3DSPR_RASTOUT, D3DSRO_POSITION), from(D3DSPR_INPUT, D3DVSDE_POSITION), from(D3DSPR_CONST, 0),
    D3DSIO_MOV, to(D3DSPR_ATTROUT, 0), from(D3DSPR_INPUT, D3DVSDE_DIFFUSE),
    D3DSIO_MOV, to(D3DSPR_TEXCRDOUT, 0), from(D3DSPR_INPUT, D3DVSDE_TEXCOORD0),
    D3DVS_END()};
static const DWORD plain_layout[] = {
    D3DVSD_STREAM(0), D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3), D3DVSD_REG(D3DVSDE_DIFFUSE, D3DVSDT_D3DCOLOR),
    D3DVSD_REG(D3DVSDE_TEXCOORD0, D3DVSDT_FLOAT2), D3DVSD_END()};
static const Plain whole[] = {{-1, 1, 0, WHITE, 0, 0}, {1, 1, 0, WHITE, 1, 0}, {-1, -1, 0, WHITE, 0, 1}, {1, -1, 0, WHITE, 1, 1}};

static void vertex_shader()
{
    Rig rig;
    DWORD shader = 0, read = 0;
    float back[4] = {};
    /* The registers are rows of the matrix times a column: half the size, moved to the left. */
    static const float rows[4][4] = {{0.5f, 0, 0, -0.5f}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    OK(rig.device->CreateVertexShader(plain_layout, vertex_code, &shader, 0));
    CHECK(shader & 1); /* so that no handle looks like a vertex format */
    OK(rig.device->SetVertexShader(shader));
    OK(rig.device->GetVertexShader(&read));
    CHECK(read == shader);
    OK(rig.device->SetVertexShaderConstant(0, rows, 4));
    OK(rig.device->GetVertexShaderConstant(0, back, 1));
    CHECK(back[0] == 0.5f && back[3] == -0.5f);
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    Plain coloured[4];
    memcpy(coloured, whole, sizeof whole);
    for (Plain &corner : coloured) corner.colour = RED;
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, coloured, sizeof coloured[0]));
    Shot shot = rig.read();
    PIXEL(shot, 16, 32, RED, 0);
    PIXEL(shot, 48, 32, BLACK, 0);
    OK(rig.device->SetVertexShader(D3DFVF_XYZ));
    OK(rig.device->DeleteVertexShader(shader));
}

/* The declaration can bring the shader's constants with it, and leave parts of a vertex out. */
static void declaration_constants()
{
    static const float one = 1, zero = 0, half = 0.5f;
    DWORD f1, f0, fh;
    memcpy(&f1, &one, 4), memcpy(&f0, &zero, 4), memcpy(&fh, &half, 4);
    const DWORD layout[] = {
        D3DVSD_STREAM(0), D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3), D3DVSD_SKIP(3), D3DVSD_CONST(8, 2), f1, f1, f1, f1, f0, fh, f1, f1, D3DVSD_END()};
    static const DWORD code[] = {
        D3DVS_VERSION(1, 1), D3DSIO_MUL, to(D3DSPR_RASTOUT, D3DSRO_POSITION), from(D3DSPR_INPUT, 0), from(D3DSPR_CONST, 8),
        D3DSIO_MOV, to(D3DSPR_ATTROUT, 0), from(D3DSPR_CONST, 9), D3DVS_END()};
    Rig rig;
    DWORD shader = 0;
    OK(rig.device->CreateVertexShader(layout, code, &shader, 0));
    OK(rig.device->SetVertexShader(shader));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, whole, sizeof whole[0]));
    PIXEL(rig.read(), 32, 32, 0x0080ff, 1);
    OK(rig.device->SetVertexShader(D3DFVF_XYZ));
    OK(rig.device->DeleteVertexShader(shader));
}

static void draw_through(Rig &rig, const DWORD *pixel_code)
{
    static const DWORD texel[] = {0xff80ff40};
    static const float constant[] = {1, 0.5f, 1, 1};
    DWORD shader = 0, read = 0;
    IDirect3DTexture8 *texture = rig.texture(1, 1, texel);
    OK(rig.device->CreatePixelShader(pixel_code, &shader));
    OK(rig.device->SetPixelShader(shader));
    OK(rig.device->GetPixelShader(&read));
    CHECK(shader && read == shader);
    OK(rig.device->SetPixelShaderConstant(0, constant, 1));
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, whole, sizeof whole[0]));
    OK(rig.device->SetPixelShader(0));
    OK(rig.device->DeletePixelShader(shader));
    OK(rig.device->SetTexture(0, nullptr));
    texture->Release();
}

static void pixel_shader()
{
    /* tex t0; mul r0, t0, c0 */
    static const DWORD code[] = {D3DPS_VERSION(1, 1), D3DSIO_TEX, to(D3DSPR_TEXTURE, 0),
        D3DSIO_MUL, to(D3DSPR_TEMP, 0), from(D3DSPR_TEXTURE, 0), from(D3DSPR_CONST, 0), D3DPS_END()};
    Rig rig;
    draw_through(rig, code);
    PIXEL(rig.read(), 32, 32, 0x808040, 1);
}

static void pixel_shader_1_4()
{
    /* texld r0, t0; mul r0, 1 - r0, c0. The register is also the stage the texture is on. */
    static const DWORD code[] = {D3DPS_VERSION(1, 4), D3DSIO_TEX, to(D3DSPR_TEMP, 0), from(D3DSPR_TEXTURE, 0),
        D3DSIO_MUL, to(D3DSPR_TEMP, 0), from(D3DSPR_TEMP, 0) | D3DSPSM_COMP, from(D3DSPR_CONST, 0), D3DPS_END()};
    Rig rig;
    draw_through(rig, code);
    PIXEL(rig.read(), 32, 32, 0x7f00bf, 1);
}

static void shader_handles()
{
    Rig rig;
    DWORD first = 0, second = 0, size = 0;
    DWORD read[64] = {};
    OK(rig.device->CreateVertexShader(plain_layout, vertex_code, &first, 0));
    OK(rig.device->CreateVertexShader(plain_layout, nullptr, &second, 0)); /* fixed function with its own layout */
    CHECK(first && second && first != second);
    OK(rig.device->GetVertexShaderFunction(first, nullptr, &size));
    CHECK(size == sizeof vertex_code);
    OK(rig.device->GetVertexShaderFunction(first, read, &size));
    CHECK(!memcmp(read, vertex_code, sizeof vertex_code));
    OK(rig.device->GetVertexShaderDeclaration(first, nullptr, &size));
    CHECK(size == sizeof plain_layout);
    OK(rig.device->GetVertexShaderDeclaration(first, read, &size));
    CHECK(!memcmp(read, plain_layout, sizeof plain_layout));
    OK(rig.device->SetVertexShader(second));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, whole, sizeof whole[0]));
    PIXEL(rig.read(), 32, 32, WHITE, 0);
    OK(rig.device->DeleteVertexShader(first));
    CHECK(FAILED(rig.device->SetVertexShader(first)));
    OK(rig.device->SetVertexShader(D3DFVF_XYZ));
    OK(rig.device->DeleteVertexShader(second));
}

static void validate()
{
    static const DWORD pixel[] = {D3DPS_VERSION(1, 4), D3DPS_END()}, newer[] = {D3DPS_VERSION(2, 0), D3DPS_END()};
    D3DCAPS8 caps = {};
    char *message = nullptr;
    caps.PixelShaderVersion = D3DPS_VERSION(1, 1), caps.VertexShaderVersion = D3DVS_VERSION(1, 1);
    CHECK(ValidatePixelShader(pixel, nullptr, FALSE, nullptr) == S_OK);
    CHECK(ValidateVertexShader(vertex_code, plain_layout, &caps, TRUE, &message) == S_OK && message && !*message);
    HeapFree(GetProcessHeap(), 0, message);
    CHECK(ValidatePixelShader(pixel, &caps, TRUE, &message) == E_FAIL && message && strstr(message, "1.4"));
    HeapFree(GetProcessHeap(), 0, message);
    CHECK(ValidatePixelShader(newer, nullptr, FALSE, &message) == E_FAIL && message && !*message);
    HeapFree(GetProcessHeap(), 0, message);
    CHECK(ValidatePixelShader(nullptr, nullptr, FALSE, nullptr) == E_FAIL && ValidateVertexShader(pixel, nullptr, nullptr, FALSE, nullptr) == E_FAIL);
}

const Case shader_cases[] = {{"vertex_shader", vertex_shader}, {"declaration_constants", declaration_constants}, {"pixel_shader", pixel_shader},
                             {"pixel_shader_1_4", pixel_shader_1_4}, {"shader_handles", shader_handles}, {"validate", validate}, {nullptr, nullptr}};
