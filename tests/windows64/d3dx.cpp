// D3DX: pictures from files, empty textures, shaders in HLSL, and the calls that the kit does not have.
#include "objects.h"
#include "own_folder.h"
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct Locked { int pitch; u8 *bits; };
struct LockedBox { int row, slice; u8 *bits; };
struct ImageInfo { u32 width, height, depth, mips, format, resource_type, file_format; };
struct Macro { const char *name, *value; };
API void *Direct3DCreate9(u32);
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int DeleteFileA(const char *);
API int D3DXGetImageInfoFromFileA(const char *, ImageInfo *);
API int D3DXGetImageInfoFromFileW(const wchar_t *, ImageInfo *);
API int D3DXCreateTexture(void *, u32, u32, u32, u32, u32, u32, void **);
API int D3DXCreateCubeTexture(void *, u32, u32, u32, u32, u32, void **);
API int D3DXCreateVolumeTexture(void *, u32, u32, u32, u32, u32, u32, u32, void **);
API int D3DXCreateTextureFromFileA(void *, const char *, void **);
API int D3DXCreateTextureFromFileW(void *, const wchar_t *, void **);
API int D3DXCreateTextureFromFileExW(void *, const wchar_t *, u32, u32, u32, u32, u32, u32, u32, u32, u32, ImageInfo *, void *, void **);
API int D3DXCreateCubeTextureFromFileA(void *, const char *, void **);
API int D3DXCreateCubeTextureFromFileExW(void *, const wchar_t *, u32, u32, u32, u32, u32, u32, u32, u32, ImageInfo *, void *, void **);
API int D3DXCreateVolumeTextureFromFileW(void *, const wchar_t *, void **);
API int D3DXCreateVolumeTextureFromFileExA(void *, const char *, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, ImageInfo *, void *, void **);
API int D3DXLoadSurfaceFromFileW(void *, const void *, const Rect *, const wchar_t *, const Rect *, u32, u32, ImageInfo *);
API int D3DXLoadVolumeFromFileW(void *, const void *, const void *, const wchar_t *, const void *, u32, u32, ImageInfo *);
API int D3DXCompileShader(const char *, u32, const Macro *, void *, const char *, const char *, u32, void **, void **, void **);
API int D3DXCompileShaderFromFileA(const char *, const Macro *, void *, const char *, const char *, u32, void **, void **, void **);
API int D3DXCompileShaderFromFileW(const wchar_t *, const Macro *, void *, const char *, const char *, u32, void **, void **, void **);
API int D3DXCreateEffectCompiler(const char *, u32, const Macro *, void *, u32, void **, void **);
enum : u32 { XRGB = 22, ARGB = 21, MANAGED = 1, EACH = 0xffffffff };
enum : int { NOT_DONE = (int)0x80004001, BAD_CALL = (int)0x8876086c, BAD_DATA = (int)0x88760b59, BAD_ARGUMENT = (int)0x80070057 };

static void *device;
static void write(const char *name, const void *bytes, u32 size)
{
    u32 done = 0;
    HANDLE file = CreateFileA(name, 0x40000000, 0, nullptr, 2, 0x80, nullptr);
    if (!WriteFile(file, bytes, size, &done, nullptr) || done != size) say("a file is written", false);
    CloseHandle(file);
}
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static u32 first_dot(void *texture)
{
    Locked locked = {};
    if (call<19>(texture, 0u, &locked, (Rect *)nullptr, 0u)) return 0xdead;
    const u32 dot = *(u32 *)locked.bits;
    call<20>(texture, 0u);
    return dot;
}

static void pictures()
{
    static u8 bitmap[54 + 16] = {'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0};
    for (int i = 0; i < 16; ++i) bitmap[54 + i] = (u8)(i % 8 < 3 ? 0x40 : i % 8 < 6 ? 0x80 : 0);
    write("dots.bmp", bitmap, sizeof bitmap);
    ImageInfo info = {}, wide = {};
    say("what is in a file", D3DXGetImageInfoFromFileA("dots.bmp", &info) == 0 && info.width == 2 && info.height == 2 && info.file_format == 0 && D3DXGetImageInfoFromFileW(L"dots.bmp", &wide) == 0 && wide.width == 2);
    void *texture = nullptr;
    say("a texture from it", D3DXCreateTextureFromFileA(device, "dots.bmp", &texture) == 0 && (first_dot(texture) & 0xffffff) == 0x404040);
    release(texture);
    say("with a wide name", D3DXCreateTextureFromFileW(device, L"dots.bmp", &texture) == 0 && (first_dot(texture) & 0xffffff) == 0x404040);
    release(texture);
    info = {};
    say("fourteen arguments", D3DXCreateTextureFromFileExW(device, L"dots.bmp", 2, 2, 1, 0, ARGB, MANAGED, 1, 1, 0xff404040, &info, nullptr, &texture) == 0 && info.height == 2 && first_dot(texture) == 0);
    void *level = nullptr;
    const Rect right = {1, 0, 2, 1}, left = {0, 0, 1, 1};
    say("a part of it in a surface", call<18>(texture, 0u, &level) == 0 && D3DXLoadSurfaceFromFileW(level, nullptr, &left, L"dots.bmp", &right, 1, 0, &info) == 0 && first_dot(texture) == 0xff808080);
    release(level), release(texture);
    texture = (void *)1;
    say("no such file", D3DXCreateTextureFromFileA(device, "none.bmp", &texture) == BAD_DATA && !texture && D3DXGetImageInfoFromFileA("none.bmp", &info) == BAD_DATA);
    texture = (void *)1;
    say("no name, no device", D3DXCreateTextureFromFileA(device, nullptr, &texture) == BAD_CALL && !texture && D3DXCreateTextureFromFileA(nullptr, "dots.bmp", &texture) == BAD_CALL);
    DeleteFileA("dots.bmp");
}

// A .dds file of 2x2 dots: a cube of six faces, or a volume two deep. Each layer has its number for a colour.
static void dds(const char *name, bool cube)
{
    static u32 file[32 + 24];
    for (u32 &word : file) word = 0;
    const u32 layers = cube ? 6 : 2;
    file[0] = 0x20534444, file[1] = 124, file[2] = cube ? 0x1007 : 0x801007, file[3] = file[4] = 2, file[6] = cube ? 0 : 2;
    file[19] = 32, file[20] = 0x41, file[22] = 32, file[23] = 0xff0000, file[24] = 0xff00, file[25] = 0xff, file[26] = 0xff000000;
    file[27] = 0x1008, file[28] = cube ? 0xfe00 : 0x200000;
    for (u32 i = 0; i < layers * 4; ++i) file[32 + i] = 0xff000000 + i / 4 + 1;
    write(name, file, 128 + layers * 16);
}
static void deeper()
{
    dds("cube.dds", true), dds("deep.dds", false);
    void *cube = nullptr, *deep = nullptr, *level = nullptr;
    Locked face = {};
    say("a cube from a file", D3DXCreateCubeTextureFromFileA(device, "cube.dds", &cube) == 0 && call<19>(cube, 5u, 0u, &face, (Rect *)nullptr, 0u) == 0 && *(u32 *)face.bits == 0xff000006);
    call<20>(cube, 5u, 0u), release(cube);
    ImageInfo info = {};
    say("thirteen arguments", D3DXCreateCubeTextureFromFileExW(device, L"cube.dds", 2, 1, 0, ARGB, MANAGED, 1, 1, 0, &info, nullptr, &cube) == 0 && info.resource_type == 5);
    release(cube);
    LockedBox box = {};
    say("a volume from a file", D3DXCreateVolumeTextureFromFileW(device, L"deep.dds", &deep) == 0 && call<19>(deep, 0u, &box, (void *)nullptr, 0u) == 0 && *(u32 *)(box.bits + box.slice) == 0xff000002);
    call<20>(deep, 0u), release(deep);
    say("sixteen less one", D3DXCreateVolumeTextureFromFileExA(device, "deep.dds", 2, 2, 2, 1, 0, ARGB, MANAGED, 1, 1, 0xff000001, &info, nullptr, &deep) == 0 && info.depth == 2
        && call<18>(deep, 0u, &level) == 0 && call<19>(deep, 0u, &box, (void *)nullptr, 0u) == 0 && *(u32 *)box.bits == 0);
    call<20>(deep, 0u);
    say("into one that is there", D3DXLoadVolumeFromFileW(level, nullptr, nullptr, L"deep.dds", nullptr, 1, 0, nullptr) == 0 && call<19>(deep, 0u, &box, (void *)nullptr, 0u) == 0 && *(u32 *)box.bits == 0xff000001);
    call<20>(deep, 0u), release(level), release(deep);
    DeleteFileA("cube.dds"), DeleteFileA("deep.dds");
}
static void empty()
{
    void *texture = nullptr;
    say("an empty texture with all its levels", D3DXCreateTexture(device, 8, 8, EACH, 0, ARGB, MANAGED, &texture) == 0 && call<13, u32>(texture) == 4 && release(texture) == 0);
    say("an empty cube", D3DXCreateCubeTexture(device, 4, EACH, 0, ARGB, MANAGED, &texture) == 0 && call<13, u32>(texture) == 3 && release(texture) == 0);
    say("an empty volume", D3DXCreateVolumeTexture(device, 4, 4, 4, 1, 0, ARGB, MANAGED, &texture) == 0 && call<13, u32>(texture) == 1 && release(texture) == 0);
}

static const char source[] = "#include \"scale.h\"\nfloat4 shift : register(c1);\nstruct In { float3 pos : POSITION; };\nstruct Out { float4 pos : POSITION; };\n"
                             "Out main(In v) { Out o; o.pos = float4(v.pos.x * SCALE + shift.x, v.pos.y, v.pos.z, LAST); return o; }\n";
static const char scale[] = "#define SCALE 2.0\n";
static int opened, closed;
static int open_one(void *, u32 kind, const char *name, const void *parent, const void **data, u32 *size)
{
    return opened += kind == 0 && same(name, "scale.h") && parent == source, *data = scale, *size = sizeof scale - 1, 0;
}
static int close_one(void *, const void *data) { return closed += data == scale, 0; }
static const void *const table[] = {(const void *)open_one, (const void *)close_one};
static u8 *bytes_of(void *buffer) { return call<3, u8 *>(buffer); }
static bool is_shader(void *code) { return code && *(u32 *)bytes_of(code) == 0xfffe0300 && *(u32 *)(bytes_of(code) + call<4, u32>(code) - 4) == 0xffff; }
static void shaders()
{
    const void *const *include = table;
    const Macro macros[] = {{"LAST", "1.0"}, {nullptr, nullptr}};
    void *code = nullptr, *errors = nullptr, *constants = nullptr, *shader = nullptr;
    say("a shader", D3DXCompileShader(source, sizeof source - 1, macros, &include, "main", "vs_3_0", 0, &code, &errors, &constants) == 0 && is_shader(code) && !errors);
    say("the program gives the included text", opened == 1 && closed == 1);
    say("Direct3D takes it", call<91>(device, bytes_of(code), &shader) == 0 && shader && release(shader) == 0);
    const u8 *at = constants ? bytes_of(constants) : nullptr;
    const u32 *head = (const u32 *)at;
    say("its constants", at && head[0] == 28 && head[2] == 0xfffe0300 && head[3] == 1 && same((const char *)at + *(const u32 *)(at + head[4]), "shift") && *(const u16 *)(at + head[4] + 6) == 1);
    const float moved[4] = {1, 2, 3, 4};
    float found[4] = {};
    say("one of them by its name", constants && call<19>(constants, device, "shift", moved) == 0 && call<95>(device, 1u, found, 1u) == 0 && found[0] == 1 && found[3] == 4);
    release(constants);
    say("a buffer ends", release(code) == 0);
    say("a mistake in words", D3DXCompileShader("float4 main() { return", 22, nullptr, nullptr, "main", "ps_3_0", 0, &code, &errors, &constants) == BAD_CALL && !code && !constants && errors && *bytes_of(errors));
    release(errors);
    say("flags that nobody has", D3DXCompileShader(source, sizeof source - 1, macros, &include, "main", "vs_3_0", 0x20000, &code, &errors, nullptr) == BAD_ARGUMENT && !code && errors);
    release(errors);
    write("main.fx", source, sizeof source - 1), write("scale.h", scale, sizeof scale - 1);
    say("from a file, with what is beside it", D3DXCompileShaderFromFileA("main.fx", macros, nullptr, "main", "vs_3_0", 0, &code, &errors, nullptr) == 0 && is_shader(code));
    release(code);
    say("with a wide name", D3DXCompileShaderFromFileW(L"main.fx", macros, nullptr, "main", "vs_3_0", 0, &code, nullptr, nullptr) == 0 && is_shader(code));
    release(code);
    say("no such file", D3DXCompileShaderFromFileA("none.fx", nullptr, nullptr, "main", "vs_3_0", 0, &code, nullptr, nullptr) == BAD_DATA && !code);
    DeleteFileA("main.fx"), DeleteFileA("scale.h");
}
#define CONSTANTS_API(type) __declspec(dllimport) type
#include "../windows/shader_constants.h"
#include "../windows/drawing_objects.h"
#include "../windows/effects_drawn.h"
#include "../windows/effect_words.h"
#include "../windows/effect_whole.h"
#include "../windows/effect_stages.h"
#include "../windows/effect_fixed.h"
#include "../windows/compiled_constants.h"
#include "../windows/half_numbers.h"
#include "../windows/bounds.h"
#include "../windows/texture_requirements.h"
#include "../windows/assembled_shaders.h"
#include "../windows/refused_d3dx.h"
#include "../windows/shader_texts.h"
// A device of the program's own, as programs put before the real one. Windows' part calls its methods, one of them with a float.
static u32 patch_bits, patches, states;
static int own_nothing() { return 0; }
static int own_state(void *, u32, u32) { return ++states, 0; }
static int own_patches(void *, float segments) { return ++patches, patch_bits = *(u32 *)&segments, 0; }
static void own_device()
{
    static const void *table[119];
    for (const void *&method : table) method = (void *)own_nothing;
    table[0] = own_table[0], table[1] = own_table[1], table[2] = own_table[2], table[57] = (void *)own_state, table[79] = (void *)own_patches;
    Own own = {table, 1, 0};
    void *sprite = nullptr;
    patch_bits = 1;
    say("a sprite on the program's own device", D3DXCreateSprite(&own, &sprite) == 0 && sprite && own.count == 2);
    if (!sprite) return;
    say("it sets the device up", call<8>(sprite, 5u) == 0 && states > 5 && patches == 1); // object space, states not kept
    say("a float comes to the program's method as it is", patch_bits == 0);
    call<11>(sprite);
    say("the device is let go", release(sprite) == 0 && own.count == 1);
}
static void effect_file() // what it includes lies beside it
{
    static const char text[] = "#include \"part.fxh\"\ntechnique t { pass p { VertexShader = compile vs_3_0 vertex(); } }", part[] = "float4 vertex(float4 at : POSITION) : POSITION { return at; }";
    void *effect = nullptr;
    CreateDirectoryA("deep", nullptr), write("deep/all.fx", text, sizeof text - 1), write("deep/part.fxh", part, sizeof part - 1);
    say("an effect from a file, with what it includes", D3DXCreateEffectFromFileA(device, "deep/all.fx", nullptr, nullptr, 0, nullptr, &effect, nullptr) == 0 && effect && release(effect) == 0);
    DeleteFileA("deep/all.fx"), DeleteFileA("deep/part.fxh"), RemoveDirectoryA("deep");
}
static void missing()
{
    void *compiler = (void *)1;
    say("no compiler of effects: it fails, and gives nothing", D3DXCreateEffectCompiler("x", 1, nullptr, nullptr, 0, &compiler, nullptr) == NOT_DONE && !compiler);
}

extern "C" void start()
{
    HANDLE window = make_window(64, 64);
    void *d3d = Direct3DCreate9(32);
    Present present = {64, 64, XRGB, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, 0x80000000u};
    say("a device", d3d && call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device) == 0 && device);
    if (!device) ExitProcess(1);
    {
        OwnFolder folder;
        pictures(), deeper(), empty(), shaders(), effect_file(), missing(), shader_constants::check(device), shader_constants::check_compiled(), drawing_objects::check(device), effects::check(device), effects::check_drawing(device), effects::check_words(device), effects::damaged_words(device), effects::check_whole(device), effects::check_stages(device), effects::check_fixed(device), check_half_numbers(), check_bounds(), check_texture_requirements(device), assembled::check(device), refused::check(), texts::check(device), own_device();
    }
    release(device);
    say("everything is let go", release(d3d) == 0);
    ExitProcess(failures);
}
