// A 32-bit Windows program that uses Direct3D 9 and D3DX 9 the ways games do: textures and surfaces
// loaded from memory and from files, filtered mip chains, and pixels read back after drawing.
#include "report.h"
struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Rect { int left, top, right, bottom; };
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct SurfaceDesc { u32 format, type, usage, pool, samples, quality, width, height; };
struct LockedRect { int pitch; unsigned char *bits; };
struct ImageInfo { u32 width, height, depth, mips, format, resource_type, file_format; };
static_assert(sizeof(Present) == 56 && sizeof(SurfaceDesc) == 32 && sizeof(ImageInfo) == 28 && sizeof(LockedRect) == 8, "as on 32-bit Windows");
API void *__stdcall Direct3DCreate9(u32 sdk);
API u32 __stdcall Direct3DCreate9Ex(u32 sdk, void **out);
API int __stdcall D3DXCheckVersion(u32 d3dsdk, u32 d3dxsdk);
API u32 __stdcall D3DXGetImageInfoFromFileInMemory(const void *data, u32 size, ImageInfo *info);
API u32 __stdcall D3DXGetImageInfoFromFileA(const char *file, ImageInfo *info);
API u32 __stdcall D3DXGetImageInfoFromFileW(const unsigned short *file, ImageInfo *info);
API u32 __stdcall D3DXCreateTextureFromFileInMemory(void *device, const void *data, u32 size, void **texture);
API u32 __stdcall D3DXCreateTextureFromFileInMemoryEx(void *device, const void *data, u32 size, u32 width, u32 height,
    u32 levels, u32 usage, u32 format, u32 pool, u32 filter, u32 mip_filter, u32 color_key, ImageInfo *info, void *palette, void **texture);
API u32 __stdcall D3DXCreateTextureFromFileA(void *device, const char *file, void **texture);
API u32 __stdcall D3DXCreateTextureFromFileW(void *device, const unsigned short *file, void **texture);
API u32 __stdcall D3DXCreateTextureFromFileExA(void *device, const char *file, u32 width, u32 height, u32 levels, u32 usage,
    u32 format, u32 pool, u32 filter, u32 mip_filter, u32 color_key, ImageInfo *info, void *palette, void **texture);
API u32 __stdcall D3DXLoadSurfaceFromFileInMemory(void *surface, const void *palette, const Rect *dest_rect, const void *data, u32 size,
    const Rect *src_rect, u32 filter, u32 color_key, ImageInfo *info);
API u32 __stdcall D3DXLoadSurfaceFromMemory(void *surface, const void *palette, const Rect *dest_rect, const void *memory,
    u32 format, u32 pitch, const void *src_palette, const Rect *src_rect, u32 filter, u32 color_key);
API u32 __stdcall D3DXLoadSurfaceFromSurface(void *surface, const void *palette, const Rect *dest_rect, void *source,
    const void *src_palette, const Rect *src_rect, u32 filter, u32 color_key);
API u32 __stdcall D3DXLoadSurfaceFromFileA(void *surface, const void *palette, const Rect *dest_rect, const char *file,
    const Rect *src_rect, u32 filter, u32 color_key, ImageInfo *info);
API u32 __stdcall D3DXFilterTexture(void *texture, const void *palette, u32 source_level, u32 filter);
API u32 __stdcall D3DXFilterCubeTexture(void *texture, const void *palette, u32 source_level, u32 filter);
API u32 __stdcall D3DXCreateTexture(void *device, u32 width, u32 height, u32 levels, u32 usage, u32 format, u32 pool, void **texture);
API u32 __stdcall D3DXCreateCubeTexture(void *device, u32 size, u32 levels, u32 usage, u32 format, u32 pool, void **texture);
API u32 __stdcall D3DXSaveSurfaceToFileInMemory(void **buffer, u32 format, void *surface, const void *palette, const Rect *rect);
struct FV3 { float x, y, z; };
struct FV4 { float x, y, z, w; };
struct FMat { float m[16]; };
struct FQuat { float x, y, z, w; };
struct FPlane { float a, b, c, d; };
struct FColor { float r, g, b, a; };
struct FViewport { u32 x, y, width, height; float minz, maxz; };
struct FBox { u32 left, top, right, bottom, front, back; };
struct FVolumeDesc { u32 format, type, usage, pool, width, height, depth; };
struct FVolBox { int row, slice; void *bits; };
static_assert(sizeof(FV3) == 12 && sizeof(FV4) == 16 && sizeof(FMat) == 64 && sizeof(FQuat) == 16 && sizeof(FPlane) == 16 &&
              sizeof(FColor) == 16 && sizeof(FViewport) == 24 && sizeof(FBox) == 24 && sizeof(FVolumeDesc) == 28 && sizeof(FVolBox) == 12,
              "guest D3DX layouts");
struct BufferDesc { u32 size, creator, version, constants, info, flags, target; };
struct ConstInfo { u32 name; unsigned short set, index, count, reserved; u32 type_info, default_value; };
struct TypeInfo { unsigned short cls, type, rows, columns, elements, members; u32 member_info; };
static_assert(sizeof(BufferDesc) == 28 && sizeof(ConstInfo) == 20 && sizeof(TypeInfo) == 16, "constant table layouts");
API u32 __stdcall D3DXMatrixIdentity(FMat *out);
API u32 __stdcall D3DXMatrixTranslation(FMat *out, float x, float y, float z);
API u32 __stdcall D3DXMatrixScaling(FMat *out, float x, float y, float z);
API u32 __stdcall D3DXMatrixRotationX(FMat *out, float angle);
API u32 __stdcall D3DXMatrixRotationZ(FMat *out, float angle);
API u32 __stdcall D3DXMatrixRotationYawPitchRoll(FMat *out, float yaw, float pitch, float roll);
API u32 __stdcall D3DXMatrixLookAtLH(FMat *out, const FV3 *eye, const FV3 *at, const FV3 *up);
API u32 __stdcall D3DXMatrixPerspectiveFovLH(FMat *out, float fovy, float aspect, float zn, float zf);
API u32 __stdcall D3DXMatrixMultiply(FMat *out, const FMat *a, const FMat *b);
API u32 __stdcall D3DXMatrixInverse(FMat *out, float *determinant, const FMat *m);
API float __stdcall D3DXMatrixDeterminant(const FMat *m);
API u32 __stdcall D3DXMatrixDecompose(FV3 *scale, FQuat *rotation, FV3 *translation, const FMat *m);
API u32 __stdcall D3DXMatrixRotationQuaternion(FMat *out, const FQuat *q);
API u32 __stdcall D3DXVec3Add(FV3 *out, const FV3 *a, const FV3 *b);
API u32 __stdcall D3DXVec3Cross(FV3 *out, const FV3 *a, const FV3 *b);
API u32 __stdcall D3DXVec3Dot(const FV3 *a, const FV3 *b);
API float __stdcall D3DXVec3Length(const FV3 *v);
API u32 __stdcall D3DXVec3Normalize(FV3 *out, const FV3 *v);
API u32 __stdcall D3DXVec3TransformCoord(FV3 *out, const FV3 *v, const FMat *m);
API u32 __stdcall D3DXVec3Project(FV3 *out, const FV3 *v, const FViewport *vp, const FMat *projection,
                                  const FMat *view, const FMat *world);
API u32 __stdcall D3DXVec3Unproject(FV3 *out, const FV3 *v, const FViewport *vp, const FMat *projection,
                                    const FMat *view, const FMat *world);
API u32 __stdcall D3DXQuaternionRotationAxis(FQuat *out, const FV3 *axis, float angle);
API u32 __stdcall D3DXQuaternionMultiply(FQuat *out, const FQuat *q1, const FQuat *q2);
API void __stdcall D3DXQuaternionToAxisAngle(const FQuat *q, FV3 *axis, float *angle);
API u32 __stdcall D3DXPlaneFromPointNormal(FPlane *out, const FV3 *point, const FV3 *normal);
API float __stdcall D3DXPlaneDotCoord(const FPlane *p, const FV3 *v);
API u32 __stdcall D3DXColorLerp(FColor *out, const FColor *a, const FColor *b, float s);
API float __stdcall D3DXVec2Length(const void *v);
API u32 __stdcall D3DXCompileShader(const char *src, u32 size, const void *defines, void *include, const char *entry,
                                    const char *profile, u32 flags, void **shader, void **errors, void **constants);
API u32 __stdcall D3DXCompileShaderFromFileA(const char *file, const void *defines, void *include, const char *entry,
                                             const char *profile, u32 flags, void **shader, void **errors, void **constants);
API u32 __stdcall D3DXCreateCubeTextureFromFileInMemory(void *device, const void *data, u32 size, void **cube);
API u32 __stdcall D3DXCreateCubeTextureFromFileInMemoryEx(void *device, const void *data, u32 size, u32 edge, u32 levels,
    u32 usage, u32 format, u32 pool, u32 filter, u32 mip_filter, u32 color_key, ImageInfo *info, void *palette, void **cube);
API u32 __stdcall D3DXFilterCubeTexture(void *cube, const void *palette, u32 source_level, u32 filter);
API u32 __stdcall D3DXCreateVolumeTexture(void *device, u32 width, u32 height, u32 depth, u32 levels, u32 usage,
                                          u32 format, u32 pool, void **volume);
API u32 __stdcall D3DXCreateVolumeTextureFromFileInMemory(void *device, const void *data, u32 size, void **volume);
API u32 __stdcall D3DXCreateVolumeTextureFromFileInMemoryEx(void *device, const void *data, u32 size, u32 width,
    u32 height, u32 depth, u32 levels, u32 usage, u32 format, u32 pool, u32 filter, u32 mip_filter, u32 color_key,
    ImageInfo *info, void *palette, void **volume);
API u32 __stdcall D3DXFilterVolumeTexture(void *volume, const void *palette, u32 source_level, u32 filter);
API u32 __stdcall D3DXLoadVolumeFromMemory(void *volume, const void *dest_palette, const void *dest_box, const void *memory,
    u32 format, u32 row_pitch, u32 slice_pitch, const void *palette, const void *source_box, u32 filter, u32 color_key);
API u32 __stdcall D3DXLoadVolumeFromFileInMemory(void *volume, const void *dest_palette, const void *dest_box,
    const void *data, u32 size, const void *source_box, u32 filter, u32 color_key, ImageInfo *info);
API u32 __stdcall D3DXLoadVolumeFromFileA(void *volume, const void *dest_palette, const void *dest_box, const char *file,
    const void *source_box, u32 filter, u32 color_key, ImageInfo *info);
API u32 __stdcall D3DXLoadVolumeFromVolume(void *dest, const void *dest_palette, const void *dest_box, void *source,
    const void *source_palette, const void *source_box, u32 filter, u32 color_key);
API u32 __stdcall D3DXComputeNormalMap(void *texture, void *source, const void *palette, u32 flags, u32 channel, float amplitude);
API u32 __stdcall D3DXSaveSurfaceToFileA(const char *file, u32 format, void *surface, const void *palette, const Rect *rect);
API u32 __stdcall D3DXSaveSurfaceToFileW(const unsigned short *file, u32 format, void *surface, const void *palette, const Rect *rect);
API u32 __stdcall D3DXSaveTextureToFileInMemory(void **buffer, u32 format, void *texture, const void *palette);
API u32 __stdcall D3DXLoadMeshFromXA(const char *file, u32 flags, void *device, void **adj, void **materials,
                                     void **effects, u32 *count, void **mesh);
API u32 __stdcall D3DXCreateEffect(void *device, const void *src, u32 size, const void *defines, void *include,
                                   u32 flags, void *pool, void **effect, void **errors);
API u32 __stdcall D3DXCreateAnimationController(u32 a, u32 b, u32 c, u32 d, void **controller);
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
enum : u32 { XRGB = 22, ARGB = 21, D24S8 = 75, MANAGED = 1, SYSTEM = 2, DISCARD = 1 };
enum : u32 { CLEAR_TARGET = 1, STRIP = 5, FVF_SCREEN = 0x144 };
enum : u32 { RS_ZENABLE = 7, RS_CULLMODE = 22, RS_LIGHTING = 137, TSS_COLOROP = 1, TSS_COLORARG1 = 2 };
enum : u32 { MODULATE = 4, TA_TEXTURE = 2, CULL_NONE = 1, Z_FALSE = 0 };
enum : u32 { SAMP_MAGFILTER = 5, SAMP_MINFILTER = 6, TEXF_POINT = 1 };
enum : u32 { FILTER_NONE = 1, FILTER_BOX = 5, DEFAULT = 0xffffffffu };
enum : u32 { INVALIDCALL = 0x8876086c, INVALIDDATA = 0x88760b59, NOTIMPL = 0x80004001 };
enum : u32 { BLACK = 0xff000000, WHITE = 0xffffffff, RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff };
struct Vertex { float x, y, z, w; u32 colour; float u, v; };
static const u32 columns[16] = {RED, GREEN, BLUE, WHITE, RED, GREEN, BLUE, WHITE, RED, GREEN, BLUE, WHITE, RED, GREEN, BLUE, WHITE};
template <int Slot, class R = long, class... A> static R call(void *object, A... arguments)
{
    return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...);
}
static u32 release(void *object) { return call<2, u32>(object); }
static bool good(u32 hr) { return (hr & 0x80000000u) == 0; }
static void *d3d, *device, *window;
static bool near_to(u32 found, u32 wanted, int steps = 1)
{
    for (int shift = 0; shift < 24; shift += 8) {
        int apart = (int)(found >> shift & 255) - (int)(wanted >> shift & 255);
        if (apart > steps || apart < -steps) return false;
    }
    return true;
}
static unsigned char image[128];
static u32 image_size;
static void make_bmp()
{
    static const u32 colours[4] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff};
    u32 at = 0;
    auto put = [&](u32 value, int bytes) { for (int i = 0; i < bytes; ++i) image[at++] = (unsigned char)(value >> (8 * i)); };
    u32 offset = 14 + 40, size_image = 4 * 4 * 3;
    put(0x4d42, 2), put(offset + size_image, 4), put(0, 4), put(offset, 4);
    put(40, 4), put(4, 4), put(4, 4), put(1, 2), put(24, 2), put(0, 4), put(size_image, 4), put(0, 4), put(0, 4), put(0, 4), put(0, 4);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            u32 c = colours[x];
            put(c & 0xff, 1), put(c >> 8 & 0xff, 1), put(c >> 16 & 0xff, 1);
        }
    image_size = at;
}
static void quad(float left, float top, float right, float bottom)
{
    const Vertex corners[4] = {{left - .5f, top - .5f, .5f, 1, WHITE, 0, 0}, {right - .5f, top - .5f, .5f, 1, WHITE, 1, 0},
                               {left - .5f, bottom - .5f, .5f, 1, WHITE, 0, 1}, {right - .5f, bottom - .5f, .5f, 1, WHITE, 1, 1}};
    call<89>(device, (u32)FVF_SCREEN);
    call<83>(device, (u32)STRIP, 2u, corners, (u32)sizeof corners[0]);
}
static u32 surface_pixel(void *surface, int x, int y)
{
    SurfaceDesc desc = {};
    LockedRect locked = {};
    if (call<12>(surface, &desc) != 0 || call<13>(surface, &locked, (const Rect *)nullptr, 0x10u) != 0) return 0xdead0000;
    u32 value = locked.bits ? *(const u32 *)(locked.bits + y * locked.pitch + x * 4) : 0xdead0000;
    call<14>(surface);
    return value;
}
static u32 texture_pixel(void *texture, u32 level, int x, int y)
{
    void *surface = nullptr;
    if (call<18>(texture, level, &surface) != 0 || !surface) return 0xdead0000;
    u32 value = surface_pixel(surface, x, y);
    release(surface);
    return value;
}
static u32 cube_pixel(void *cube, u32 face, u32 level, int x, int y)
{
    void *surface = nullptr;
    if (call<18>(cube, face, level, &surface) != 0 || !surface) return 0xdead0000;
    u32 value = surface_pixel(surface, x, y);
    release(surface);
    return value;
}
static u32 screen_pixel(int x, int y)
{
    void *back = nullptr, *copy = nullptr;
    SurfaceDesc desc = {};
    LockedRect locked = {};
    if (call<18>(device, 0u, 0u, 0u, &back) != 0 || !back) return 0xdead0000;
    call<12>(back, &desc);
    bool ok = good(call<36>(device, desc.width, desc.height, desc.format, (u32)SYSTEM, &copy, (void *)nullptr)) && copy;
    if (ok) ok = good(call<32>(device, back, copy));
    u32 value = 0xdead0000;
    if (ok && call<13>(copy, &locked, (const Rect *)nullptr, 0x10u) == 0) {
        if (locked.bits) value = *(const u32 *)(locked.bits + y * locked.pitch + x * 4);
        call<14>(copy);
    }
    if (copy) release(copy);
    release(back);
    return value;
}
static void begin()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, 0, 0, 0, 0, nullptr, "d3d9"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "d3d9", "d3d9", 0x80000000u, 0, 0, 64, 64, 0, 0, 0, nullptr);
    d3d = Direct3DCreate9(32);
    say("Direct3DCreate9", d3d != nullptr && window != nullptr);
    if (!d3d) ExitProcess(failures);
    Present present = {64, 64, XRGB, 1, 0, 0, DISCARD, window, 1, 1, D24S8, 0, 0, 0x80000000u};
    long result = call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device);
    say("CreateDevice", result == 0 && device != nullptr);
    if (!device) ExitProcess(failures);
    call<57>(device, (u32)RS_LIGHTING, 0u);
    call<57>(device, (u32)RS_CULLMODE, (u32)CULL_NONE);
    call<57>(device, (u32)RS_ZENABLE, (u32)Z_FALSE);
    call<67>(device, 0u, (u32)TSS_COLOROP, (u32)MODULATE);
    call<67>(device, 0u, (u32)TSS_COLORARG1, (u32)TA_TEXTURE);
    call<69>(device, 0u, (u32)SAMP_MAGFILTER, (u32)TEXF_POINT);
    call<69>(device, 0u, (u32)SAMP_MINFILTER, (u32)TEXF_POINT);
    void *ex = nullptr;
    u32 hr = Direct3DCreate9Ex(32, &ex);
    say("Direct3DCreate9Ex", hr == 0 && ex != nullptr);
    if (ex) say("Direct3DEx released", release(ex) == 0);
}
static void images_and_textures()
{
    ImageInfo info = {};
    say("D3DXCheckVersion", D3DXCheckVersion(32, 43) == 1 && D3DXCheckVersion(32, 42) == 0);
    u32 hr = D3DXGetImageInfoFromFileInMemory(image, image_size, &info);
    say("image info from memory", hr == 0 && info.width == 4 && info.height == 4 && info.mips == 1 && info.format == 20 &&
        info.resource_type == 3 && info.file_format == 0);
    say("bad image info", D3DXGetImageInfoFromFileInMemory(nullptr, 8u, &info) == INVALIDCALL &&
        D3DXGetImageInfoFromFileInMemory("not a picture", 13u, &info) == INVALIDDATA);
    void *texture = (void *)1;
    hr = D3DXCreateTextureFromFileInMemory(device, image, image_size, &texture);
    SurfaceDesc desc = {};
    say("texture from memory", hr == 0 && texture && call<17>(texture, 0u, &desc) == 0 && desc.width == 4 && desc.height == 4 &&
        desc.format == XRGB && desc.pool == MANAGED);
    say("texture pixels", texture && (texture_pixel(texture, 0u, 0, 2) & 0xffffff) == 0xff0000 &&
        (texture_pixel(texture, 0u, 1, 2) & 0xffffff) == 0x00ff00 && (texture_pixel(texture, 0u, 2, 2) & 0xffffff) == 0x0000ff &&
        (texture_pixel(texture, 0u, 3, 2) & 0xffffff) == 0xffffff);
    call<43>(device, 0u, (const void *)nullptr, (u32)CLEAR_TARGET, (u32)BLACK, 1.0f, 0u);
    call<65>(device, 0u, texture);
    quad(0, 0, 64, 64);
    call<65>(device, 0u, (void *)nullptr);
    say("texture drawn", (screen_pixel(7, 32) & 0xffffff) == 0xff0000 && (screen_pixel(23, 32) & 0xffffff) == 0x00ff00 &&
        (screen_pixel(39, 32) & 0xffffff) == 0x0000ff && (screen_pixel(55, 32) & 0xffffff) == 0xffffff);
    say("texture released", texture && release(texture) == 0);
    texture = (void *)1;
    hr = D3DXCreateTextureFromFileInMemory(device, "not a picture", 13u, &texture);
    say("bad texture data", hr == INVALIDDATA && texture == nullptr);
    void *small = nullptr;
    ImageInfo made = {};
    hr = D3DXCreateTextureFromFileInMemoryEx(device, image, image_size, 2u, 2u, (u32)DEFAULT, 0u, (u32)ARGB, (u32)MANAGED,
        (u32)FILTER_BOX, (u32)FILTER_BOX, 0u, &made, nullptr, &small);
    SurfaceDesc last = {};
    bool ex = hr == 0 && small && call<13>(small) == 2 && call<17>(small, 0u, &desc) == 0 && call<17>(small, 1u, &last) == 0;
    say("texture from memory Ex", ex && desc.width == 2 && desc.height == 2 && desc.format == ARGB && last.width == 1 && last.height == 1 &&
        made.width == 4 && made.height == 4 && made.format == 20);
    say("scaled texture pixels", small && near_to(texture_pixel(small, 0u, 0, 0), 0xff808000) && near_to(texture_pixel(small, 0u, 1, 0), 0xff8080ff) &&
        near_to(texture_pixel(small, 1u, 0, 0), 0xff808080));
    if (small) release(small);
    void *empty = nullptr;
    hr = D3DXCreateTexture(device, 4u, 4u, 2u, 0u, (u32)ARGB, (u32)MANAGED, &empty);
    say("D3DXCreateTexture", hr == 0 && empty && call<13>(empty) == 2 && call<17>(empty, 0u, &desc) == 0 && desc.width == 4 && desc.format == ARGB);
    if (empty) release(empty);
    say("D3DXCreateTexture null out", D3DXCreateTexture(device, 4u, 4u, 1u, 0u, (u32)ARGB, (u32)MANAGED, nullptr) == INVALIDCALL);
}
static void surfaces()
{
    void *surface = nullptr;
    say("a system surface", call<36>(device, 4u, 4u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr) == 0 && surface);
    if (!surface) return;
    Rect source = {0, 0, 4, 4};
    u32 hr = D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, columns, (u32)ARGB, 16u, nullptr, &source, (u32)FILTER_NONE, 0u);
    say("D3DXLoadSurfaceFromMemory", hr == 0 && near_to(surface_pixel(surface, 0, 0), RED, 0) && near_to(surface_pixel(surface, 1, 0), GREEN, 0) &&
        near_to(surface_pixel(surface, 2, 3), BLUE, 0) && near_to(surface_pixel(surface, 3, 1), WHITE, 0));
    say("bad pitch refused", D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, columns, (u32)ARGB, 8u, nullptr, &source, (u32)FILTER_NONE, 0u) == INVALIDCALL);
    void *small = nullptr;
    call<36>(device, 2u, 2u, (u32)ARGB, (u32)SYSTEM, &small, (void *)nullptr);
    Rect middle = {1, 0, 3, 2};
    hr = D3DXLoadSurfaceFromMemory(small, nullptr, nullptr, columns, (u32)ARGB, 16u, nullptr, &middle, (u32)FILTER_NONE, 0u);
    say("a part from memory", hr == 0 && small && near_to(surface_pixel(small, 0, 0), GREEN, 0) && near_to(surface_pixel(small, 1, 1), BLUE, 0));
    if (small) release(small);
    void *half = nullptr;
    call<36>(device, 2u, 2u, (u32)ARGB, (u32)SYSTEM, &half, (void *)nullptr);
    hr = D3DXLoadSurfaceFromSurface(half, nullptr, nullptr, surface, nullptr, nullptr, (u32)FILTER_BOX, 0u);
    say("D3DXLoadSurfaceFromSurface", hr == 0 && half && near_to(surface_pixel(half, 0, 0), 0xff808000) &&
        near_to(surface_pixel(half, 1, 0), 0xff8080ff) && near_to(surface_pixel(half, 0, 1), 0xff808000) &&
        near_to(surface_pixel(half, 1, 1), 0xff8080ff));
    if (half) release(half);
    void *from_file = nullptr;
    call<36>(device, 2u, 2u, (u32)XRGB, (u32)SYSTEM, &from_file, (void *)nullptr);
    ImageInfo info = {};
    hr = D3DXLoadSurfaceFromFileInMemory(from_file, nullptr, nullptr, image, image_size, &middle, (u32)FILTER_NONE, 0u, &info);
    say("D3DXLoadSurfaceFromFileInMemory", hr == 0 && from_file && info.width == 4 && info.height == 4 && info.file_format == 0 &&
        near_to(surface_pixel(from_file, 0, 0) & 0xffffff, 0x00ff00, 0) && near_to(surface_pixel(from_file, 1, 0) & 0xffffff, 0x0000ff, 0));
    if (from_file) release(from_file);
    void *texture = nullptr;
    hr = D3DXCreateTexture(device, 4u, 4u, 3u, 0u, (u32)ARGB, (u32)MANAGED, &texture);
    if (texture) {
        void *level0 = nullptr;
        call<18>(texture, 0u, &level0);
        hr = D3DXLoadSurfaceFromMemory(level0, nullptr, nullptr, columns, (u32)ARGB, 16u, nullptr, &source, (u32)FILTER_NONE, 0u);
        if (level0) release(level0);
        hr = good(hr) ? D3DXFilterTexture(texture, nullptr, (u32)DEFAULT, (u32)FILTER_BOX) : hr;
        say("D3DXFilterTexture", hr == 0 && call<13>(texture) == 3 && near_to(texture_pixel(texture, 1u, 0, 0), 0xff808000) &&
            near_to(texture_pixel(texture, 1u, 1, 1), 0xff8080ff) && near_to(texture_pixel(texture, 2u, 0, 0), 0xff808080));
        release(texture);
    } else {
        say("D3DXFilterTexture", false);
    }
    release(surface);
}
static void cube()
{
    void *cube = nullptr;
    u32 hr = D3DXCreateCubeTexture(device, 4u, 3u, 0u, (u32)ARGB, (u32)MANAGED, &cube);
    say("D3DXCreateCubeTexture", hr == 0 && cube && call<13>(cube) == 3);
    if (!cube) return;
    LockedRect locked = {};
    bool filled = false;
    for (u32 face = 0; face < 6; ++face) {
        if (call<19>(cube, face, 0u, &locked, (const Rect *)nullptr, 0u) != 0 || !locked.bits) break;
        for (int y = 0; y < 4; ++y) memcpy(locked.bits + y * locked.pitch, columns + y * 4, 16);
        call<20>(cube, face, 0u);
        filled = face == 5;
    }
    say("a cube texture's faces", filled);
    hr = D3DXFilterCubeTexture(cube, nullptr, (u32)DEFAULT, (u32)FILTER_BOX);
    say("D3DXFilterCubeTexture", hr == 0 && near_to(cube_pixel(cube, 0u, 1u, 0, 0), 0xff808000) &&
        near_to(cube_pixel(cube, 0u, 1u, 1, 1), 0xff8080ff) && near_to(cube_pixel(cube, 5u, 1u, 0, 0), 0xff808000) &&
        near_to(cube_pixel(cube, 3u, 2u, 0, 0), 0xff808080));
    release(cube);
}
typedef HANDLE (__stdcall *CreateFileFn)(const char *, u32, u32, void *, u32, u32, HANDLE);
typedef int (__stdcall *WriteFileFn)(HANDLE, const void *, u32, u32 *, void *);
typedef int (__stdcall *DeleteFileFn)(const char *);
static CreateFileFn create_file;
static WriteFileFn write_file;
static DeleteFileFn delete_file;
static void files()
{
    static const char name[] = "d3d9_test_image.bmp";
    static unsigned short wide[32];
    for (u32 i = 0; i <= sizeof name; ++i) wide[i] = (unsigned char)name[i];
    HANDLE kernel = LoadLibraryA("kernel32.dll");
    create_file = kernel ? (CreateFileFn)GetProcAddress(kernel, "CreateFileA") : nullptr;
    write_file = kernel ? (WriteFileFn)GetProcAddress(kernel, "WriteFile") : nullptr;
    delete_file = kernel ? (DeleteFileFn)GetProcAddress(kernel, "DeleteFileA") : nullptr;
    HANDLE file = create_file ? create_file(name, 0x40000000u, 0u, nullptr, 2u, 0x80u, nullptr) : nullptr;
    bool made = file && (u32)file != 0xffffffffu;
    u32 written = 0;
    if (made) {
        made = write_file && write_file(file, image, image_size, &written, nullptr) && written == image_size;
        CloseHandle(file);
    }
    say("a file to read", made && create_file && write_file && delete_file);
    ImageInfo info = {};
    say("info from file", D3DXGetImageInfoFromFileA(name, &info) == 0 && info.width == 4 && info.height == 4 && info.format == 20 && info.file_format == 0);
    info = {};
    say("info from wide file", D3DXGetImageInfoFromFileW(wide, &info) == 0 && info.width == 4 && info.height == 4);
    void *texture = (void *)1;
    SurfaceDesc desc = {};
    u32 hr = D3DXCreateTextureFromFileA(device, name, &texture);
    say("texture from file", hr == 0 && texture && call<17>(texture, 0u, &desc) == 0 && desc.width == 4 && desc.format == XRGB &&
        (texture_pixel(texture, 0u, 1, 1) & 0xffffff) == 0x00ff00);
    if (texture && (u32)texture != 1) release(texture);
    texture = (void *)1;
    hr = D3DXCreateTextureFromFileW(device, wide, &texture);
    say("texture from wide file", hr == 0 && texture && call<17>(texture, 0u, &desc) == 0 && desc.width == 4 && desc.format == XRGB);
    if (texture && (u32)texture != 1) release(texture);
    texture = (void *)1;
    ImageInfo ex_info = {};
    hr = D3DXCreateTextureFromFileExA(device, name, 2u, 2u, (u32)DEFAULT, 0u, (u32)ARGB, (u32)MANAGED, (u32)FILTER_BOX, (u32)FILTER_BOX,
        0u, &ex_info, nullptr, &texture);
    say("texture from file Ex", hr == 0 && texture && call<17>(texture, 0u, &desc) == 0 && desc.width == 2 && desc.format == ARGB &&
        ex_info.width == 4 && ex_info.file_format == 0 && near_to(texture_pixel(texture, 0u, 0, 0), 0xff808000));
    if (texture && (u32)texture != 1) release(texture);
    void *surface = nullptr;
    call<36>(device, 2u, 2u, (u32)XRGB, (u32)SYSTEM, &surface, (void *)nullptr);
    Rect middle = {1, 0, 3, 2};
    info = {};
    hr = D3DXLoadSurfaceFromFileA(surface, nullptr, nullptr, name, &middle, (u32)FILTER_NONE, 0u, &info);
    say("surface from file", hr == 0 && surface && info.width == 4 && near_to(surface_pixel(surface, 0, 0) & 0xffffff, 0x00ff00, 0) &&
        near_to(surface_pixel(surface, 1, 1) & 0xffffff, 0x0000ff, 0));
    if (surface) release(surface);
    texture = (void *)1;
    hr = D3DXCreateTextureFromFileA(device, "d3d9_no_such_image.bmp", &texture);
    say("a missing file", hr == INVALIDDATA && texture == nullptr);
    if (delete_file && made) delete_file(name);
}
static bool text_same(const char *a, const char *b)
{
    if (!a || !b) return false;
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static u32 read32(const unsigned char *p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }
static u32 read16(const unsigned char *p) { return u32(p[0]) | u32(p[1]) << 8; }
static void buffer_take(void *buffer, u32 *pointer, u32 *bytes)
{
    *pointer = call<3, u32>(buffer);
    *bytes = call<4, u32>(buffer);
}
static void math_through_bridge()
{
    const float half_pi = 1.57079632679f;
    FMat m, a, b, r;
    FV3 v, out;
    say("matrix identity return", D3DXMatrixIdentity(&m) == (u32)&m && m.m[0] == 1 && m.m[5] == 1 && m.m[15] == 1);
    D3DXMatrixTranslation(&m, 1, 2, 3);
    say("matrix translation floats", m.m[12] == 1 && m.m[13] == 2 && m.m[14] == 3);
    D3DXMatrixScaling(&m, 2, 3, 4);
    float det = D3DXMatrixDeterminant(&m);
    bool det_ok = det > 23.9f && det < 24.1f;
    say("matrix determinant value", det_ok);
    float invdet = 0;
    say("matrix inverse", D3DXMatrixInverse(&a, &invdet, &m) == (u32)&a && invdet > 23.9f && invdet < 24.1f);
    say("matrix inverse entries", a.m[0] > 0.49f && a.m[0] < 0.51f && a.m[5] > 0.33f && a.m[5] < 0.34f && a.m[10] > 0.24f && a.m[10] < 0.26f);
    D3DXMatrixRotationX(&m, half_pi);
    say("matrix rotation X", m.m[5] > -0.001f && m.m[5] < 0.001f && m.m[6] > 0.999f && m.m[9] < -0.999f);
    D3DXMatrixRotationZ(&m, half_pi);
    say("matrix rotation Z", m.m[1] > 0.999f && m.m[4] < -0.999f);
    D3DXMatrixRotationYawPitchRoll(&a, 0, 0, half_pi);
    D3DXMatrixRotationZ(&b, half_pi);
    bool same = true;
    for (int i = 0; i < 16; ++i) same &= a.m[i] - b.m[i] < 1e-4f && b.m[i] - a.m[i] < 1e-4f;
    say("rotation yaw pitch roll", same);
    FV3 eye = {0, 0, -5}, at = {0, 0, 0}, up = {0, 1, 0};
    D3DXMatrixLookAtLH(&m, &eye, &at, &up);
    say("look at left handed", m.m[0] == 1 && m.m[5] == 1 && m.m[10] == 1 && m.m[14] == 5);
    D3DXMatrixPerspectiveFovLH(&m, half_pi, 1, 1, 11);
    say("perspective fov left handed", m.m[0] > 0.999f && m.m[5] > 0.999f && m.m[10] > 1.09f && m.m[14] > -1.11f && m.m[15] == 0);
    FV3 p = {1, 2, 3};
    D3DXMatrixScaling(&a, 2, 2, 2);
    D3DXMatrixTranslation(&b, 10, 0, 0);
    D3DXMatrixMultiply(&m, &a, &b);
    D3DXVec3TransformCoord(&out, &p, &m);
    say("vector transform by multiplied matrix", out.x > 11.99f && out.x < 12.01f && out.y > 3.99f && out.y < 4.01f && out.z > 5.99f && out.z < 6.01f);
    D3DXVec3Add(&v, &p, &p);
    say("vector add", v.x == 2 && v.y == 4 && v.z == 6);
    FV3 x = {1, 0, 0}, y = {0, 1, 0}, cross;
    D3DXVec3Cross(&cross, &x, &y);
    say("vector cross and dot", cross.z == 1 && D3DXVec3Dot(&x, &y) == 0);
    FV3 three = {3, 4, 0};
    D3DXVec3Normalize(&v, &three);
    float len = D3DXVec3Length(&three);
    say("vector normalize and length float", v.x > 0.599f && v.x < 0.601f && v.y > 0.799f && v.y < 0.801f && len > 4.99f && len < 5.01f);
    FViewport vp = {0, 0, 800, 600, 0, 1};
    D3DXMatrixIdentity(&m);
    FV3 ndc = {0, 0, 0.5f}, screen, back;
    D3DXVec3Project(&screen, &ndc, &vp, &m, &m, &m);
    D3DXVec3Unproject(&back, &screen, &vp, &m, &m, &m);
    say("project and unproject", screen.x > 399.9f && screen.x < 400.1f && screen.y > 299.9f && screen.y < 300.1f &&
        back.x > -0.001f && back.x < 0.001f && back.z > 0.499f && back.z < 0.501f);
    FQuat q1, q3;
    FV3 zaxis = {0, 0, 1};
    D3DXQuaternionRotationAxis(&q1, &zaxis, half_pi);
    say("quaternion rotation axis", q1.z > 0.706f && q1.z < 0.708f && q1.w > 0.706f && q1.w < 0.708f);
    D3DXMatrixRotationQuaternion(&m, &q1);
    say("matrix from quaternion", m.m[1] > 0.999f && m.m[4] < -0.999f);
    FV3 axis = {};
    float angle = 0;
    D3DXQuaternionToAxisAngle(&q1, &axis, &angle);
    say("quaternion to axis angle", angle > 1.57f && angle < 1.571f && axis.z > 0.999f);
    FQuat qx;
    FV3 xaxis = {1, 0, 0};
    D3DXQuaternionRotationAxis(&qx, &xaxis, half_pi);
    D3DXQuaternionMultiply(&q3, &q1, &qx);
    D3DXMatrixRotationQuaternion(&a, &q1);
    D3DXMatrixRotationQuaternion(&b, &qx);
    D3DXMatrixMultiply(&m, &a, &b);
    D3DXMatrixRotationQuaternion(&r, &q3);
    same = true;
    for (int i = 0; i < 16; ++i) same &= m.m[i] - r.m[i] < 1e-4f && r.m[i] - m.m[i] < 1e-4f;
    say("quaternion multiply order", same);
    FPlane plane;
    FV3 point = {0, 0, 2}, normal = {0, 0, 1}, probe = {0, 0, 5};
    D3DXPlaneFromPointNormal(&plane, &point, &normal);
    say("plane from point normal", plane.a == 0 && plane.c == 1 && plane.d == -2 && D3DXPlaneDotCoord(&plane, &probe) == 3);
    FColor c1 = {1, 0, 0, 0.5f}, c2 = {0, 1, 0, 0.5f}, c;
    D3DXColorLerp(&c, &c1, &c2, 0.25f);
    say("colour lerp", c.r > 0.749f && c.r < 0.751f && c.g > 0.249f && c.g < 0.251f && c.a == 0.5f);
    float two[2] = {3, 4};
    say("vector length float through bridge", D3DXVec2Length(two) == 5.0f || (D3DXVec2Length(two) > 4.99f && D3DXVec2Length(two) < 5.01f));
}
static unsigned char dds_image[2048];
static u32 dds_size;
static void dds_put(u32 value, int bytes)
{
    for (int i = 0; i < bytes; ++i) dds_image[dds_size++] = (unsigned char)(value >> (8 * i));
}
static void dds_start(u32 width, u32 height, u32 depth, u32 levels, u32 caps2, u32 dxgi, u32 dimension, u32 misc)
{
    dds_size = 0;
    dds_put(0x20534444u, 4);
    dds_put(124, 4);
    dds_put(0x21007u, 4);
    dds_put(height, 4), dds_put(width, 4), dds_put(0, 4), dds_put(depth, 4), dds_put(levels, 4);
    while (dds_size < 76) dds_put(0, 1);
    if (dxgi) {
        dds_put(32, 4), dds_put(4, 4), dds_put(0x30315844u, 4);
        while (dds_size < 108) dds_put(0, 1);
        dds_put(0x1000, 4), dds_put(0, 4);
        while (dds_size < 128) dds_put(0, 1);
        dds_put(dxgi, 4), dds_put(dimension, 4), dds_put(misc, 4), dds_put(1, 4), dds_put(0, 4);
    } else {
        dds_put(32, 4), dds_put(0x41, 4), dds_put(0, 4), dds_put(32, 4);
        dds_put(0xff0000, 4), dds_put(0xff00, 4), dds_put(0xff, 4), dds_put(0xff000000, 4);
        while (dds_size < 108) dds_put(0, 1);
        dds_put(0x1000, 4), dds_put(caps2, 4);
        while (dds_size < 128) dds_put(0, 1);
    }
}
static void build_volume_file()
{
    dds_start(2, 2, 2, 1, 0x200000, 0, 0, 0);
    for (u32 z = 0; z < 2; ++z)
        for (u32 i = 0; i < 4; ++i) dds_put(z ? 0xffff0000u : 0xff0000ffu, 4);
}
static void cube_and_volume_converted()
{
    /* A cube texture from a legacy DDS header, each face a different colour. */
    static const u32 faces[6] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu, 0xff404040u, 0xff80c0ffu};
    dds_start(2, 2, 0, 1, 0xfe00, 0, 0, 0);
    for (u32 face = 0; face < 6; ++face)
        for (u32 i = 0; i < 4; ++i) dds_put(faces[face], 4);
    ImageInfo info = {};
    u32 hr = D3DXGetImageInfoFromFileInMemory(dds_image, dds_size, &info);
    say("cube DDS image info", hr == 0 && info.width == 2 && info.height == 2 && info.depth == 1 && info.mips == 1 &&
        info.resource_type == 5 && info.format == ARGB && info.file_format == 4);
    void *cube = nullptr;
    hr = D3DXCreateCubeTextureFromFileInMemory(device, dds_image, dds_size, &cube);
    say("cube from file in memory", hr == 0 && cube && call<13>(cube) == 2);
    if (cube) {
        bool good = true;
        for (u32 face = 0; face < 6; ++face)
            good &= (cube_pixel(cube, face, 0u, 1, 1) & 0xffffff) == (faces[face] & 0xffffff);
        say("cube face pixels", good);
        say("filter cube texture", D3DXFilterCubeTexture(cube, nullptr, (u32)DEFAULT, (u32)FILTER_BOX) == 0 &&
            near_to(cube_pixel(cube, 0u, 1u, 0, 0), faces[0]));
        release(cube);
    }
    /* A volume texture from a DDS file, with mips filtered. */
    build_volume_file();
    hr = D3DXGetImageInfoFromFileInMemory(dds_image, dds_size, &info);
    say("volume DDS image info", hr == 0 && info.width == 2 && info.height == 2 && info.depth == 2 && info.resource_type == 4);
    void *vtex = nullptr;
    hr = D3DXCreateVolumeTextureFromFileInMemory(device, dds_image, dds_size, &vtex);
    say("volume texture from file in memory", hr == 0 && vtex && call<13>(vtex) == 2);
    if (vtex) {
        void *level = nullptr;
        FVolumeDesc vd = {};
        say("volume level desc", call<18>(vtex, 0u, &level) == 0 && level && call<8>(level, &vd) == 0 &&
            vd.width == 2 && vd.height == 2 && vd.depth == 2 && vd.format == ARGB);
        FVolBox box = {};
        FVolumeDesc dummy = {};
        bool good = level && call<9>(level, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) {
            const u32 *p = (const u32 *)box.bits;
            u32 at0 = *(const u32 *)((const unsigned char *)box.bits + 0 * box.slice + 0 * box.row + 0 * 4);
            u32 at1 = *(const u32 *)((const unsigned char *)box.bits + 1 * box.slice + 1 * box.row + 1 * 4);
            (void)p;
            good = (at0 & 0xffffff) == 0x0000ff && (at1 & 0xffffff) == 0xff0000;
            call<10>(level);
        }
        say("volume level pixels through LockBox bridge", good);
        if (level) release(level);
        level = nullptr;
        good = call<18>(vtex, 1u, &level) == 0 && level && call<8>(level, &dummy) == 0 && dummy.width == 1 && dummy.depth == 1;
        box = (FVolBox){};
        if (good && call<9>(level, &box, (const void *)nullptr, 0x10u) == 0 && box.bits) {
            u32 v = *(const u32 *)box.bits;
            good = near_to(v, 0xff800080, 2);
            call<10>(level);
        }
        say("volume filtered mip", good);
        if (level) release(level);
        release(vtex);
    }
    /* Loads from memory, from a file and from a volume, and filtering. */
    void *va = nullptr, *vb = nullptr;
    hr = D3DXCreateVolumeTexture(device, 2, 2, 2, 1, 0, ARGB, MANAGED, &va);
    say("D3DXCreateVolumeTexture", hr == 0 && va);
    static const u32 source_volume[8] = {0xff000000u, 0xff010101u, 0xff020202u, 0xff030303u,
                                         0xff040404u, 0xff050505u, 0xff060606u, 0xff070707u};
    if (va) {
        void *level = nullptr;
        call<18>(va, 0u, &level);
        FBox src_box = {0, 0, 2, 2, 0, 2};
        hr = D3DXLoadVolumeFromMemory(level, nullptr, nullptr, source_volume, ARGB, 8u, 16u, nullptr, &src_box,
                                      2u, 0u);
        FVolBox box = {};
        bool good = hr == 0 && call<9>(level, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) {
            u32 v0 = *(const u32 *)box.bits;
            u32 v7 = *(const u32 *)((const unsigned char *)box.bits + 1 * box.slice + 1 * box.row + 4);
            good = (v0 & 0xffffff) == 0 && (v7 & 0xffffff) == 0x070707;
            call<10>(level);
        }
        say("D3DXLoadVolumeFromMemory", good);
        if (level) release(level);
        /* from a volume file */
        build_volume_file();
        call<18>(va, 0u, &level);
        info = {};
        hr = D3DXLoadVolumeFromFileInMemory(level, nullptr, nullptr, dds_image, dds_size, nullptr, 2u, 0u, &info);
        box = (FVolBox){};
        good = hr == 0 && info.width == 2 && info.depth == 2 && call<9>(level, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) {
            good = (*(const u32 *)box.bits & 0xffffff) == 0x0000ff;
            call<10>(level);
        }
        say("D3DXLoadVolumeFromFileInMemory", good);
        if (level) release(level);
        static const char volume_name[] = "d3d9_volume_test.dds";
        HANDLE vf = create_file ? create_file(volume_name, 0x40000000u, 0u, nullptr, 2u, 0x80u, nullptr) : nullptr;
        u32 vw = 0;
        bool vwrote = vf && (u32)vf != 0xffffffffu && write_file && write_file(vf, dds_image, dds_size, &vw, nullptr) && vw == dds_size;
        if (vf && (u32)vf != 0xffffffffu) CloseHandle(vf);
        call<18>(va, 0u, &level);
        hr = D3DXLoadVolumeFromFileA(level, nullptr, nullptr, volume_name, nullptr, 2u, 0u, nullptr);
        box = (FVolBox){};
        good = vwrote && hr == 0 && call<9>(level, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) { good = (*(const u32 *)box.bits & 0xffffff) == 0x0000ff; call<10>(level); }
        say("D3DXLoadVolumeFromFileA", good);
        if (level) release(level);
        if (delete_file && vwrote) delete_file(volume_name);
        /* from one volume into a smaller volume */
        hr = D3DXCreateVolumeTexture(device, 1, 1, 1, 1, 0, ARGB, MANAGED, &vb);
        void *la = nullptr, *lb = nullptr;
        call<18>(va, 0u, &la);
        call<18>(vb, 0u, &lb);
        hr = D3DXLoadVolumeFromVolume(lb, nullptr, nullptr, la, nullptr, nullptr, (u32)FILTER_BOX, 0u);
        box = (FVolBox){};
        good = hr == 0 && call<9>(lb, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) {
            good = near_to(*(const u32 *)box.bits, 0xff800080, 2);
            call<10>(lb);
        }
        say("D3DXLoadVolumeFromVolume", good);
        if (la) release(la);
        if (lb) release(lb);
        if (vb) release(vb);
        /* filter a volume texture's mip chain */
        void *vm = nullptr;
        hr = D3DXCreateVolumeTexture(device, 2, 2, 2, 2, 0, ARGB, MANAGED, &vm);
        call<18>(vm, 0u, &level);
        D3DXLoadVolumeFromFileInMemory(level, nullptr, nullptr, dds_image, dds_size, nullptr, 2u, 0u, nullptr);
        release(level);
        hr = D3DXFilterVolumeTexture(vm, nullptr, (u32)DEFAULT, (u32)FILTER_BOX);
        void *small = nullptr;
        call<18>(vm, 1u, &small);
        box = (FVolBox){};
        good = hr == 0 && small && call<9>(small, &box, (const void *)nullptr, 0x10u) == 0 && box.bits;
        if (good) {
            good = near_to(*(const u32 *)box.bits, 0xff800080, 2);
            call<10>(small);
        }
        say("D3DXFilterVolumeTexture", good);
        if (small) release(small);
        if (vm) release(vm);
        release(va);
    }
}
typedef struct IncludeVtable { // the two methods, and whatever the linker puts behind them
    u32(__stdcall *open)(void *, u32, const char *, const void *, const void **, u32 *);
    u32(__stdcall *close)(void *, const void *);
    void(__stdcall *behind[3])();
} IncludeVtable;
typedef struct IncludeObject { IncludeVtable *table; } IncludeObject;
static u32 include_opens, include_closes, include_parent_seen;
static const char include_text[] = "float4 tint : register(c1);\n";
static const char shader_source[] =
    "#include \"common.inc\"\n"
    "struct VS_IN { float3 pos : POSITION; };\n"
    "struct VS_OUT { float4 pos : POSITION; };\n"
    "float4 color : register(c0);\n"
    "VS_OUT main(VS_IN In) {\n"
    "    VS_OUT o;\n"
    "    o.pos = float4(In.pos.x, In.pos.y, In.pos.z, OFFSET) + color + tint;\n"
    "    return o;\n"
    "}\n";
static u32 __stdcall include_open(void *, u32 type, const char *name, const void *parent, const void **data, u32 *bytes)
{
    ++include_opens;
    if (parent) ++include_parent_seen;
    if (type != 0 || !text_same(name, "common.inc")) return 0x80004005u;
    *data = include_text;
    *bytes = (u32)sizeof include_text - 1;
    return 0;
}
static u32 __stdcall include_close(void *, const void *) { ++include_closes; return 0; }
static void __stdcall include_behind() { say("nothing behind the two methods is called", false), ExitProcess(1); }
static void shader_compilation()
{
    static const struct { const char *name, *value; } macros[] = {{"OFFSET", "1.0"}, {nullptr, nullptr}};
    IncludeVtable table = {include_open, include_close, {include_behind, include_behind, include_behind}};
    IncludeObject object = {&table};
    include_opens = include_closes = include_parent_seen = 0;
    void *shader = nullptr, *errors = nullptr, *constants = nullptr;
    u32 flags = 1u | 2u | 0x10u; /* DEBUG | SKIPVALIDATION | PACKMATRIX_COLUMNMAJOR */
    u32 hr = D3DXCompileShader(shader_source, (u32)sizeof shader_source - 1, macros, &object, "main", "vs_3_0",
                               flags, &shader, &errors, &constants);
    u32 code = 0, code_bytes = 0;
    if (shader) buffer_take(shader, &code, &code_bytes);
    say("D3DXCompileShader with ID3DXInclude", hr == 0 && shader && constants && !errors && include_opens == 1 &&
        include_closes == 1 && include_parent_seen == 1 && code_bytes >= 12 && read32((const unsigned char *)code) == 0xfffe0300u);
    if (constants) {
        u32 data = 0, bytes = 0;
        buffer_take(constants, &data, &bytes);
        const unsigned char *table_bytes = (const unsigned char *)data;
        bool good = bytes >= 28 && table_bytes;
        if (good) {
            const BufferDesc *desc = (const BufferDesc *)data;
            good = desc->size == 28 && desc->constants == 2 && desc->flags == flags && desc->info == 28 && desc->version == 0xfffe0300u;
            const char *target = (const char *)(data + desc->target);
            const char *creator = (const char *)(data + desc->creator);
            good &= text_same(target, "vs_3_0") && creator && *creator;
            bool saw_color = false, saw_tint = false;
            for (u32 i = 0; i < desc->constants && good; ++i) {
                const ConstInfo *info = (const ConstInfo *)(data + desc->info + i * 20);
                const char *name = (const char *)(data + info->name);
                const TypeInfo *type = (const TypeInfo *)(data + info->type_info);
                good &= info->set == 2 && info->count == 1 && type->cls == 1 && type->type == 3 && type->rows == 1 && type->columns == 4;
                if (text_same(name, "color")) saw_color = good && info->index == 0;
                else if (text_same(name, "tint")) saw_tint = good && info->index == 1;
                else good = false;
            }
            good &= saw_color && saw_tint;
        }
        say("D3DXCompileShader constant table", good);
    }
    if (shader) release(shader);
    if (constants) release(constants);
    if (errors) release(errors);
    /* An include read from a file next to the working directory when there is no include object. */
    const char *include_file = "d3d9_inc_test.inc";
    HANDLE file = create_file ? create_file(include_file, 0x40000000u, 0u, nullptr, 2u, 0x80u, nullptr) : nullptr;
    u32 written = 0;
    bool wrote = file && (u32)file != 0xffffffffu && write_file &&
        write_file(file, include_text, (u32)sizeof include_text - 1, &written, nullptr) && written == sizeof include_text - 1;
    if (file && (u32)file != 0xffffffffu) CloseHandle(file);
    static const char file_source[] =
        "#include \"d3d9_inc_test.inc\"\n"
        "struct VS_IN { float3 pos : POSITION; };\n"
        "struct VS_OUT { float4 pos : POSITION; };\n"
        "VS_OUT main(VS_IN In) { VS_OUT o; o.pos = float4(In.pos.x, In.pos.y, In.pos.z, 1.0) + tint; return o; }\n";
    shader = errors = constants = nullptr;
    hr = D3DXCompileShader(file_source, (u32)sizeof file_source - 1, nullptr, nullptr, "main", "vs_3_0", 0, &shader,
                           &errors, &constants);
    say("D3DXCompileShader default include path", wrote && hr == 0 && shader && constants);
    if (shader) release(shader);
    if (constants) release(constants);
    if (errors) release(errors);
    if (delete_file && wrote) delete_file(include_file);
    /* Errors, flags and CompileShaderFromFileA. */
    shader = errors = constants = nullptr;
    static const char broken[] = "float4 main() : COLOR { return }";
    hr = D3DXCompileShader(broken, (u32)sizeof broken - 1, nullptr, nullptr, "main", "ps_2_0", 0, &shader, &errors, &constants);
    u32 message_pointer = 0, message_bytes = 0;
    if (errors) buffer_take(errors, &message_pointer, &message_bytes);
    say("D3DXCompileShader error buffer", hr == INVALIDCALL && !shader && !constants && errors && message_bytes > 1 && message_pointer);
    if (shader) release(shader);
    if (constants) release(constants);
    if (errors) release(errors);
    shader = errors = constants = nullptr;
    hr = D3DXCompileShader(shader_source, (u32)sizeof shader_source - 1, macros, &object, "main", "vs_3_0", 0x20000u,
                           &shader, &errors, &constants);
    say("D3DXCompileShader rejects unknown flags", hr == 0x80070057u && !shader && !constants && errors);
    if (shader) release(shader);
    if (constants) release(constants);
    if (errors) release(errors);
    const char *shader_file = "d3d9_shader_test.hlsl";
    static const char file_shader[] =
        "struct VS_IN { float3 pos : POSITION; };\n"
        "struct VS_OUT { float4 pos : POSITION; };\n"
        "VS_OUT main(VS_IN In) { VS_OUT o; o.pos = float4(In.pos.x, In.pos.y, In.pos.z, 1.0); return o; }\n";
    file = create_file ? create_file(shader_file, 0x40000000u, 0u, nullptr, 2u, 0x80u, nullptr) : nullptr;
    written = 0;
    wrote = file && (u32)file != 0xffffffffu && write_file &&
        write_file(file, file_shader, (u32)sizeof file_shader - 1, &written, nullptr);
    if (file && (u32)file != 0xffffffffu) CloseHandle(file);
    shader = errors = constants = nullptr;
    hr = D3DXCompileShaderFromFileA(shader_file, nullptr, nullptr, "main", "vs_3_0", 0, &shader, &errors, &constants);
    say("D3DXCompileShaderFromFileA", wrote && hr == 0 && shader);
    if (shader) release(shader);
    if (errors) release(errors);
    if (delete_file && wrote) delete_file(shader_file);
}
static void save_palette_normal()
{
    /* A paletted source converts through the palette given in memory. */
    static const struct { unsigned char r, g, b, a; } palette[8] = {{0, 0, 0, 255}, {0, 0, 255, 255}, {0, 255, 0, 255},
        {255, 0, 0, 255}, {255, 255, 255, 255}, {10, 10, 10, 255}, {20, 20, 20, 255}, {30, 30, 30, 255}};
    static const unsigned char indices[16] = {3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4};
    void *surface = nullptr;
    call<36>(device, 4u, 4u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr);
    Rect whole = {0, 0, 4, 4};
    u32 hr = D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, indices, 41u, 4u, palette, &whole, (u32)FILTER_NONE, 0u);
    say("paletted memory to ARGB surface", hr == 0 && near_to(surface_pixel(surface, 0, 0), RED, 0) &&
        near_to(surface_pixel(surface, 1, 0), GREEN, 0) && near_to(surface_pixel(surface, 2, 0), BLUE, 0) &&
        near_to(surface_pixel(surface, 3, 0), WHITE, 0));
    /* Save a surface to memory and to a named file, in BMP and PNG. */
    void *buffer = nullptr;
    hr = D3DXSaveSurfaceToFileInMemory(&buffer, 0u, surface, nullptr, nullptr);
    u32 data = 0, bytes = 0;
    ImageInfo info = {};
    if (buffer) buffer_take(buffer, &data, &bytes);
    say("save surface to memory BMP", hr == 0 && buffer && bytes > 100 && D3DXGetImageInfoFromFileInMemory((const void *)data, bytes, &info) == 0 &&
        info.width == 4 && info.height == 4 && info.file_format == 0);
    if (buffer) release(buffer);
    buffer = nullptr;
    hr = D3DXSaveSurfaceToFileInMemory(&buffer, 3u, surface, nullptr, nullptr);
    info = {};
    if (buffer) buffer_take(buffer, &data, &bytes);
    say("save surface to memory PNG", hr == 0 && buffer && bytes > 20 && D3DXGetImageInfoFromFileInMemory((const void *)data, bytes, &info) == 0 &&
        info.width == 4 && info.height == 4 && info.file_format == 3);
    if (buffer) release(buffer);
    buffer = (void *)1;
    say("a .tga file is read, not written", D3DXSaveSurfaceToFileInMemory(&buffer, 2u, surface, nullptr, nullptr) == INVALIDCALL && buffer == nullptr);
    static const char saved_name[] = "d3d9_saved_surface.bmp";
    hr = D3DXSaveSurfaceToFileA(saved_name, 0u, surface, nullptr, nullptr);
    info = {};
    say("save surface to file A", hr == 0 && D3DXGetImageInfoFromFileA(saved_name, &info) == 0 && info.width == 4 && info.height == 4);
    if (delete_file) delete_file(saved_name);
    static const char saved_png[] = "d3d9_saved_surface.png";
    static unsigned short saved_png_w[32];
    for (u32 i = 0; i <= sizeof saved_png; ++i) saved_png_w[i] = (unsigned char)saved_png[i];
    hr = D3DXSaveSurfaceToFileW(saved_png_w, 3u, surface, nullptr, nullptr);
    info = {};
    say("save surface to file W", hr == 0 && D3DXGetImageInfoFromFileW(saved_png_w, &info) == 0 && info.width == 4 &&
        info.file_format == 3);
    if (delete_file) delete_file(saved_png);
    release(surface);
    /* A texture saved as DDS in memory. */
    void *texture = nullptr;
    hr = D3DXCreateTexture(device, 4u, 4u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &texture);
    void *level = nullptr;
    call<18>(texture, 0u, &level);
    D3DXLoadSurfaceFromMemory(level, nullptr, nullptr, indices, 41u, 4u, palette, &whole, (u32)FILTER_NONE, 0u);
    release(level);
    buffer = nullptr;
    hr = D3DXSaveTextureToFileInMemory(&buffer, 4u, texture, nullptr);
    info = {};
    if (buffer) buffer_take(buffer, &data, &bytes);
    say("save texture to memory DDS", hr == 0 && buffer && D3DXGetImageInfoFromFileInMemory((const void *)data, bytes, &info) == 0 &&
        info.width == 4 && info.format == ARGB && info.file_format == 4);
    if (buffer) release(buffer);
    release(texture);
    /* A normal map from a flat height field. */
    static const u32 flat[16] = {0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u,
                                 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u,
                                 0xff808080u, 0xff808080u};
    void *height = nullptr, *normal = nullptr;
    D3DXCreateTexture(device, 4u, 4u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &height);
    D3DXCreateTexture(device, 4u, 4u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &normal);
    level = nullptr;
    call<18>(height, 0u, &level);
    D3DXLoadSurfaceFromMemory(level, nullptr, nullptr, flat, (u32)ARGB, 16u, nullptr, &whole, (u32)FILTER_NONE, 0u);
    release(level);
    hr = D3DXComputeNormalMap(normal, height, nullptr, 0u, 0u, 1.0f);
    say("D3DXComputeNormalMap flat", hr == 0 && near_to(texture_pixel(normal, 0u, 1, 1), 0xff8080ff, 1));
    hr = D3DXComputeNormalMap(normal, height, nullptr, 16u << 16, 0u, 1.0f);
    say("D3DXComputeNormalMap occlusion: nothing covers a flat map", hr == 0 && near_to(texture_pixel(normal, 0u, 1, 1), 0xff8080ff, 1));
    release(height);
    release(normal);
}
static void extra_image_formats()
{
    unsigned char buf[1400];
    u32 at = 0;
    auto put = [&](u32 value, int bytes) { for (int i = 0; i < bytes; ++i) buf[at++] = (unsigned char)(value >> (8 * i)); };
    static const char ppm[] = "P6\n2 2\n255\n";
    memcpy(buf, ppm, sizeof ppm - 1); at = sizeof ppm - 1;
    static const unsigned char pp[12] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255};
    memcpy(buf + at, pp, 12); at += 12;
    ImageInfo info = {};
    void *surface = nullptr;
    call<36>(device, 2u, 2u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr);
    say("PPM info and load", D3DXGetImageInfoFromFileInMemory(buf, at, &info) == 0 && info.width == 2 && info.height == 2 &&
        info.format == 20 && info.file_format == 5 &&
        D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, buf, at, nullptr, (u32)FILTER_NONE, 0u, &info) == 0 &&
        near_to(surface_pixel(surface, 0, 0), RED, 0) && near_to(surface_pixel(surface, 1, 0), GREEN, 0) &&
        near_to(surface_pixel(surface, 0, 1), BLUE, 0) && near_to(surface_pixel(surface, 1, 1), WHITE, 0));
    release(surface);
    /* PFM: 2 by 1, little endian floats (the scale is negative). */
    static const unsigned char pfm[] = {'P', 'F', '\n', '2', ' ', '1', '\n', '-', '1', '.', '0', '\n',
        0, 0, 0x80, 0x3e, 0, 0, 0, 0x3f, 0, 0, 0x40, 0x3f, 0, 0, 0x80, 0x3f, 0, 0, 0x00, 0x40, 0, 0, 0x40, 0x40};
    surface = nullptr;
    call<36>(device, 2u, 1u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr);
    info = {};
    say("PFM info and load", D3DXGetImageInfoFromFileInMemory(pfm, sizeof pfm, &info) == 0 && info.width == 2 &&
        info.height == 1 && info.format == 116 && info.file_format == 8 &&
        D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, pfm, sizeof pfm, nullptr, (u32)FILTER_NONE, 0u, nullptr) == 0 &&
        near_to(surface_pixel(surface, 0, 0), 0xff4080bf, 2) && near_to(surface_pixel(surface, 1, 0), WHITE, 1));
    release(surface);
    /* HDR (Radiance RGBE): white and black pixels. */
    static const char hdr_header[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n";
    memcpy(buf, hdr_header, sizeof hdr_header - 1);
    static const unsigned char hdr_pixels[8] = {128, 128, 128, 129, 0, 0, 0, 0};
    memcpy(buf + sizeof hdr_header - 1, hdr_pixels, 8);
    surface = nullptr;
    call<36>(device, 2u, 1u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr);
    info = {};
    say("HDR info and load", D3DXGetImageInfoFromFileInMemory(buf, sizeof hdr_header - 1 + 8, &info) == 0 && info.width == 2 &&
        info.format == 116 && info.file_format == 7 &&
        D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, buf, sizeof hdr_header - 1 + 8, nullptr, (u32)FILTER_NONE, 0u, nullptr) == 0 &&
        near_to(surface_pixel(surface, 0, 0), WHITE, 2) && near_to(surface_pixel(surface, 1, 0), BLACK, 0));
    release(surface);
    /* A run-length 8-bit BMP. */
    at = 0;
    const u32 offset = 14 + 40 + 1024;
    put(0x4d42, 2); put(offset + 15, 4); put(0, 4); put(offset, 4);
    put(40, 4); put(4, 4); put(2, 4); put(1, 2); put(8, 2); put(1, 4); put(0, 4); put(0, 4); put(0, 4); put(0, 4); put(0, 4);
    for (u32 i = 0; i < 256; ++i) put((i < 4 ? i * 16u : 0u) << 16, 4);
    static const unsigned char rle[15] = {4, 1, 0, 0, 0, 4, 0, 1, 2, 3, 0, 0, 0, 1, 0};
    memcpy(buf + at, rle, 15); at += 15;
    surface = nullptr;
    call<36>(device, 4u, 2u, (u32)ARGB, (u32)SYSTEM, &surface, (void *)nullptr);
    info = {};
    say("RLE BMP info and load", D3DXGetImageInfoFromFileInMemory(buf, at, &info) == 0 && info.width == 4 && info.height == 2 &&
        info.format == 41 && info.file_format == 0 &&
        D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, buf, at, nullptr, (u32)FILTER_NONE, 0u, nullptr) == 0 &&
        near_to(surface_pixel(surface, 0, 0), BLACK, 0) && near_to(surface_pixel(surface, 1, 0), 0xff100000, 1) &&
        near_to(surface_pixel(surface, 2, 0), 0xff200000, 1) && near_to(surface_pixel(surface, 0, 1), 0xff100000, 1));
    release(surface);
}
static void other_families()
{
    void *mesh = (void *)1, *effect = (void *)1, *controller = (void *)1;
    ImageInfo info = {};
    const u32 no_mesh = D3DXLoadMeshFromXA("nothing.x", 0u, device, nullptr, nullptr, nullptr, nullptr, &mesh);
    say("D3DXLoadMeshFromX of a file that is not there", (int)no_mesh < 0 && no_mesh != NOTIMPL && mesh == nullptr);
    say("D3DXCreateEffect of what is no effect", D3DXCreateEffect(device, "x", 1u, nullptr, nullptr, 0u, nullptr, &effect, nullptr) == 0x88760b59u && effect == nullptr);
    const u32 made = D3DXCreateAnimationController(1u, 1u, 1u, 1u, &controller);
    say("D3DXCreateAnimationController", made == 0 && controller && controller != (void *)1);
    if (made == 0 && controller) say("it is let go", release(controller) == 0);
    (void)info;
}
static void one_address()
{
    static const Guid BASE = {0x580ca87e, 0x1d3c, 0x4d54, {0x99, 0x1d, 0xb7, 0xd3, 0xe3, 0xc2, 0x98, 0xce}};
    void *made[2] = {}, *bound = nullptr, *asked = nullptr;
    LockedRect locked = {};
    call<23>(device, 8u, 8u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &made[0], (void *)nullptr);
    call<25>(device, 8u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &made[1], (void *)nullptr);
    for (int i = 0; i < 2 && made[i]; ++i) {
        call<65>(device, 0u, made[i]), call<64>(device, 0u, &bound);
        say("a texture that the device gives back is the same one", bound == made[i]);
        say("by its general interface too", call<0>(made[i], &BASE, &asked) == 0 && asked == made[i]);
        release(bound), release(asked);
    }
    call<65>(device, 0u, made[0]), call<64>(device, 0u, &bound);
    say("it can be used as what it is", bound && call<19>(bound, 0u, &locked, (const Rect *)nullptr, 0u) == 0 && locked.bits && call<20>(bound, 0u) == 0);
    release(bound), call<65>(device, 0u, (void *)nullptr);
    for (void *texture : made) say("it ends", texture && release(texture) == 0);
}
static void unsupported()
{
    HANDLE library = LoadLibraryA("d3dx9_43.dll");
    typedef int (__stdcall *CheckFn)(u32, u32);
    CheckFn check = library ? (CheckFn)GetProcAddress(library, "D3DXCheckVersion") : nullptr;
    say("D3DX9 found while running", library != nullptr && check != nullptr && GetProcAddress(library, "D3DXNoSuchThing") == nullptr && check(32, 43) == 1);
}
static void finish_up()
{
    say("Present", call<17>(device, (const Rect *)nullptr, (const Rect *)nullptr, (HANDLE)0, (void *)nullptr) == 0);
    say("device released", release(device) == 0);
    say("Direct3D released", release(d3d) == 0);
}
extern "C" void __stdcall start()
{
    make_bmp();
    begin();
    images_and_textures();
    surfaces();
    cube();
    files();
    math_through_bridge();
    cube_and_volume_converted();
    shader_compilation();
    save_palette_normal();
    extra_image_formats();
    other_families();
    one_address();
    unsupported();
    finish_up();
    ExitProcess(failures);
}
