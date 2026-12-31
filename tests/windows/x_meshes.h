// D3DX and .x files: the same checks for a 32-bit and a 64-bit program. After meshes.h, whose helpers this uses.
#pragma once
namespace x_meshes {
using namespace meshes;

struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct Colours { float diffuse[4], ambient[4], specular[4], emissive[4], power; };
struct Material { Colours colours; const char *texture; };
struct Default { const char *name; u32 type, bytes; const void *value; };
struct Effect { const char *file; u32 count; const Default *values; };
#ifdef _WIN64
typedef unsigned long long Size;
#else
typedef u32 Size;
#endif
struct Memory { const void *at; Size size; };
static int x_error(u32 code) { return (int)(0x88760000u | code); }
enum { BAD_VALUE = 901, BAD_TYPE = 902, NOT_FOUND = 903, NO_FILE = 905, BAD_FILE_TYPE = 908, PARSE_ERROR = 912, NO_MORE = 915, BAD_DATA = 2905, NO_DATA = 2906 };
static bool same(const char *a, const char *b) { return a && b && texts::has(a, b) && texts::has(b, a); }
static bool alike(const void *a, const void *b, u32 bytes)
{
    for (u32 i = 0; i < bytes; ++i) if (((const u8 *)a)[i] != ((const u8 *)b)[i]) return false;
    return true;
}

// A square whose first corner has another normal in each face, in a frame that moves it and doubles it, and a plain triangle beside.
static const char MODEL[] = R"(xof 0303txt 0032
template Notes { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0> STRING text; DWORD count; array FLOAT numbers[count]; [...] }
Material Red { 1.0;0.5;0.25;1.0;; 8.0; 0.5;0.5;0.5;; 0.0;0.0;0.25;; TextureFilename { "wall.bmp"; } }
Frame Root {
 FrameTransformMatrix { 2.0,0.0,0.0,0.0, 0.0,2.0,0.0,0.0, 0.0,0.0,2.0,0.0, 10.0,0.0,0.0,1.0;; }
 Notes about { "a lamp"; 2; 1.5,-2.5; }
 Mesh square {
  4; 0.0;0.0;0.0;, 0.0;1.0;0.0;, 1.0;1.0;0.0;, 1.0;0.0;0.0;;
  2; 3;0,1,2;, 3;0,2,3;;
  MeshNormals { 2; 0.0;0.0;-1.0;, 0.0;1.0;0.0;; 2; 3;0,0,0;, 3;1,0,0;; }
  MeshTextureCoords { 4; 0.0;1.0;, 0.0;0.0;, 1.0;0.0;, 1.0;1.0;; }
  MeshMaterialList { 2; 2; 1,0; { Red } Material { 0.0;1.0;0.0;1.0;; 0.0; 0.0;0.0;0.0;; 0.0;0.0;0.0;;
    EffectInstance { "glow.fx"; EffectParamFloats { "Strength"; 2; 0.5,2.0; } EffectParamDWord { "Mode"; 7; } EffectParamString { "Texture0@Name"; "glow.dds"; } } } }
  XSkinMeshHeader { 2; 2; 2; }
  SkinWeights { "arm"; 2; 0,1; 1.0,0.5; 1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 5.0,0.0,0.0,1.0;; }
  SkinWeights { "leg"; 3; 1,2,3; 0.5,1.0,1.0; 1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 0.0,0.0,0.0,1.0;; }
 }
}
Mesh { 4; 0.0;0.0;5.0;, 0.0;1.0;5.0;, 1.0;1.0;5.0;, 1.0;0.0;5.0;; 1; 4;0,1,2,3;; }
)";
struct Corner { Vector at, normal; float u, v; };

static APART void loaded(void *device)
{
    void *near = nullptr, *materials = nullptr, *effects = nullptr, *mesh = nullptr;
    u32 count = 0;
    const u32 size = sizeof MODEL - 1;
    say("x: a file with two meshes and a frame", ask("D3DXLoadMeshFromXInMemory", MODEL, size, MANAGED, device, &near, &materials, &effects, &count, &mesh) == FINE && mesh && faces_of(mesh) == 4 && vertices_of(mesh) == 9
        && fvf_of(mesh) == (XYZ | NORMAL | TEX1));
    if (!mesh) return;
    const Corner *v = open_vertices<Corner>(mesh, READ_ONLY);
    say("x: moved by the frame", v && about(v[0].at, 10, 0, 0) && about(v[2].at, 12, 2, 0) && about(v[5].at, 0, 0, 5) && about(v[2].normal, 0, 0, -1));
    say("x: a corner with two normals is there twice", v && about(v[4].at, 10, 0, 0) && about(v[4].normal, 0, 1, 0) && about(v[0].normal, 0, 0, -1) && v[4].u == 0 && v[4].v == 1);
    close_vertices(mesh);
    const u16 *i = open_indices<u16>(mesh, READ_ONLY);
    say("x: a face with four corners is two", i && i[3] == 4 && i[6] == 5 && i[7] == 6 && i[8] == 7 && i[9] == 5 && i[10] == 7 && i[11] == 8);
    close_indices(mesh);
    const u32 *a = open_attributes(mesh, READ_ONLY), *n = words(near);
    say("x: parts have the numbers of all materials", count == 3 && a && a[0] == 1 && a[1] == 0 && a[2] == 2 && a[3] == 2);
    close_attributes(mesh);
    say("x: neighbours across the doubled corner", n && n[0] == NOBODY && n[2] == 1 && n[3] == 0 && n[8] == 3 && n[9] == 2);
    const Material *m = (const Material *)words(materials);
    say("x: materials", m && m[0].colours.diffuse[1] == 0.5f && m[0].colours.power == 8 && m[0].colours.specular[0] == 0.5f && m[0].colours.emissive[2] == 0.25f && m[0].colours.ambient[0] == 0 && same(m[0].texture, "wall.bmp")
        && m[1].colours.diffuse[1] == 1 && !m[1].texture && !m[2].texture);
    const Effect *e = (const Effect *)words(effects);
    say("x: an effect", e && same(e[1].file, "glow.fx") && e[1].count == 3 && same(e[1].values[0].name, "Strength") && e[1].values[0].type == 2 && e[1].values[0].bytes == 8 && ((const float *)e[1].values[0].value)[1] == 2
        && e[1].values[1].type == 3 && *(const u32 *)e[1].values[1].value == 7 && e[1].values[2].type == 1 && same((const char *)e[1].values[2].value, "glow.dds"));
    bool diffuse = false, picture = false;
    for (u32 d = 0; e && !e[0].file && d < e[0].count; ++d) {
        const Default &one = e[0].values[d];
        diffuse = diffuse || (same(one.name, "Diffuse") && one.bytes == 16 && ((const float *)one.value)[1] == 0.5f);
        picture = picture || (same(one.name, "Texture0@Name") && one.type == 1 && same((const char *)one.value, "wall.bmp"));
    }
    say("x: a material stands in for one", diffuse && picture);
    drop(mesh), drop(near), drop(materials), drop(effects);
    mesh = near = device, count = 5;
    say("x: no mesh in it", ask("D3DXLoadMeshFromXInMemory", "xof 0302txt 0032 Frame a { }", 28u, MANAGED, device, &near, nullptr, nullptr, &count, &mesh) == x_error(NO_DATA) && !mesh && !near && !count);
    say("x: a corner that is not there", ask("D3DXLoadMeshFromXInMemory", "xof 0302txt 0032 Mesh { 1; 0;0;0;; 1; 3;0,0,1;; }", 50u, MANAGED, device, nullptr, nullptr, nullptr, nullptr, &mesh) == x_error(BAD_DATA) && !mesh);
    say("x: no such file", ask("D3DXLoadMeshFromXA", "none.x", MANAGED, device, nullptr, nullptr, nullptr, nullptr, &mesh) == x_error(NO_FILE));
}

static const Guid NOTES = {0x0f1e2d3c, 0x4b5a, 0x6978, {0x87, 0x96, 0xa5, 0xb4, 0xc3, 0xd2, 0xe1, 0xf0}}, MESH = {0x3d82ab44, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
static const Guid MATERIAL = {0x3d82ab4d, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
static bool same(const Guid &a, const Guid &b) { return alike(&a, &b, sizeof a); }
static const char TEMPLATES[] = R"(xof 0303txt 0032
template Notes { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0> STRING text; DWORD count; array FLOAT numbers[count]; [...] }
template Vector { <3D82AB5E-62DA-11cf-AB39-0020AF71E433> FLOAT x; FLOAT y; FLOAT z; }
template MeshFace { <3D82AB5F-62DA-11cf-AB39-0020AF71E433> DWORD nFaceVertexIndices; array DWORD faceVertexIndices[nFaceVertexIndices]; }
template Mesh { <3D82AB44-62DA-11CF-AB39-0020AF71E433> DWORD nVertices; array Vector vertices[nVertices]; DWORD nFaces; array MeshFace faces[nFaces]; [...] }
template Matrix4x4 { <F6F23F45-7686-11cf-8F52-0040333594A3> array FLOAT matrix[16]; }
template XSkinMeshHeader { <3CF169CE-FF7C-44ab-93C0-F78F62D172E2> WORD a; WORD b; WORD c; }
template SkinWeights { <6F0D123B-BAD2-4167-A0D0-80224F25FABB> STRING name; DWORD n; array DWORD vertices[n]; array FLOAT weights[n]; Matrix4x4 offset; }
template MeshNormals { <F6F23F43-7686-11cf-8F52-0040333594A3> DWORD n; array Vector normals[n]; DWORD f; array MeshFace faces[f]; }
)";
static const char SMALL[] = R"(xof 0303txt 0032
Notes first { <11223344-5566-7788-99aa-bbccddeeff00> "one"; 3; 1.0,2.0,3.0; Notes inside { "two"; 0; ; } { last } }
Mesh bent {
 3; 0.0;0.0;0.0;, 0.0;1.0;0.0;, 1.0;0.0;0.0;;
 1; 3;0,1,2;;
 XSkinMeshHeader { 1; 2; 2; }
 SkinWeights { "arm"; 1; 0; 1.0; 1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 5.0,0.0,0.0,1.0;; }
 SkinWeights { "leg"; 2; 1,2; 1.0,1.0; 1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 0.0,0.0,0.0,1.0;; }
}
Notes last { "end"; 1; 9.0; }
)";
#pragma pack(push, 1)
struct Written { const char *text; u32 count; float numbers[2]; };
#pragma pack(pop)

static APART void objects(void *device)
{
    void *file = nullptr, *all = nullptr, *first = nullptr, *child = nullptr, *mesh_data = nullptr, *mesh = nullptr, *skin = nullptr, *materials = device;
    say("x: ID3DXFile", ask("D3DXFileCreate", &file) == FINE && file);
    if (!file) return;
    const Memory small = {SMALL, sizeof SMALL - 1};
    say("x: without templates nothing is known", call<3>(file, &small, 3u, &all) == x_error(BAD_TYPE) && !all);
    say("x: templates", call<5>(file, TEMPLATES, (Size)(sizeof TEMPLATES - 1)) == FINE && call<5>(file, "nothing", (Size)7) == x_error(BAD_FILE_TYPE));
    say("x: objects of a file", call<3>(file, &small, 3u, &all) == FINE && all);
    if (!all) return drop(file);
    Size size = 0;
    char name[16] = {};
    Guid type = {}, id = {};
    const void *data = nullptr;
    say("x: three at the top", call<4>(all, &size) == FINE && size == 3 && call<5>(all, (Size)3, &child) == x_error(NO_MORE) && !child);
    say("x: the first", call<5>(all, (Size)0, &first) == FINE && first && call<4>(first, (char *)nullptr, &size) == FINE && size == 6 && call<4>(first, name, &size) == FINE && same(name, "first") && call<5>(first, &id) == FINE
        && id.a == 0x11223344 && call<8>(first, &type) == FINE && same(type, NOTES) && !call<9>(first));
    say("x: its data", first && call<6>(first, &size, &data) == FINE && size == sizeof(void *) + 16 && same(*(const char *const *)data, "one") && *(const u32 *)((const char *)data + sizeof(void *)) == 3
        && ((const float *)((const char *)data + sizeof(void *)))[3] == 3 && call<7>(first) == FINE);
    say("x: what is in it", first && call<10>(first, &size) == FINE && size == 2 && call<11>(first, (Size)0, &child) == FINE && child && call<4>(child, name, &(size = sizeof name)) == FINE && same(name, "inside") && !call<9>(child));
    drop(child);
    say("x: a reference is the object that it names", first && call<11>(first, (Size)1, &child) == FINE && child && call<9>(child) == 1 && call<4>(child, name, &(size = sizeof name)) == FINE && same(name, "last")
        && call<11>(first, (Size)2, &child) == x_error(NO_MORE));
    drop(child);
    call<11>(first, (Size)1, &child), drop(child);
    say("x: by name and by number", call<7>(all, "inside", &child) == FINE && child && (drop(child), call<6>(all, &id, &child) == FINE) && child && call<7>(all, "none", &mesh) == x_error(NOT_FOUND) && !mesh);
    drop(child);
    u32 count = 9;
    say("x: a mesh with bones", call<7>(all, "bent", &mesh_data) == FINE && ask("D3DXLoadSkinMeshFromXof", mesh_data, MANAGED, device, nullptr, &materials, nullptr, &count, &skin, &mesh) == FINE && mesh && skin && !materials
        && !count && call<9, u32>(skin) == 2);
    if (skin) {
        const Matrix *offset = call<17, const Matrix *>(skin, 0u);
        say("x: which it knows", same(call<15, const char *>(skin, 0u), "arm") && same(call<15, const char *>(skin, 1u), "leg") && offset->m[12] == 5 && call<5, u32>(skin, 1u) == 2);
    }
    drop(skin), drop(mesh);
    say("x: what is no mesh", ask("D3DXLoadMeshFromXof", first, MANAGED, device, nullptr, nullptr, nullptr, nullptr, &mesh) == x_error(BAD_DATA) && !mesh);
    drop(mesh_data), drop(first), drop(all);

    // Written, and read again.
    for (u32 format = 0; format < 4; ++format) {
        void *saver = nullptr, *one = nullptr, *two = nullptr;
        const Written text = {"a \"text", 2, {0.1f, 1e-9f}}, plain = {"b", 2, {-3, 1e9f}};
        say("x: objects to be saved", call<4>(file, "made.x", 0u, format, &saver) == FINE && saver && call<4>(saver, &NOTES, "top", &id, (Size)sizeof plain, &plain, &one) == FINE && one
            && call<7>(one, &NOTES, "below", (Guid *)nullptr, (Size)sizeof plain, &plain, &two) == FINE && two && call<8>(two, "top", (Guid *)nullptr) == FINE);
        void *bad = device;
        say("x: with wrong data", saver && call<4>(saver, &NOTES, "x", (Guid *)nullptr, (Size)(sizeof text - 4), &text, &bad) == x_error(BAD_VALUE) && !bad && call<4>(saver, &MATERIAL, "x", (Guid *)nullptr, (Size)0, nullptr, &bad) == x_error(BAD_TYPE));
        say("x: saved", saver && call<5>(saver) == FINE);
        drop(two), drop(one), drop(saver);
        const Written *back = nullptr;
        void *reader = nullptr;
        ask("D3DXFileCreate", &reader); // the templates that it needs are in the file
        say("x: read again", call<3>(reader, "made.x", 0u, &all) == FINE && all && call<5>(all, (Size)0, &first) == FINE && call<6>(first, &size, &back) == FINE && size == sizeof plain && same(back->text, "b") && back->numbers[0] == -3
            && back->numbers[1] == 1e9f && call<5>(first, &id) == FINE && id.a == 0x11223344 && call<11>(first, (Size)0, &child) == FINE && call<4>(child, name, &(size = sizeof name)) == FINE && same(name, "below"));
        drop(child), drop(first), drop(all), drop(reader);
    }
    drop(file);
}

static APART void saved(void *device)
{
    void *near = nullptr, *materials = nullptr, *effects = nullptr, *mesh = nullptr, *rich = nullptr;
    u32 count = 0;
    ask("D3DXLoadMeshFromXInMemory", MODEL, (u32)sizeof MODEL - 1, MANAGED, device, &near, &materials, &effects, &count, &mesh);
    if (!mesh) return say("x: a mesh to save", false);
    const Element to[] = {{0, 0, FLOAT3, 0, POSITION, 0}, {0, 12, FLOAT3, 0, NORMALS, 0}, {0, 24, COLOUR, 0, COLOURS, 0}, {0, 28, FLOAT2, 0, TEXTURE, 0}, {0, 36, FLOAT3, 0, TANGENT, 0}, {0, 48, UBYTE4, 0, INDICES, 0}, END};
    call<12>(mesh, MANAGED, to, device, &rich);
    if (u8 *v = rich ? open_vertices<u8>(rich) : nullptr) for (u32 i = 0; i < vertices_of(rich); ++i) *(u32 *)(v + i * 52 + 24) = 0x80402010 + i, ((float *)(v + i * 52 + 36))[1] = 0.1f * (float)i, v[i * 52 + 50] = (u8)i;
    close_vertices(rich);
    for (u32 format = 0; format < 4; ++format) {
        void *n = nullptr, *m = nullptr, *e = nullptr, *back = nullptr;
        u32 found = 0;
        say("x: a mesh is saved", ask("D3DXSaveMeshToXA", "mesh.x", rich, words(near), words(materials), words(effects), count, format) == FINE);
        const bool there = ask("D3DXLoadMeshFromXA", "mesh.x", MANAGED, device, &n, &m, &e, &found, &back) == FINE && back;
        say("x: and comes back", there && found == count && faces_of(back) == faces_of(rich) && vertices_of(back) == vertices_of(rich) && stride_of(back) == 52);
        if (!there) continue;
        Element have[65];
        call<7>(back, have);
        const auto place = [&](u8 usage) { for (const Element &one : have) if (one.usage == usage) return (u32)one.offset; return 0u; };
        const u8 *a = open_vertices<u8>(rich, READ_ONLY), *b = open_vertices<u8>(back, READ_ONLY);
        bool all = a && b;
        for (u32 i = 0; all && i < vertices_of(rich); ++i, a += 52, b += 52)
            for (const Element *one = to; all && one->stream != 0xff; ++one) all = alike(a + one->offset, b + place(one->usage), one->type == FLOAT3 ? 12 : one->type == FLOAT2 ? 8 : 4);
        close_vertices(back), close_vertices(rich);
        say("x: with each number", all);
        all = alike(open_indices<u16>(rich, READ_ONLY), open_indices<u16>(back, READ_ONLY), 24) && alike(open_attributes(rich, READ_ONLY), open_attributes(back, READ_ONLY), 16) && alike(words(near), words(n), 48);
        close_indices(rich), close_indices(back), close_attributes(rich), close_attributes(back);
        say("x: its faces, parts and neighbours", all);
        const Material *old = (const Material *)words(materials), *now = (const Material *)words(m);
        const Effect *fx = (const Effect *)words(e);
        say("x: its materials and effects", now && alike(old[0].colours.diffuse, now[0].colours.diffuse, 16) && same(now[0].texture, "wall.bmp") && fx && same(fx[1].file, "glow.fx") && fx[1].count == 3
            && ((const float *)fx[1].values[0].value)[0] == 0.5f);
        drop(n), drop(m), drop(e), drop(back);
    }
    drop(rich), drop(near), drop(materials), drop(effects), drop(mesh);
}

static APART void check(void *device)
{
    const u32 before = (call<1, u32>(device), call<2, u32>(device));
    loaded(device), objects(device), saved(device);
    say("x: the device is let go", (call<1, u32>(device), call<2, u32>(device)) == before);
}
} // namespace x_meshes
