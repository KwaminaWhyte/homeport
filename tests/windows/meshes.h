// D3DX's meshes, shapes and skins: the same checks for a 32-bit and a 64-bit program. Whoever includes this has shader_texts.h, whose
// `ask` calls D3DX by name, and drawing_objects.h, before it.
#pragma once
namespace meshes {
using drawing_objects::Vector;
using drawing_objects::Matrix;
using texts::ask;
using texts::drop;
using texts::has;

typedef unsigned char u8;
enum : u32 { XYZ = 2, NORMAL = 0x10, TEX1 = 0x100, NOBODY = 0xffffffff, MANAGED = 0x220, WIDE = 1, READ_ONLY = 0x10 };
enum : int { FINE = 0, BAD_CALL = (int)0x8876086c };
struct Element { u16 stream, offset; u8 type, method, usage, index; };
struct Range { u32 attribute, first_face, faces, first_vertex, vertices; };
struct Solid { Vector at, normal; };
static const Element END = {0xff, 0, 17, 0, 0, 0};
enum : u8 { FLOAT1 = 0, FLOAT2, FLOAT3, FLOAT4, COLOUR, UBYTE4, SHORT2N = 9, HALF4 = 16 };
enum : u8 { POSITION = 0, WEIGHT, INDICES, NORMALS, TEXTURE = 5, TANGENT, BINORMAL, COLOURS = 10 };

// Methods by their place in the table.
static u32 faces_of(void *m) { return call<4, u32>(m); }
static u32 vertices_of(void *m) { return call<5, u32>(m); }
static u32 stride_of(void *m) { return call<8, u32>(m); }
static u32 fvf_of(void *m) { return call<6, u32>(m); }
template <class T> static T *open_vertices(void *m, u32 flags = 0) { void *at = nullptr; return call<15>(m, flags, &at) ? nullptr : (T *)at; }
static int close_vertices(void *m) { return call<16>(m); }
template <class T> static T *open_indices(void *m, u32 flags = 0) { void *at = nullptr; return call<17>(m, flags, &at) ? nullptr : (T *)at; }
static int close_indices(void *m) { return call<18>(m); }
static u32 *open_attributes(void *m, u32 flags = 0) { u32 *at = nullptr; return call<24>(m, flags, &at) ? nullptr : at; }
static int close_attributes(void *m) { return call<25>(m); }
static u32 *words(void *buffer) { return buffer ? call<3, u32 *>(buffer) : nullptr; }

static float dot(const Vector &a, const Vector &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vector less(const Vector &a, const Vector &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static Vector cross(const Vector &a, const Vector &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static bool about(float a, float b, float by = 0.001f) { return a - b < by && b - a < by; }
static bool about(const Vector &a, float x, float y, float z, float by = 0.001f) { return about(a.x, x, by) && about(a.y, y, by) && about(a.z, z, by); }

// Seen from outside each face goes with the clock, and its normals point to where it looks. `touches`: each neighbour knows it too.
static APART bool outward(void *mesh)
{
    const Solid *v = open_vertices<Solid>(mesh, READ_ONLY);
    const u16 *i = open_indices<u16>(mesh, READ_ONLY);
    bool all = v && i;
    for (u32 f = 0; all && f < faces_of(mesh); ++f) {
        const Solid &a = v[i[f * 3]], &b = v[i[f * 3 + 1]], &c = v[i[f * 3 + 2]];
        const Vector n = cross(less(b.at, a.at), less(c.at, a.at)), sum = {a.normal.x + b.normal.x + c.normal.x, a.normal.y + b.normal.y + c.normal.y, a.normal.z + b.normal.z + c.normal.z};
        all = dot(n, n) < 1e-9f || dot(n, sum) > 0;
    }
    for (u32 n = 0; all && n < vertices_of(mesh); ++n) all = about(dot(v[n].normal, v[n].normal), 1, 0.002f);
    close_indices(mesh), close_vertices(mesh);
    return all;
}
static APART bool touches(void *mesh, const u32 *near, bool closed)
{
    const u32 faces = faces_of(mesh);
    for (u32 f = 0; f < faces * 3; ++f) {
        if (near[f] == NOBODY && closed) return false;
        if (near[f] == NOBODY) continue;
        if (near[f] >= faces) return false;
        const u32 *other = near + near[f] * 3;
        if (other[0] != f / 3 && other[1] != f / 3 && other[2] != f / 3) return false;
    }
    return true;
}
static APART void shape(const char *what, int made, void *&mesh, void *&near, u32 vertices, u32 faces, bool closed)
{
    say(what, made == FINE && mesh && near && faces_of(mesh) == faces && vertices_of(mesh) == vertices && fvf_of(mesh) == (XYZ | NORMAL) && stride_of(mesh) == 24 && outward(mesh)
        && call<4, u32>(near) == faces * 12 && touches(mesh, words(near), closed));
    drop(mesh), drop(near);
}
static APART void shapes(void *device)
{
    void *mesh = nullptr, *near = nullptr;
    int made = ask("D3DXCreateBox", device, 2.f, 4.f, 6.f, &mesh, &near);
    shape("meshes: a box", made, mesh, near, 24, 12, true);
    made = ask("D3DXCreateSphere", device, 1.5f, 12u, 8u, &mesh, &near);
    shape("meshes: a sphere", made, mesh, near, 2 + 12 * 7, 2 * 12 * 7, true);
    made = ask("D3DXCreateCylinder", device, 1.f, 0.5f, 3.f, 10u, 4u, &mesh, &near);
    shape("meshes: a cylinder", made, mesh, near, 2 + 10 * 7, 2 * 10 * 5, true);
    made = ask("D3DXCreateTorus", device, 0.5f, 2.f, 8u, 16u, &mesh, &near);
    shape("meshes: a ring", made, mesh, near, 8 * 16, 2 * 8 * 16, true);
    made = ask("D3DXCreatePolygon", device, 1.f, 6u, &mesh, &near);
    shape("meshes: a polygon", made, mesh, near, 7, 6, false);
    say("meshes: a teapot", ask("D3DXCreateTeapot", device, &mesh, &near) == FINE && outward(mesh) && faces_of(mesh) > 1000 && touches(mesh, words(near), false));
    const Solid *v = open_vertices<Solid>(mesh, READ_ONLY);
    bool all = v != nullptr;
    for (u32 i = 0; all && i < vertices_of(mesh); ++i) if (about(v[i].at.x, 0, 1e-6f) && about(v[i].at.z, 0, 1e-6f)) all = about(v[i].normal, 0, v[i].at.y > 0 ? 1.f : -1.f, 0);
    close_vertices(mesh);
    say("meshes: straight up at the tip of its lid", all);
    drop(mesh), drop(near);
    mesh = device;
    say("meshes: no such shapes", ask("D3DXCreateSphere", device, 1.f, 1u, 1u, &mesh, nullptr) == BAD_CALL && !mesh && ask("D3DXCreateBox", device, -1.f, 1.f, 1.f, &mesh, nullptr) == BAD_CALL
        && ask("D3DXCreateBox", nullptr, 1.f, 1.f, 1.f, &mesh, nullptr) == BAD_CALL);
}

static APART void layouts()
{
    Element all[65];
    u32 fvf = 1;
    const u32 rich = 0x1000 | 0x00c | NORMAL | 0x40 | 0x80 | 0x300 | 3u << 16 | 1u << 18; // four weights with indices as bytes, two colours, textures with 1, 3 and 2 numbers
    say("meshes: a declaration from a code", ask("D3DXDeclaratorFromFVF", rich, all) == FINE && ask<u32>("D3DXGetDeclLength", all) == 9 && ask<u32>("D3DXGetDeclVertexSize", all, 0u) == 72
        && all[1].type == FLOAT3 && all[1].usage == WEIGHT && all[2].type == UBYTE4 && all[2].usage == INDICES && all[2].offset == 24 && all[6].type == FLOAT1 && all[7].type == FLOAT3 && all[8].offset == 64
        && all[9].stream == 0xff);
    say("meshes: and back", ask("D3DXFVFFromDeclarator", all, &fvf) == FINE && fvf == rich && ask<u32>("D3DXGetFVFVertexSize", rich) == 72);
    all[8].type = HALF4;
    say("meshes: what no code says", ask("D3DXFVFFromDeclarator", all, &fvf) == BAD_CALL && !fvf);
}

struct Flat { float x, y, z, u, v; };
static const Flat FLATS[] = {{-1, 1, 0, 0, 0}, {1, 1, 0, 1, 0}, {-1, -1, 0, 0, 1}, {1, -1, 0, 1, 1}, {9, 9, 9, 9, 9}};
static APART void *grid(void *device, u32 options) // three faces with the parts 5, 2 and 5, and a vertex that nobody uses
{
    static const u16 corners[] = {0, 1, 2, 2, 1, 3, 0, 3, 1};
    void *mesh = nullptr;
    if (ask("D3DXCreateMeshFVF", 3u, 5u, options, XYZ | TEX1, device, &mesh) || !mesh) return nullptr;
    Flat *v = open_vertices<Flat>(mesh);
    for (int i = 0; v && i < 5; ++i) v[i] = FLATS[i];
    close_vertices(mesh);
    if (options & WIDE) { u32 *i = open_indices<u32>(mesh); for (int n = 0; i && n < 9; ++n) i[n] = corners[n]; }
    else { u16 *i = open_indices<u16>(mesh); for (int n = 0; i && n < 9; ++n) i[n] = corners[n]; }
    close_indices(mesh);
    if (u32 *a = open_attributes(mesh)) a[0] = 5, a[1] = 2, a[2] = 5;
    close_attributes(mesh);
    return mesh;
}
static APART void copies(void *device)
{
    void *mesh = grid(device, MANAGED), *copy = nullptr, *wide = nullptr, *buffer = nullptr, *base = nullptr;
    say("meshes: one of its own", mesh && call<9, u32>(mesh) == MANAGED);
    if (!mesh) return;
    const Element to[] = {{0, 0, FLOAT4, 0, POSITION, 0}, {0, 16, FLOAT3, 0, NORMALS, 0}, {0, 28, SHORT2N, 0, TEXTURE, 0}, END};
    say("meshes: a copy with another layout", call<12>(mesh, MANAGED | WIDE, to, device, &copy) == FINE && copy && stride_of(copy) == 32 && fvf_of(copy) == 0 && faces_of(copy) == 3);
    if (copy) {
        const float *v = open_vertices<float>(copy, READ_ONLY);
        const u32 *i = open_indices<u32>(copy, READ_ONLY), *a = open_attributes(copy, READ_ONLY);
        say("meshes: with the values that both have", v && v[8] == 1 && v[9] == 1 && v[11] == 1 && v[12] == 0 && ((const short *)(v + 15))[0] == 32767 && ((const short *)(v + 15))[1] == 0
            && i && i[5] == 3 && a && a[0] == 5 && a[1] == 2);
        close_attributes(copy), close_indices(copy), close_vertices(copy);
    }
    Element have[65];
    say("meshes: its declaration", copy && call<7>(copy, have) == FINE && have[2].type == SHORT2N && have[3].stream == 0xff);
    drop(copy);
    say("meshes: its buffers", call<13>(mesh, &buffer) == FINE && buffer);
    drop(buffer);
    static const u32 base_id[] = {0x7ed943dd, 0x40b552e8, 0x6876d8a8, 0x3063405c};
    say("meshes: also as its base", call<0>(mesh, base_id, &base) == FINE && base && faces_of(base) == 3);
    drop(base);
    say("meshes: too many vertices for narrow indices", ask("D3DXCreateMeshFVF", 1u, 70000u, MANAGED, XYZ, device, &wide) == BAD_CALL && !wide);
    say("meshes: but not for wide ones", ask("D3DXCreateMeshFVF", 1u, 70000u, MANAGED | WIDE, XYZ, device, &wide) == FINE && wide);
    drop(wide), drop(mesh);
}
static APART void orders(void *device)
{
    void *mesh = grid(device, MANAGED), *better = nullptr, *map = nullptr;
    if (!mesh) return;
    u32 near[9], now[9], faces[3], count = 0;
    Range table[4] = {};
    say("meshes: which faces touch", call<22>(mesh, 0.f, near) == FINE && near[0] == 2 && near[1] == 1 && near[2] == NOBODY && near[3] == 0 && near[4] == 2 && near[7] == 1 && near[8] == 0);
    say("meshes: none has a table before it is sorted", call<19>(mesh, nullptr, &count) == FINE && count == 0);
    say("meshes: sorted by part", call<26>(mesh, MANAGED | 0x02000000u, near, now, faces, &map, &better) == FINE && better && faces[0] == 1 && faces[1] == 0 && faces[2] == 2);
    count = 4;
    say("meshes: with a table", better && call<19>(better, table, &count) == FINE && count == 2 && table[0].attribute == 2 && table[0].faces == 1 && table[1].attribute == 5 && table[1].first_face == 1
        && table[1].faces == 2 && table[0].vertices == 3 && table[1].first_vertex == 3 && table[1].vertices == 4);
    say("meshes: and vertices for each part", better && vertices_of(better) == 7 && words(map) && call<4, u32>(map) == 28 && words(map)[0] == 2 && words(map)[1] == 1 && words(map)[2] == 3 && words(map)[3] == 0);
    say("meshes: the neighbours came along", now[0] == 1 && now[1] == 2 && now[4] == 0 && touches(mesh, now, false));
    drop(map);
    say("meshes: smaller in place", call<27>(mesh, 0x01000000u | 0x20000000u, nullptr, nullptr, nullptr, &map) == FINE && vertices_of(mesh) == 4 && call<4, u32>(map) == 16);
    say("meshes: no such order", call<27>(mesh, 0x0c000000u, near, nullptr, nullptr, nullptr) == BAD_CALL && call<27>(mesh, 0u, near, nullptr, nullptr, nullptr) == BAD_CALL);
    drop(map), drop(better), drop(mesh);
}

static APART void drawn(void *device)
{
    using namespace drawing_objects;
    void *mesh = grid(device, MANAGED), *ball = nullptr;
    if (!mesh) return;
    static const Matrix half = {{0.5f, 0, 0, 0, 0, 0.5f, 0, 0, 0, 0, 0.1f, 0, 0, 0, 0.5f, 1}};
    call<44>(device, 2u, &SAME), call<44>(device, 3u, &SAME), call<44>(device, 256u, &half);
    call<57>(device, 7u, 0u), call<57>(device, 22u, 1u), call<57>(device, 27u, 0u), call<57>(device, 137u, 0u), call<57>(device, 60u, (u32)GREEN);
    call<65>(device, 0u, nullptr), call<67>(device, 0u, 1u, 2u), call<67>(device, 0u, 2u, 3u), call<67>(device, 0u, 4u, 2u), call<67>(device, 0u, 5u, 3u), call<67>(device, 1u, 1u, 1u);
    begin(device);
    say("meshes: a part is drawn", call<3>(mesh, 2u) == 0);
    finish(device);
    say("meshes: that part alone", is(40, 40, GREEN) && is(20, 20, BLACK) && is(10, 10, BLACK) && is(55, 55, BLACK));
    begin(device), call<3>(mesh, 5u), finish(device);
    say("meshes: the other one, in two pieces", is(20, 20, GREEN) && is(44, 20, GREEN) && is(30, 44, BLACK));
    begin(device), call<3>(mesh, 7u), finish(device);
    say("meshes: a part that is not there", nothing());
    ask("D3DXCreateSphere", device, 1.f, 32u, 16u, &ball, nullptr);
    call<57>(device, 22u, 3u); // the faces that go against the clock are not drawn
    begin(device);
    if (ball) call<3>(ball, 0u);
    finish(device);
    say("meshes: a ball from outside", is(32, 32, GREEN) && is(18, 32, GREEN) && is(32, 46, GREEN) && is(18, 18, BLACK) && is(46, 46, BLACK));
    call<57>(device, 22u, 1u), call<57>(device, 60u, NOBODY);
    drop(ball), drop(mesh);
}

static APART void frames(void *device)
{
    void *ball = nullptr, *near = nullptr, *mesh = nullptr, *copy = nullptr, *map = nullptr;
    if (ask("D3DXCreateSphere", device, 2.f, 24u, 12u, &ball, &near) || !ball) return say("meshes: a ball for normals", false);
    Solid *v = open_vertices<Solid>(ball);
    for (u32 i = 0; i < vertices_of(ball); ++i) v[i].normal = {0, 0, 0};
    close_vertices(ball);
    bool all = ask("D3DXComputeNormals", ball, (const u32 *)nullptr) == FINE;
    v = open_vertices<Solid>(ball, READ_ONLY);
    for (u32 i = 0; i < vertices_of(ball); ++i) all = all && about(v[i].normal, v[i].at.x / 2, v[i].at.y / 2, v[i].at.z / 2, 0.02f);
    close_vertices(ball);
    say("meshes: normals of a ball", all);
    drop(ball), drop(near);
    ask("D3DXCreateBox", device, 2.f, 2.f, 2.f, &ball, &near);
    ask("D3DXComputeNormals", ball, words(near)); // the three vertices at each corner count as one now
    v = open_vertices<Solid>(ball, READ_ONLY);
    all = v != nullptr;
    for (u32 i = 0; all && i < 24; ++i) all = about(v[i].normal, v[i].at.x * 0.57735f, v[i].at.y * 0.57735f, v[i].at.z * 0.57735f);
    close_vertices(ball);
    say("meshes: over the edges with neighbours", all);
    drop(near);
    // All 24 become 8, and with hard edges 24 again.
    struct { float position, weights, normal, size, specular, diffuse, texture[8], tangent, binormal, tess; } limits = {0.01f, 0, 0.01f};
    say("meshes: vertices that are the same become one", ask("D3DXWeldVertices", ball, 0u, &limits, (const u32 *)nullptr, (u32 *)nullptr, (u32 *)nullptr, &map) == FINE && vertices_of(ball) == 8 && call<4, u32>(map) == 32);
    drop(map);
    say("meshes: hard edges need vertices of their own", ask("D3DXComputeTangentFrameEx", ball, NOBODY, 0u, NOBODY, 0u, NOBODY, 0u, (u32)NORMALS, 0u, 0x200u, (const u32 *)nullptr, -1.01f, -0.01f, 0.5f, &copy, &map) == FINE
        && copy && vertices_of(copy) == 24 && outward(copy) && call<4, u32>(map) == 96);
    say("meshes: for which there is no room in place", ask("D3DXComputeTangentFrameEx", ball, NOBODY, 0u, NOBODY, 0u, NOBODY, 0u, (u32)NORMALS, 0u, 0x600u, (const u32 *)nullptr, -1.01f, -0.01f, 0.5f, nullptr, nullptr) == BAD_CALL);
    drop(copy), drop(map), drop(ball);

    const Element to[] = {{0, 0, FLOAT3, 0, POSITION, 0}, {0, 12, FLOAT2, 0, TEXTURE, 0}, {0, 20, FLOAT3, 0, NORMALS, 0}, {0, 32, FLOAT3, 0, TANGENT, 0}, {0, 44, FLOAT3, 0, BINORMAL, 0}, END};
    mesh = grid(device, MANAGED);
    if (u16 *i = mesh ? open_indices<u16>(mesh) : nullptr) i[6] = 0, i[7] = 1, i[8] = 2, close_indices(mesh); // the third face would look the other way
    if (mesh) call<27>(mesh, 0x01000000u | 0x20000000u, nullptr, nullptr, nullptr, nullptr), call<12>(mesh, MANAGED, to, device, &copy);
    if (!copy) return say("meshes: a mesh for tangents", false);
    say("meshes: tangents", ask("D3DXComputeTangentFrame", copy, 0x200u) == FINE);
    const float *f = open_vertices<float>(copy, READ_ONLY);
    // To the right u grows and downwards v; the first goes to the binormal, as Microsoft's reference has it.
    all = f != nullptr;
    for (int i = 0; all && i < 4; ++i, f += 14) all = about(f[7], -1) && about(f[8], 0) && about(f[9], -1) && about(f[10], 0) && about(f[11], 1) && about(f[12], 0);
    close_vertices(copy);
    say("meshes: along the texture", all);
    say("meshes: a tangent that has no place", ask("D3DXComputeTangent", mesh, 0u, 0u, 0u, 0u, (const u32 *)nullptr) == BAD_CALL);
    drop(copy), drop(mesh);
}

static APART void rays(void *device)
{
    struct Hit { u32 face; float u, v, distance; };
    void *box = nullptr, *all = nullptr;
    if (ask("D3DXCreateBox", device, 2.f, 2.f, 4.f, &box, nullptr) || !box) return;
    const Vector from = {0.25f, 0.5f, -10}, way = {0, 0, 1}, away = {0, 1, 0};
    int hit = 7;
    u32 face = 99, count = 9;
    float u = 9, v = 9, distance = 0;
    say("meshes: a ray through a box", ask("D3DXIntersect", box, &from, &way, &hit, &face, &u, &v, &distance, &all, &count) == FINE && hit == 1 && face < 12 && about(distance, 8) && u >= 0 && v >= 0 && u + v <= 1.001f
        && count == 2 && all && call<4, u32>(all) == 32);
    const Hit *each = (const Hit *)words(all);
    say("meshes: and all that it meets", each && about(each[0].distance + each[1].distance, 20));
    drop(all);
    say("meshes: a ray beside it", ask("D3DXIntersect", box, &from, &away, &hit, &face, &u, &v, &distance, &all, &count) == FINE && hit == 0 && count == 0 && !all);
    say("meshes: only a part of it", ask("D3DXIntersectSubset", box, 3u, &from, &way, &hit, &face, &u, &v, &distance, nullptr, nullptr) == FINE && hit == 0);
    drop(box);
}

static APART void worked_on(void *device)
{
    void *mesh = nullptr, *clean = nullptr, *near = nullptr, *text = nullptr, *simple = nullptr;
    static const float points[5][3] = {{0, 0, 0}, {-1, 1, 0}, {-1, -1, 0}, {1, -1, 0}, {1, 1, 0}};
    static const u16 corners[] = {0, 2, 1, 0, 4, 3}; // two faces that touch at one point only
    ask("D3DXCreateMeshFVF", 2u, 5u, MANAGED, XYZ, device, &mesh);
    if (!mesh) return say("meshes: a bow tie", false);
    memcpy(open_vertices<float>(mesh), points, sizeof points), close_vertices(mesh);
    memcpy(open_indices<u16>(mesh), corners, sizeof corners), close_indices(mesh);
    u32 none[6] = {NOBODY, NOBODY, NOBODY, NOBODY, NOBODY, NOBODY}, now[6] = {};
    say("meshes: a bow tie is wrong", ask("D3DXValidMesh", mesh, none, &text) == (int)0x88760b55 && text && has(call<3, const char *>(text), "Vertex 0"));
    drop(text);
    say("meshes: and is put right", ask("D3DXCleanMesh", 2u, mesh, none, &clean, now, &text) == FINE && clean && clean != mesh && vertices_of(clean) == 6 && text && now[0] == NOBODY
        && ask("D3DXValidMesh", clean, now, nullptr) == FINE);
    drop(text), drop(clean);
    say("meshes: other mistakes are not looked for", ask("D3DXCleanMesh", 1u, mesh, none, &clean, now, &text) == FINE && clean && vertices_of(clean) == 5 && !text);
    drop(clean);
    none[0] = 1;
    say("meshes: neighbours that do not know each other", ask("D3DXValidMesh", mesh, none, nullptr) == (int)0x88760b55);
    drop(mesh);

    ask("D3DXCreateSphere", device, 1.f, 24u, 16u, &mesh, &near);
    say("meshes: a ball with fewer faces", ask("D3DXSimplifyMesh", mesh, words(near), nullptr, nullptr, 200u, 2u, &simple) == FINE && simple && faces_of(simple) <= 200 && faces_of(simple) > 150);
    if (simple) {
        const Vector *v = open_vertices<Vector>(simple, READ_ONLY);
        bool round = v != nullptr, whole;
        for (u32 i = 0; round && i < vertices_of(simple); ++i) round = about(dot(v[i * 2], v[i * 2]), 1);
        close_vertices(simple);
        u32 touch[600];
        whole = faces_of(simple) <= 200 && call<22>(simple, 0.f, touch) == FINE && touches(simple, touch, true);
        say("meshes: it is still a whole ball", round && whole && outward(simple));
    }
    drop(simple);
    say("meshes: with fewer vertices", ask("D3DXSimplifyMesh", mesh, words(near), nullptr, nullptr, 60u, 1u, &simple) == FINE && simple && vertices_of(simple) <= 60 && vertices_of(simple) > 40);
    drop(simple), drop(near);

    void *box = nullptr;
    ask("D3DXCreateBox", device, 1.f, 1.f, 1.f, &box, nullptr);
    static const Matrix places[] = {{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}, {{2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 0, 0, 1}}};
    void *const both[] = {mesh, box};
    void *one = nullptr;
    say("meshes: two become one", ask("D3DXConcatenateMeshes", both, 2u, MANAGED, places, (const Matrix *)nullptr, (const Element *)nullptr, device, &one) == FINE && one
        && faces_of(one) == faces_of(mesh) + 12 && vertices_of(one) == vertices_of(mesh) + 24 && outward(one));
    if (one) {
        const Solid *v = open_vertices<Solid>(one, READ_ONLY) + vertices_of(mesh);
        say("meshes: each at its place", about(v[0].at.x, 9) || about(v[0].at.x, 11));
        close_vertices(one);
        const u32 *a = open_attributes(one, READ_ONLY);
        say("meshes: with numbers of their own", a && a[0] == 0 && a[faces_of(mesh)] == 1);
        close_attributes(one);
    }
    drop(one), drop(box), drop(mesh);
}

struct Combination { u32 attribute, first_face, faces, first_vertex, vertices; const u32 *bones; };
static APART void skins(void *device)
{
    void *mesh = grid(device, MANAGED), *skin = nullptr, *copy = nullptr, *table = nullptr, *blended = nullptr, *map = nullptr, *again = nullptr;
    if (!mesh) return;
    static const u32 left[] = {0, 2, 3}, right[] = {1, 3};
    static const float left_pull[] = {1, 1, 0.25f}, right_pull[] = {1, 0.75f};
    say("skins: made", ask("D3DXCreateSkinInfoFVF", 5u, XYZ | TEX1, 2u, &skin) == FINE && skin && call<9, u32>(skin) == 2);
    if (!skin) return drop(mesh);
    say("skins: bones with vertices", call<3>(skin, 0u, 3u, left, left_pull) == FINE && call<3>(skin, 1u, 2u, right, right_pull) == FINE && call<3>(skin, 2u, 0u, left, left_pull) == BAD_CALL
        && call<5, u32>(skin, 0u) == 3);
    u32 most = 0, where = 9, found[3] = {};
    float pull[3] = {};
    say("skins: and told again", call<6>(skin, 0u, found, pull) == FINE && found[2] == 3 && pull[2] == 0.25f && call<8>(skin, &most) == FINE && most == 2 && call<10>(skin, 1u, 3u, &where) == FINE && where == 1);
    say("skins: names", call<14>(skin, 1u, "right") == FINE && call<15, const char *>(skin, 0u) == nullptr && has(call<15, const char *>(skin, 1u), "right"));
    const Matrix *place = call<17, const Matrix *>(skin, 0u);
    say("skins: places of bones", place && place->m[0] == 1 && place->m[1] == 0 && place->m[15] == 1);

    const Matrix moves[] = {{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 8, 0, 1}}, {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 4, 0, 0, 1}}};
    Flat out[5] = {};
    say("skins: vertices that move with them", call<24>(skin, moves, (const Matrix *)nullptr, (const void *)FLATS, (void *)out) == FINE && about(out[0].y, 9) && about(out[1].x, 5) && about(out[3].x, 4) && about(out[3].y, 1)
        && out[3].u == 1 && out[4].x == 9);

    u32 near[9], weights = 0, count = 0, faces[3];
    call<22>(mesh, 0.f, near);
    say("skins: a mesh with weights and indices", call<26>(skin, mesh, 0u, 2u, near, nullptr, faces, &map, &weights, &count, &table, &blended) == FINE && blended && weights == 2 && count == 2);
    if (blended) {
        Element have[65];
        const Combination *each = (const Combination *)words(table);
        say("skins: their layout", call<7>(blended, have) == FINE && have[1].usage == WEIGHT && have[1].type == FLOAT1 && have[2].usage == INDICES && have[2].type == UBYTE4 && have[3].usage == TEXTURE && stride_of(blended) == 28);
        say("skins: their table", each && each[0].attribute == 2 && each[1].attribute == 5 && each[0].faces == 1 && each[1].faces == 2 && each[1].first_face == 1 && each[0].bones[0] + each[0].bones[1] == 1
            && each[1].bones[0] + each[1].bones[1] == 1 && faces[0] == 1);
        const u8 *v = open_vertices<u8>(blended, READ_ONLY);
        bool all = v != nullptr;
        for (u32 i = 0; all && i < vertices_of(blended); ++i) {
            const u32 *bones = each[i >= each[1].first_vertex].bones, old = words(map)[i];
            const float w = *(const float *)(v + i * 28 + 12);
            const u32 first = bones[v[i * 28 + 16]];
            all = old == 3 ? about(w, 0.75f) && first == 1 && bones[v[i * 28 + 17]] == 0 : about(w, 1) && first == (old == 1 ? 1u : 0u);
        }
        close_vertices(blended);
        say("skins: weights and the bones that they mean", all);
        say("skins: back from such a mesh", ask("D3DXCreateSkinInfoFromBlendedMesh", blended, 2u, words(table), &again) == FINE && again && call<8>(again, &most) == FINE && most == 2 && call<5, u32>(again, 0u) + call<5, u32>(again, 1u) == vertices_of(blended) + 2);
        drop(again);
    }
    drop(blended), drop(table), drop(map);
    say("skins: a mesh with weights alone", call<25>(skin, mesh, 0u, near, nullptr, nullptr, nullptr, &weights, &count, &table, &blended) == FINE && blended && weights == 2 && count == 2 && stride_of(blended) == 24);
    drop(blended), drop(table);

    u32 turn[] = {3, 3, 1};
    say("skins: a copy", call<18>(skin, &copy) == FINE && copy && has(call<15, const char *>(copy, 1u), "right"));
    say("skins: vertices in another order", copy && call<19>(copy, 3u, turn) == FINE && call<5, u32>(copy, 0u) == 2 && call<5, u32>(copy, 1u) == 3 && call<5, u32>(skin, 1u) == 2);
    drop(copy), drop(skin), drop(mesh);
}

static APART void check(void *device)
{
    const u32 before = (call<1, u32>(device), call<2, u32>(device));
    shapes(device), layouts(), copies(device), orders(device), drawn(device), frames(device), rays(device), worked_on(device), skins(device);
    void *const nothing = nullptr;
    call<100>(device, 0u, nothing, 0u, 0u), call<104>(device, nothing), call<87>(device, nothing); // the last mesh that was drawn
    say("meshes: the device is let go", (call<1, u32>(device), call<2, u32>(device)) == before);
}
} // namespace meshes
