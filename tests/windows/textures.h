// D3DX 9 around textures, the same checks for a 32-bit and a 64-bit program: pictures, shaders and effects out of resources (textures.py),
// textures that a function of the program fills, volumes, cubes and pictures in files, normal maps, and ID3DXRenderToSurface and
// ID3DXRenderToEnvMap. What is expected comes from Microsoft's reference; where that says nothing, the comment tells what the kit does.
#pragma once
namespace textures {

enum : u32 { ARGB = 21, XRGB = 22, FLOATS = 116, D24S8 = 75, MANAGED = 1, SYSTEM = 2, SCREEN = 0, TARGET = 1, SAME = 0xffffffff };
enum : int { BAD_CALL = (int)0x8876086c, BAD_DATA = (int)0x88760b59 };
enum { BMP, JPG, TGA, PNG, DDS, PPM, DIB, HDR, PFM };
struct Locked { int pitch; unsigned char *bits; };
struct LockedBox { int row, slice; unsigned char *bits; };
struct Info { u32 width, height, depth, mips, format, type, file; };
struct Box { u32 left, top, right, bottom, front, back; };
struct View { u32 x, y, width, height; float low, high; };
struct RtsDesc { u32 width, height, format; int depth; u32 depth_format; };

static void *library, *device;
template <class... A> static int d3dx(const char *name, A... arguments)
{
    void *function = GetProcAddress(library, name);
    return function ? ((int(OWN_CALL *)(A...))function)(arguments...) : 0x7fffffff;
}
static u32 let_go(void *object) { return object ? call<2, u32>(object) : 0; }
static const char *number(int n) { return (const char *)(size_t)n; }

static u32 dot(void *texture, u32 level, u32 x, u32 y) // of a texture in memory that can be looked at
{
    Locked locked = {};
    if (call<19>(texture, level, &locked, (void *)nullptr, 16u)) return 0xdeadbeef;
    const u32 found = *(u32 *)(locked.bits + y * locked.pitch + x * 4);
    return call<20>(texture, level), found;
}
static u32 dot_of_cube(void *texture, u32 face, u32 level, u32 x, u32 y)
{
    Locked locked = {};
    if (call<19>(texture, face, level, &locked, (void *)nullptr, 16u)) return 0xdeadbeef;
    const u32 found = *(u32 *)(locked.bits + y * locked.pitch + x * 4);
    return call<20>(texture, face, level), found;
}
static u32 dot_of_volume(void *texture, u32 level, u32 x, u32 y, u32 z)
{
    LockedBox locked = {};
    if (call<19>(texture, level, &locked, (void *)nullptr, 16u)) return 0xdeadbeef;
    const u32 found = *(u32 *)(locked.bits + z * locked.slice + y * locked.row + x * 4);
    return call<20>(texture, level), found;
}
static bool about(u32 a, u32 b, int far_off)
{
    for (int i = 0; i < 32; i += 8) {
        const int d = (int)(a >> i & 255) - (int)(b >> i & 255);
        if (d > far_off || d < -far_off) return false;
    }
    return true;
}

static void resources()
{
    Info info = {}, bitmap = {};
    say("resources: what a picture is, by name and by number",
        d3dx("D3DXGetImageInfoFromResourceA", (void *)nullptr, "PICTURE", &info) == 0 && info.width == 2 && info.height == 2 && info.file == DDS && info.format == ARGB
            && d3dx("D3DXGetImageInfoFromResourceW", (void *)nullptr, number(5), &bitmap) == 0 && bitmap.width == 2 && bitmap.file == DIB);
    void *texture = nullptr;
    say("resources: a texture", d3dx("D3DXCreateTextureFromResourceA", device, (void *)nullptr, "PICTURE", &texture) == 0 && dot(texture, 0, 1, 0) == 0xff445566 && dot(texture, 0, 0, 1) == 0xff778899);
    let_go(texture);
    say("resources: a bitmap, with a wide name's call",
        d3dx("D3DXCreateTextureFromResourceW", device, (void *)nullptr, (const wchar_t *)number(5), &texture) == 0 && (dot(texture, 0, 0, 0) & 0xffffff) == 0x0000ff && (dot(texture, 0, 0, 1) & 0xffffff) == 0xff0000);
    let_go(texture);
    info = {}, texture = nullptr;
    say("resources: fifteen arguments",
        d3dx("D3DXCreateTextureFromResourceExW", device, (void *)nullptr, L"PICTURE", 2u, 2u, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0xff112233u, &info, (void *)nullptr, &texture) == 0 && info.width == 2
            && dot(texture, 0, 0, 0) == 0 && dot(texture, 0, 1, 0) == 0xff445566);
    void *surface = nullptr;
    const int part[] = {1, 1, 2, 2}, from[] = {0, 0, 1, 1};
    say("resources: into a part of a surface",
        call<18>(texture, 0u, &surface) == 0 && d3dx("D3DXLoadSurfaceFromResourceA", surface, (void *)nullptr, part, (void *)nullptr, "PICTURE", from, 1u, 0u, (void *)nullptr) == 0
            && dot(texture, 0, 1, 1) == 0xff112233 && dot(texture, 0, 1, 0) == 0xff445566);
    let_go(surface), let_go(texture);

    void *cube = nullptr, *volume = nullptr, *slices = nullptr;
    say("resources: a cube", d3dx("D3DXCreateCubeTextureFromResourceA", device, (void *)nullptr, number(7), &cube) == 0 && dot_of_cube(cube, 0, 0, 0, 0) == 0xff000001 && dot_of_cube(cube, 5, 0, 0, 0) == 0xff000006);
    let_go(cube), cube = nullptr;
    say("resources: a cube with every argument",
        d3dx("D3DXCreateCubeTextureFromResourceExA", device, (void *)nullptr, number(7), 1u, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0u, &info, (void *)nullptr, &cube) == 0 && info.type == 5 && dot_of_cube(cube, 2, 0, 0, 0) == 0xff000003);
    let_go(cube);
    say("resources: a volume", d3dx("D3DXCreateVolumeTextureFromResourceW", device, (void *)nullptr, (const wchar_t *)number(8), &volume) == 0 && dot_of_volume(volume, 0, 0, 0, 1) == 0xff0000bb);
    let_go(volume), volume = nullptr;
    say("resources: a volume with every argument",
        d3dx("D3DXCreateVolumeTextureFromResourceExA", device, (void *)nullptr, number(8), 1u, 1u, 2u, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0u, &info, (void *)nullptr, &volume) == 0 && info.depth == 2);
    const Box one = {0, 0, 1, 1, 0, 1}, other = {0, 0, 1, 1, 1, 2};
    say("resources: a slice of a volume into another",
        call<18>(volume, 0u, &slices) == 0 && d3dx("D3DXLoadVolumeFromResourceA", slices, (void *)nullptr, &one, (void *)nullptr, number(8), &other, 1u, 0u, (void *)nullptr) == 0
            && dot_of_volume(volume, 0, 0, 0, 0) == 0xff0000bb);
    let_go(slices), let_go(volume);

    struct Macro { const char *name, *value; } macros[] = {{"SCALE", "2"}, {nullptr, nullptr}};
    void *code = nullptr, *errors = nullptr, *table = nullptr;
    say("resources: a shader is compiled",
        d3dx("D3DXCompileShaderFromResourceA", (void *)nullptr, "SHADER", macros, (void *)nullptr, "main", "ps_2_0", 0u, &code, &errors, &table) == 0 && code && table && *call<3, u32 *>(code) == 0xffff0200);
    let_go(code), let_go(errors), let_go(table), code = errors = nullptr;
    say("resources: assembled", d3dx("D3DXAssembleShaderFromResourceW", (void *)nullptr, L"ASSEMBLED", (void *)nullptr, (void *)nullptr, 0u, &code, &errors) == 0 && code && *call<3, u32 *>(code) == 0xffff0200);
    let_go(code), let_go(errors), code = errors = nullptr;
    say("resources: through the preprocessor", d3dx("D3DXPreprocessShaderFromResourceA", (void *)nullptr, "SHADER", macros, (void *)nullptr, &code, &errors) == 0 && code && call<4, u32>(code) > 20);
    let_go(code), let_go(errors), errors = nullptr;
    void *effect = nullptr;
    say("resources: an effect", d3dx("D3DXCreateEffectFromResourceA", device, (void *)nullptr, "EFFECT", (void *)nullptr, (void *)nullptr, 0u, (void *)nullptr, &effect, &errors) == 0 && effect);
    let_go(effect), let_go(errors), effect = errors = nullptr;
    say("resources: an effect with every argument",
        d3dx("D3DXCreateEffectFromResourceExW", device, (void *)nullptr, L"EFFECT", (void *)nullptr, (void *)nullptr, (const char *)nullptr, 0u, (void *)nullptr, &effect, &errors) == 0 && effect);
    let_go(effect), let_go(errors);
    texture = effect = (void *)1;
    say("resources: none of that name leaves nothing behind",
        d3dx("D3DXCreateTextureFromResourceA", device, (void *)nullptr, "NOBODY", &texture) == BAD_DATA && !texture && d3dx("D3DXGetImageInfoFromResourceA", (void *)nullptr, number(99), &info) == BAD_DATA
            && d3dx("D3DXCreateEffectFromResourceA", device, (void *)nullptr, number(5), (void *)nullptr, (void *)nullptr, 0u, (void *)nullptr, &effect, (void *)nullptr) == BAD_DATA && !effect
            && d3dx("D3DXCreateTextureFromResourceA", device, (void *)nullptr, (const char *)nullptr, &texture) == BAD_CALL);
}

// -- Filling ---------------------------------------------------------------------------------------------------------------

static int calls;
static float last_size[3];
static void OWN_CALL flat(float *out, const float *at, const float *size, void *data)
{
    ++calls, last_size[0] = size[0], last_size[1] = size[1];
    out[0] = at[0], out[1] = at[1], out[2] = *(float *)data, out[3] = 1;
}
static void OWN_CALL deep(float *out, const float *at, const float *size, void *data)
{
    ++calls;
    for (int i = 0; i < 3; ++i) out[i] = at[i] * ((float *)data)[0] + ((float *)data)[1], last_size[i] = size[i];
    out[3] = 0;
}
static void filled()
{
    void *texture = nullptr, *cube = nullptr, *volume = nullptr;
    float blue = 0.2f, straight[] = {1, 0}, halves[] = {0.5f, 0.5f};
    calls = 0;
    say("fill: each dot of each level, at its middle", // 0.125 and 0.625 of 255
        call<23>(device, 4u, 4u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &texture, (void *)nullptr) == 0 && d3dx("D3DXFillTexture", texture, flat, &blue) == 0 && calls == 21
            && about(dot(texture, 0, 0, 2), 0xff209f33, 1) && about(dot(texture, 1, 1, 0), 0xffbf4033, 1) && about(dot(texture, 2, 0, 0), 0xff808033, 1) && last_size[0] == 1);
    let_go(texture);
    calls = 0;
    say("fill: a cube gets directions from -1 to 1",
        call<25>(device, 2u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &cube, (void *)nullptr) == 0 && d3dx("D3DXFillCubeTexture", cube, deep, halves) == 0 && calls == 24 && last_size[0] == 1
            && about(dot_of_cube(cube, 0, 0, 0, 0), 0x00ffbfbf, 1)     // +x: right is -z, down is -y
            && about(dot_of_cube(cube, 3, 0, 1, 0), 0x00bf00bf, 1)     // -y: right is x, down is -z
            && about(dot_of_cube(cube, 5, 0, 0, 1), 0x00bf4000, 1));   // -z: right is -x
    let_go(cube);
    calls = 0;
    say("fill: a volume", call<24>(device, 2u, 1u, 4u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &volume, (void *)nullptr) == 0 && d3dx("D3DXFillVolumeTexture", volume, deep, straight) == 0 && calls == 8
            && about(dot_of_volume(volume, 0, 1, 0, 3), 0x00bf80df, 1) && last_size[2] == 0.25f);
    say("fill: another kind of texture is refused", d3dx("D3DXFillTexture", volume, flat, &blue) == BAD_CALL && d3dx("D3DXFillVolumeTexture", volume, (void *)nullptr, straight) == BAD_CALL);
    let_go(volume);
}

// -- Files -----------------------------------------------------------------------------------------------------------------

static bool read_info(void *buffer, Info &info) { return d3dx("D3DXGetImageInfoFromFileInMemory", call<3, void *>(buffer), call<4, u32>(buffer), &info) == 0; }
static void saved()
{
    void *volume = nullptr, *level = nullptr, *buffer = nullptr, *again = nullptr;
    float straight[] = {1, 0};
    call<24>(device, 4u, 2u, 3u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &volume, (void *)nullptr);
    d3dx("D3DXFillVolumeTexture", volume, deep, straight), call<18>(volume, 0u, &level);
    Info info = {};
    say("saved: a volume", d3dx("D3DXSaveVolumeToFileInMemory", &buffer, (int)DDS, level, (void *)nullptr, (void *)nullptr) == 0 && read_info(buffer, info) && info.width == 4 && info.height == 2
            && info.depth == 3 && info.type == 4 && info.format == ARGB);
    say("saved: and read again", d3dx("D3DXCreateVolumeTextureFromFileInMemoryEx", device, call<3, void *>(buffer), call<4, u32>(buffer), 4u, 2u, 3u, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0u, (void *)nullptr, (void *)nullptr, &again) == 0
            && dot_of_volume(again, 0, 3, 1, 2) == dot_of_volume(volume, 0, 3, 1, 2) && dot_of_volume(again, 0, 0, 0, 1) == dot_of_volume(volume, 0, 0, 0, 1));
    let_go(buffer), let_go(again), buffer = again = nullptr;
    const Box part = {1, 1, 3, 2, 1, 3};
    say("saved: a part of it, into a file",
        d3dx("D3DXSaveVolumeToFileA", "part.dds", (int)DDS, level, (void *)nullptr, &part) == 0 && d3dx("D3DXCreateVolumeTextureFromFileExA", device, "part.dds", SAME - 1, SAME - 1, SAME - 1, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0u, &info, (void *)nullptr, &again) == 0
            && info.width == 2 && info.height == 1 && info.depth == 2 && dot_of_volume(again, 0, 1, 0, 1) == dot_of_volume(volume, 0, 2, 1, 2));
    let_go(again), DeleteFileA("part.dds");
    say("saved: one slice as a picture, by a wide name", // which one is not told: the first
        d3dx("D3DXSaveVolumeToFileW", L"slice.bmp", (int)BMP, level, (void *)nullptr, (void *)nullptr) == 0 && d3dx("D3DXGetImageInfoFromFileA", "slice.bmp", &info) == 0 && info.width == 4 && info.depth == 1);
    DeleteFileA("slice.bmp");
    say("saved: not as what D3DX does not write", d3dx("D3DXSaveVolumeToFileInMemory", &buffer, (int)TGA, level, (void *)nullptr, (void *)nullptr) == BAD_CALL && !buffer);
    let_go(level), let_go(volume);

    void *cube = nullptr, *texture = nullptr;
    float halves[] = {0.5f, 0.5f}, blue = 0.2f;
    call<25>(device, 4u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &cube, (void *)nullptr), d3dx("D3DXFillCubeTexture", cube, deep, halves);
    say("saved: a cube with its levels", d3dx("D3DXSaveTextureToFileInMemory", &buffer, (int)DDS, cube, (void *)nullptr) == 0 && read_info(buffer, info) && info.type == 5 && info.mips == 3
            && d3dx("D3DXCreateCubeTextureFromFileInMemory", device, call<3, void *>(buffer), call<4, u32>(buffer), &again) == 0 && dot_of_cube(again, 4, 1, 1, 0) == dot_of_cube(cube, 4, 1, 1, 0));
    let_go(buffer), let_go(again), let_go(cube), buffer = again = nullptr;

    call<23>(device, 16u, 16u, 0u, 0u, (u32)0x35545844 /* DXT5 */, (u32)MANAGED, &texture, (void *)nullptr), d3dx("D3DXFillTexture", texture, flat, &blue);
    say("saved: a compressed texture as it is", d3dx("D3DXSaveTextureToFileInMemory", &buffer, (int)DDS, texture, (void *)nullptr) == 0 && read_info(buffer, info) && info.format == 0x35545844 && info.mips == 5
            && call<4, u32>(buffer) == 128 + 256 + 64 + 16 * 3);
    let_go(buffer), let_go(texture), buffer = nullptr;

    void *surface = nullptr;
    call<23>(device, 16u, 8u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &texture, (void *)nullptr), d3dx("D3DXFillTexture", texture, flat, &blue), call<18>(texture, 0u, &surface);
    static const struct { int file; const char *what; int far_off; } KINDS[] = {{JPG, "saved: .jpg", 24}, {HDR, "saved: .hdr", 3}, {PFM, "saved: .pfm", 1}, {DIB, "saved: .dib", 0}, {PNG, "saved: .png", 0}};
    for (const auto &kind : KINDS) {
        bool good = d3dx("D3DXSaveSurfaceToFileInMemory", &buffer, kind.file, surface, (void *)nullptr, (void *)nullptr) == 0 && read_info(buffer, info) && (int)info.file == kind.file && info.width == 16 && info.height == 8;
        good = good && d3dx("D3DXCreateTextureFromFileInMemoryEx", device, call<3, void *>(buffer), call<4, u32>(buffer), 16u, 8u, 1u, 0u, (u32)ARGB, (u32)MANAGED, 1u, 1u, 0u, (void *)nullptr, (void *)nullptr, &again) == 0;
        for (u32 i = 0; good && i < 16; ++i) good = about(dot(again, 0, i, i / 2), dot(texture, 0, i, i / 2), kind.far_off);
        say(kind.what, good);
        let_go(buffer), let_go(again), buffer = again = nullptr;
    }
    let_go(surface), let_go(texture);
}

static void OWN_CALL hill(float *out, const float *at, const float *, void *) { out[0] = out[1] = out[2] = at[0], out[3] = 1; }
static void normals()
{
    void *heights = nullptr, *normal = nullptr;
    call<23>(device, 8u, 8u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &heights, (void *)nullptr), d3dx("D3DXFillTexture", heights, hill, (void *)nullptr);
    call<23>(device, 8u, 8u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &normal, (void *)nullptr);
    // One dot goes up by 1/8: the slope at 8 times that is 1. A level further by 1/4: 2. The last level is flat.
    say("normal map: every level", d3dx("D3DXComputeNormalMap", normal, heights, (void *)nullptr, 0u, 0u, 8.f) == 0 && about(dot(normal, 0, 3, 3), 0xff2580da, 2) && about(dot(normal, 1, 1, 1), 0xff0e80b8, 2)
            && about(dot(normal, 3, 0, 0), 0xff8080ff, 1));
    void *single = nullptr;
    call<23>(device, 8u, 8u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &single, (void *)nullptr), d3dx("D3DXFillTexture", single, hill, (void *)nullptr);
    say("normal map: also where the heights have one level", d3dx("D3DXComputeNormalMap", normal, single, (void *)nullptr, 0u, 0u, 8.f) == 0 && about(dot(normal, 1, 1, 1), 0xff0e80b8, 2));
    let_go(single), let_go(heights), let_go(normal);
}

// -- Drawing into surfaces ---------------------------------------------------------------------------------------------------

static void clear(u32 color) { call<43>(device, 0u, (void *)nullptr, 1u, color, 1.f, 0u); }
static u32 drawn(void *texture, u32 level, u32 x, u32 y, u32 size) // a dot of a texture in the card's memory
{
    void *surface = nullptr, *copy = nullptr;
    Locked locked = {};
    u32 found = 0xdeadbeef;
    call<18>(texture, level, &surface);
    if (call<36>(device, size, size, (u32)ARGB, (u32)SYSTEM, &copy, (void *)nullptr) == 0 && call<32>(device, surface, copy) == 0 && call<13>(copy, &locked, (void *)nullptr, 16u) == 0)
        found = *(u32 *)(locked.bits + y * locked.pitch + x * 4), call<14>(copy);
    return let_go(copy), let_go(surface), found;
}
static void render_to_surface()
{
    void *before = nullptr, *after = nullptr, *render = nullptr, *texture = nullptr, *plain = nullptr, *surface = nullptr;
    View view = {}, narrow = {8, 0, 8, 16, 0, 1};
    RtsDesc desc = {};
    call<38>(device, 0u, &before);
    say("render to surface: made", d3dx("D3DXCreateRenderToSurface", device, 16u, 16u, (u32)ARGB, 1, (u32)D24S8, &render) == 0 && call<4>(render, &desc) == 0 && desc.width == 16 && desc.format == ARGB && desc.depth && desc.depth_format == D24S8);
    call<23>(device, 16u, 16u, 0u, (u32)TARGET, (u32)ARGB, (u32)SCREEN, &texture, (void *)nullptr), call<18>(texture, 0u, &surface);
    say("render to surface: a scene", call<5>(render, surface, (void *)nullptr) == 0 && call<5>(render, surface, (void *)nullptr) == BAD_CALL);
    clear(0xff0000ff);
    say("render to surface: ends, with the smaller levels", call<6>(render, SAME) == 0 && drawn(texture, 0, 3, 3, 16) == 0xff0000ff && drawn(texture, 4, 0, 0, 1) == 0xff0000ff && call<6>(render, SAME) == BAD_CALL);
    call<5>(render, surface, &narrow), clear(0xffff0000), call<6>(render, 1u);
    say("render to surface: a viewport, and no smaller levels", drawn(texture, 0, 3, 3, 16) == 0xff0000ff && drawn(texture, 0, 12, 3, 16) == 0xffff0000 && drawn(texture, 4, 0, 0, 1) == 0xff0000ff);
    let_go(surface), let_go(texture);
    // What the card cannot draw into gets a copy.
    call<23>(device, 16u, 16u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &plain, (void *)nullptr), call<18>(plain, 0u, &surface);
    say("render to surface: a texture that is no target", call<5>(render, surface, (void *)nullptr) == 0);
    clear(0xff00ff00);
    say("render to surface: gets a copy", call<6>(render, SAME) == 0 && dot(plain, 0, 5, 5) == 0xff00ff00 && dot(plain, 2, 1, 1) == 0xff00ff00);
    let_go(surface), let_go(plain);
    call<38>(device, 0u, &after), call<48>(device, &view);
    say("render to surface: the device draws where it did", before == after && view.width == 64 && view.height == 64);
    let_go(before), let_go(after);
    say("render to surface: another size is refused", call<23>(device, 8u, 8u, 1u, (u32)TARGET, (u32)ARGB, (u32)SCREEN, &texture, (void *)nullptr) == 0 && call<18>(texture, 0u, &surface) == 0 && call<5>(render, surface, (void *)nullptr) == BAD_CALL);
    let_go(surface), let_go(texture);
    say("render to surface: let go", call<7>(render) == 0 && call<8>(render) == 0 && let_go(render) == 0);
}
static void render_to_map()
{
    static const u32 FACES[] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffff00, 0xffff00ff, 0xff00ffff}; // +x -x +y -y +z -z
    void *map = nullptr, *cube = nullptr, *front = nullptr, *back = nullptr;
    say("environment map: made", d3dx("D3DXCreateRenderToEnvMap", device, 32u, 0u, (u32)ARGB, 0, 0u, &map) == 0 && map && call<9>(map, 0, SAME) == BAD_CALL);
    call<25>(device, 32u, 0u, 0u, (u32)ARGB, (u32)MANAGED, &cube, (void *)nullptr);
    bool good = call<5>(map, cube) == 0;
    for (int i = 0; i < 6; ++i) good = good && call<9>(map, i, SAME) == 0, clear(FACES[i]);
    good = good && call<10>(map, SAME) == 0;
    for (u32 i = 0; i < 6; ++i) good = good && dot_of_cube(cube, i, 0, 7, 9) == FACES[i] && dot_of_cube(cube, i, 5, 0, 0) == FACES[i];
    say("environment map: six faces of a cube", good);
    let_go(cube);
    call<23>(device, 32u, 32u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &front, (void *)nullptr), call<23>(device, 32u, 32u, 1u, 0u, (u32)ARGB, (u32)MANAGED, &back, (void *)nullptr);
    const auto draw = [&](int begun) {
        good = begun == 0;
        for (int i = 0; i < 6; ++i) good = good && call<9>(map, i, 1u) == 0, clear(FACES[i]);
        good = good && call<10>(map, 1u) == 0;
    };
    // A ball that is looked at along z mirrors in its middle what is behind who looks, on its right what is there, at its rim what is behind it.
    draw(call<6>(map, front));
    say("environment map: a sphere", good && dot(front, 0, 16, 16) == FACES[5] && dot(front, 0, 26, 16) == FACES[0] && dot(front, 0, 5, 16) == FACES[1] && dot(front, 0, 16, 5) == FACES[2] && dot(front, 0, 0, 0) == FACES[4]);
    draw(call<7>(map, front, back));
    say("environment map: two half spheres", good && dot(front, 0, 16, 16) == FACES[4] && dot(back, 0, 16, 16) == FACES[5] && dot(front, 0, 25, 16) == FACES[4] && dot(front, 0, 30, 16) == FACES[0] && dot(back, 0, 16, 1) == FACES[2]);
    draw(call<8>(map, front, back));
    say("environment map: two parabolic maps", good && dot(front, 0, 16, 16) == FACES[4] && dot(back, 0, 16, 16) == FACES[5] && dot(front, 0, 25, 16) == FACES[0] && dot(back, 0, 16, 25) == FACES[3]);
    let_go(front), let_go(back);
    say("environment map: let go", let_go(map) == 0);
}

static void check(void *on)
{
    device = on, library = LoadLibraryA("d3dx9_43.dll");
    resources(), filled(), saved(), normals(), render_to_surface(), render_to_map();
}

} // namespace textures
