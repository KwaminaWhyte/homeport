/* The objects of D3DX. What they do is checked in the headers of tests/windows, which the converted programs share. */
#include "check.h"
#include "../../../kit/src/d3d9/d3dx_math.h"

typedef unsigned int u32;
typedef unsigned short u16;
static void say(const char *what, bool right)
{
    if (!right) fprintf(stderr, "failed: %s\n", what), ++failures;
}
/* A method by its place in the table, as the converted programs call it. */
template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*reinterpret_cast<R (***)(void *, A...)>(object))[Slot](object, arguments...); }
namespace shader_constants {
static int D3DXGetShaderConstantTable(const u32 *code, void **out) { return int(::D3DXGetShaderConstantTable(reinterpret_cast<const DWORD *>(code), reinterpret_cast<ID3DXConstantTable **>(out))); }
static int D3DXFindShaderComment(const u32 *code, u32 name, const void **data, u32 *bytes) { return int(::D3DXFindShaderComment(reinterpret_cast<const DWORD *>(code), name, data, bytes)); }
static u32 D3DXGetShaderSize(const u32 *code) { return ::D3DXGetShaderSize(reinterpret_cast<const DWORD *>(code)); }
static u32 D3DXGetShaderVersion(const u32 *code) { return u32(::D3DXGetShaderVersion(reinterpret_cast<const DWORD *>(code))); }
static const char *D3DXGetPixelShaderProfile(void *device) { return ::D3DXGetPixelShaderProfile(static_cast<IDirect3DDevice9 *>(device)); }
static int D3DXCreateBuffer(u32 bytes, void **out) { return int(::D3DXCreateBuffer(bytes, reinterpret_cast<ID3DXBuffer **>(out))); }
}
typedef RECT Rect;
namespace drawing_objects {
static IDirect3DDevice9 *dev(void *device) { return static_cast<IDirect3DDevice9 *>(device); }
static int D3DXCreateSprite(void *device, void **out) { return int(::D3DXCreateSprite(dev(device), reinterpret_cast<ID3DXSprite **>(out))); }
static int D3DXCreateLine(void *device, void **out) { return int(::D3DXCreateLine(dev(device), reinterpret_cast<ID3DXLine **>(out))); }
static int D3DXCreateFontA(void *device, int height, u32 width, u32 weight, u32 mips, int italic, u32 set, u32 precision, u32 quality, u32 pitch, const char *face, void **out)
{
    return int(::D3DXCreateFontA(dev(device), height, width, weight, mips, italic, set, precision, quality, pitch, face, reinterpret_cast<ID3DXFont **>(out)));
}
static int D3DXCreateFontW(void *device, int height, u32 width, u32 weight, u32 mips, int italic, u32 set, u32 precision, u32 quality, u32 pitch, const wchar_t *face, void **out)
{
    return int(::D3DXCreateFontW(dev(device), height, width, weight, mips, italic, set, precision, quality, pitch, face, reinterpret_cast<ID3DXFont **>(out)));
}
static int D3DXCreateFontIndirectA(void *device, const void *desc, void **out)
{
    return int(::D3DXCreateFontIndirectA(dev(device), static_cast<const D3DXFONT_DESCA *>(desc), reinterpret_cast<ID3DXFont **>(out)));
}
static int GetTextExtentPoint32A(HANDLE dc, const char *text, int count, void *size) { return ::GetTextExtentPoint32A(static_cast<HDC>(dc), text, count, static_cast<SIZE *>(size)); }
}
namespace effects {
static int D3DXCreateEffect(void *device, const void *data, u32 bytes, const void *, void *, u32 flags, void *pool, void **out, void **errors)
{
    return int(::D3DXCreateEffect(static_cast<IDirect3DDevice9 *>(device), data, bytes, nullptr, nullptr, flags, static_cast<ID3DXEffectPool *>(pool), reinterpret_cast<ID3DXEffect **>(out), reinterpret_cast<ID3DXBuffer **>(errors)));
}
static int D3DXCreateEffectPool(void **pool) { return int(::D3DXCreateEffectPool(reinterpret_cast<ID3DXEffectPool **>(pool))); }
static int D3DXCreateEffectFromFileA(void *device, const char *name, const void *, void *, u32 flags, void *, void **out, void **errors)
{
    return int(::D3DXCreateEffectFromFileA(static_cast<IDirect3DDevice9 *>(device), name, nullptr, nullptr, flags, nullptr, reinterpret_cast<ID3DXEffect **>(out), reinterpret_cast<ID3DXBuffer **>(errors)));
}
}
#include "../../windows/shader_constants.h"
#include "../../windows/drawing_objects.h"
#include "../../windows/effects.h"
#include "../../windows/effects_drawn.h"
namespace half_numbers {
static void *D3DXFloat32To16Array(void *out, const float *in, u32 count) { return ::D3DXFloat32To16Array(static_cast<D3DXFLOAT16 *>(out), in, count); }
static void *D3DXFloat16To32Array(float *out, const void *in, u32 count) { return ::D3DXFloat16To32Array(out, static_cast<const D3DXFLOAT16 *>(in), count); }
#include "../../windows/half_numbers.h"
}
namespace bounds {
static const D3DXVECTOR3 *at(const float *p) { return reinterpret_cast<const D3DXVECTOR3 *>(p); }
static D3DXVECTOR3 *at(float *p) { return reinterpret_cast<D3DXVECTOR3 *>(p); }
static int D3DXComputeBoundingBox(const float *first, u32 count, u32 stride, float *low, float *high) { return int(::D3DXComputeBoundingBox(at(first), count, stride, at(low), at(high))); }
static int D3DXComputeBoundingSphere(const float *first, u32 count, u32 stride, float *center, float *radius) { return int(::D3DXComputeBoundingSphere(at(first), count, stride, at(center), radius)); }
static int D3DXSphereBoundProbe(const float *center, float radius, const float *from, const float *way) { return ::D3DXSphereBoundProbe(at(center), radius, at(from), at(way)); }
static int D3DXBoxBoundProbe(const float *low, const float *high, const float *from, const float *way) { return ::D3DXBoxBoundProbe(at(low), at(high), at(from), at(way)); }
static int D3DXIntersectTri(const float *a, const float *b, const float *c, const float *from, const float *way, float *u, float *v, float *distance) { return ::D3DXIntersectTri(at(a), at(b), at(c), at(from), at(way), u, v, distance); }
#include "../../windows/bounds.h"
}

static void d3dx_constants()
{
    Rig rig;
    shader_constants::check(rig.device);
}

static void d3dx_drawing()
{
    Rig rig;
    drawing_objects::check(rig.device);
}

static void d3dx_effects()
{
    Rig rig;
    effects::check(rig.device);
}

static void d3dx_effects_drawn()
{
    Rig rig;
    effects::check_drawing(rig.device);
    half_numbers::check_half_numbers();
    bounds::check_bounds();
}

const Case d3dx_object_cases[] = {{"d3dx_constants", d3dx_constants}, {"d3dx_drawing", d3dx_drawing}, {"d3dx_effects", d3dx_effects}, {"d3dx_effects_drawn", d3dx_effects_drawn}, {nullptr, nullptr}};
