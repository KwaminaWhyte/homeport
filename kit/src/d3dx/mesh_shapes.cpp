/* The shapes that D3DX makes: around the origin, with normals, in the order of corners that Direct3D draws from outside. Written for
 * the kit from Microsoft's D3DX reference. The teapot is Martin Newell's (1975), whose numbers have been public since then. */
#include "mesh.h"

#include <cmath>

using namespace kit_mesh;

namespace {

struct Corner { D3DXVECTOR3 at, normal; };
class Shape {
public:
    DWORD add(float x, float y, float z, float nx, float ny, float nz)
    {
        corners_.push_back({{x, y, z}, {nx, ny, nz}});
        return static_cast<DWORD>(corners_.size() - 1);
    }
    void face(DWORD a, DWORD b, DWORD c) { data_.indices.insert(data_.indices.end(), {a, b, c}); }
    void four(DWORD a, DWORD b, DWORD c, DWORD d) { face(a, b, c), face(c, d, a); }
    HRESULT give(IDirect3DDevice9 *device, ID3DXMesh **mesh, ID3DXBuffer **adjacency, float within = 0)
    {
        if (!layout_of(D3DFVF_XYZ | D3DFVF_NORMAL, data_.layout) || corners_.size() > 0xffff) return D3DERR_INVALIDCALL;
        const BYTE *from = reinterpret_cast<const BYTE *>(corners_.data());
        data_.stride = sizeof(Corner), data_.vertices.assign(from, from + corners_.size() * sizeof(Corner)), data_.attributes.assign(data_.faces(), 0);
        HRESULT hr = create(device, D3DXMESH_MANAGED, data_, mesh);
        if (FAILED(hr) || !adjacency) return hr;
        std::vector<DWORD> touches(data_.indices.size());
        touching(data_.indices, points_within(data_, within), touches.data());
        hr = buffer_of(touches, adjacency);
        if (FAILED(hr)) (*mesh)->Release(), *mesh = nullptr;
        return hr;
    }

private:
    std::vector<Corner> corners_;
    Data data_;
};
bool ready(IDirect3DDevice9 *device, ID3DXMesh **mesh, ID3DXBuffer **adjacency)
{
    if (mesh) *mesh = nullptr;
    if (adjacency) *adjacency = nullptr;
    return device && mesh;
}
const double TURN = 2 * 3.14159265358979323846;
struct Around { /* the same numbers at the end of the turn as at the start */
    Around(UINT step, UINT steps) : s(static_cast<float>(std::sin(TURN * (step % steps) / steps))), c(static_cast<float>(std::cos(TURN * (step % steps) / steps))) {}
    float s, c;
};

} // namespace

extern "C" HRESULT WINAPI D3DXCreatePolygon(LPDIRECT3DDEVICE9 device, FLOAT length, UINT sides, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    if (!ready(device, mesh, adjacency) || !(length >= 0) || sides < 3 || sides > 0xfffe) return D3DERR_INVALIDCALL;
    Shape shape;
    const float radius = static_cast<float>(length / (2 * std::sin(TURN / 2 / sides)));
    shape.add(0, 0, 0, 0, 0, 1);
    for (UINT i = 0; i < sides; ++i) { const Around a(i, sides); shape.add(radius * a.c, radius * a.s, 0, 0, 0, 1); }
    for (UINT i = 0; i < sides; ++i) shape.face(0, 1 + i, 1 + (i + 1) % sides);
    return shape.give(device, mesh, adjacency);
}
extern "C" HRESULT WINAPI D3DXCreateBox(LPDIRECT3DDEVICE9 device, FLOAT width, FLOAT height, FLOAT depth, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    if (!ready(device, mesh, adjacency) || !(width >= 0) || !(height >= 0) || !(depth >= 0)) return D3DERR_INVALIDCALL;
    const float half[3] = {width / 2, height / 2, depth / 2};
    Shape shape;
    for (int axis = 0; axis < 3; ++axis) for (int side = -1; side <= 1; side += 2) {
        const int u = (axis + 1) % 3, v = (axis + 2) % 3;
        DWORD four[4];
        for (int i = 0; i < 4; ++i) {
            float at[3], normal[3] = {};
            at[axis] = side * half[axis], normal[axis] = static_cast<float>(side);
            at[u] = (i == 1 || i == 2 ? 1 : -1) * half[u], at[v] = (i >= 2 ? 1 : -1) * half[v];
            four[i] = shape.add(at[0], at[1], at[2], normal[0], normal[1], normal[2]);
        }
        if (side > 0) shape.four(four[0], four[1], four[2], four[3]);
        else shape.four(four[3], four[2], four[1], four[0]);
    }
    return shape.give(device, mesh, adjacency);
}
extern "C" HRESULT WINAPI D3DXCreateSphere(LPDIRECT3DDEVICE9 device, FLOAT radius, UINT slices, UINT stacks, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    if (!ready(device, mesh, adjacency) || !(radius >= 0) || slices < 2 || stacks < 2 || static_cast<uint64_t>(slices) * stacks > 0xffff) return D3DERR_INVALIDCALL;
    Shape shape;
    const DWORD top = shape.add(0, 0, radius, 0, 0, 1);
    for (UINT i = 1; i < stacks; ++i) {
        const double down = TURN / 2 * i / stacks;
        const float ring = static_cast<float>(std::sin(down)), z = static_cast<float>(std::cos(down));
        for (UINT k = 0; k < slices; ++k) { const Around a(k, slices); shape.add(radius * ring * a.c, radius * ring * a.s, radius * z, ring * a.c, ring * a.s, z); }
    }
    const DWORD bottom = shape.add(0, 0, -radius, 0, 0, -1);
    const auto at = [&](UINT ring, UINT k) { return 1 + (ring - 1) * slices + k % slices; };
    for (UINT k = 0; k < slices; ++k) shape.face(top, at(1, k), at(1, k + 1));
    for (UINT i = 1; i + 1 < stacks; ++i) for (UINT k = 0; k < slices; ++k) shape.four(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1));
    for (UINT k = 0; k < slices; ++k) shape.face(bottom, at(stacks - 1, k + 1), at(stacks - 1, k));
    return shape.give(device, mesh, adjacency);
}
extern "C" HRESULT WINAPI D3DXCreateCylinder(LPDIRECT3DDEVICE9 device, FLOAT radius1, FLOAT radius2, FLOAT length, UINT slices, UINT stacks, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    if (!ready(device, mesh, adjacency) || !(radius1 >= 0) || !(radius2 >= 0) || !(length >= 0) || slices < 2 || stacks < 1 || static_cast<uint64_t>(slices) * (stacks + 3) > 0xfff0) return D3DERR_INVALIDCALL;
    Shape shape;
    const float lean = radius1 - radius2, along = std::sqrt(lean * lean + length * length), out = along > 0 ? length / along : 1, up = along > 0 ? lean / along : 0;
    const auto ring = [&](float radius, float z, bool cap, float side) {
        const DWORD first = shape.add(radius, 0, z, cap ? 0 : out, 0, cap ? side : up);
        for (UINT k = 1; k < slices; ++k) { const Around a(k, slices); shape.add(radius * a.c, radius * a.s, z, cap ? 0 : out * a.c, cap ? 0 : out * a.s, cap ? side : up); }
        return first;
    };
    const DWORD low = shape.add(0, 0, -length / 2, 0, 0, -1), low_ring = ring(radius1, -length / 2, true, -1);
    for (UINT k = 0; k < slices; ++k) shape.face(low, low_ring + (k + 1) % slices, low_ring + k);
    DWORD before = 0;
    for (UINT i = 0; i <= stacks; ++i) {
        const float t = static_cast<float>(i) / stacks;
        const DWORD now = ring(radius1 + (radius2 - radius1) * t, length * (t - 0.5f), false, 0);
        for (UINT k = 0; i && k < slices; ++k) shape.four(before + k, before + (k + 1) % slices, now + (k + 1) % slices, now + k);
        before = now;
    }
    const DWORD high_ring = ring(radius2, length / 2, true, 1), high = shape.add(0, 0, length / 2, 0, 0, 1);
    for (UINT k = 0; k < slices; ++k) shape.face(high, high_ring + k, high_ring + (k + 1) % slices);
    return shape.give(device, mesh, adjacency);
}
extern "C" HRESULT WINAPI D3DXCreateTorus(LPDIRECT3DDEVICE9 device, FLOAT inner, FLOAT outer, UINT sides, UINT rings, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    if (!ready(device, mesh, adjacency) || !(inner >= 0) || !(outer >= 0) || sides < 3 || rings < 3 || static_cast<uint64_t>(sides) * rings > 0xffff) return D3DERR_INVALIDCALL;
    Shape shape;
    for (UINT i = 0; i < rings; ++i) for (UINT k = 0; k < sides; ++k) {
        const Around ring(i, rings), side(k, sides);
        const float reach = outer + inner * side.c;
        shape.add(reach * ring.c, reach * ring.s, inner * side.s, side.c * ring.c, side.c * ring.s, side.s);
    }
    for (UINT i = 0; i < rings; ++i) for (UINT k = 0; k < sides; ++k) {
        const DWORD here = i * sides, next = (i + 1) % rings * sides, up = (k + 1) % sides;
        shape.four(here + k, next + k, next + up, here + up);
    }
    return shape.give(device, mesh, adjacency);
}

namespace {

const BYTE PATCHES[10][16] = {
    {102, 103, 104, 105, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {24, 25, 26, 27, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40},
    {96, 96, 96, 96, 97, 98, 99, 100, 101, 101, 101, 101, 0, 1, 2, 3}, {0, 1, 2, 3, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117}, {118, 118, 118, 118, 124, 122, 119, 121, 123, 126, 125, 120, 40, 39, 38, 37},
    {41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56}, {53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 28, 65, 66, 67},
    {68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83}, {80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95}};
const float POT[127][3] = {
    {0.2f, 0, 2.7f}, {0.2f, -0.112f, 2.7f}, {0.112f, -0.2f, 2.7f}, {0, -0.2f, 2.7f}, {1.3375f, 0, 2.53125f}, {1.3375f, -0.749f, 2.53125f}, {0.749f, -1.3375f, 2.53125f}, {0, -1.3375f, 2.53125f},
    {1.4375f, 0, 2.53125f}, {1.4375f, -0.805f, 2.53125f}, {0.805f, -1.4375f, 2.53125f}, {0, -1.4375f, 2.53125f}, {1.5f, 0, 2.4f}, {1.5f, -0.84f, 2.4f}, {0.84f, -1.5f, 2.4f}, {0, -1.5f, 2.4f},
    {1.75f, 0, 1.875f}, {1.75f, -0.98f, 1.875f}, {0.98f, -1.75f, 1.875f}, {0, -1.75f, 1.875f}, {2, 0, 1.35f}, {2, -1.12f, 1.35f}, {1.12f, -2, 1.35f}, {0, -2, 1.35f},
    {2, 0, 0.9f}, {2, -1.12f, 0.9f}, {1.12f, -2, 0.9f}, {0, -2, 0.9f}, {-2, 0, 0.9f}, {2, 0, 0.45f}, {2, -1.12f, 0.45f}, {1.12f, -2, 0.45f}, {0, -2, 0.45f},
    {1.5f, 0, 0.225f}, {1.5f, -0.84f, 0.225f}, {0.84f, -1.5f, 0.225f}, {0, -1.5f, 0.225f}, {1.5f, 0, 0.15f}, {1.5f, -0.84f, 0.15f}, {0.84f, -1.5f, 0.15f}, {0, -1.5f, 0.15f},
    {-1.6f, 0, 2.025f}, {-1.6f, -0.3f, 2.025f}, {-1.5f, -0.3f, 2.25f}, {-1.5f, 0, 2.25f}, {-2.3f, 0, 2.025f}, {-2.3f, -0.3f, 2.025f}, {-2.5f, -0.3f, 2.25f}, {-2.5f, 0, 2.25f},
    {-2.7f, 0, 2.025f}, {-2.7f, -0.3f, 2.025f}, {-3, -0.3f, 2.25f}, {-3, 0, 2.25f}, {-2.7f, 0, 1.8f}, {-2.7f, -0.3f, 1.8f}, {-3, -0.3f, 1.8f}, {-3, 0, 1.8f},
    {-2.7f, 0, 1.575f}, {-2.7f, -0.3f, 1.575f}, {-3, -0.3f, 1.35f}, {-3, 0, 1.35f}, {-2.5f, 0, 1.125f}, {-2.5f, -0.3f, 1.125f}, {-2.65f, -0.3f, 0.9375f}, {-2.65f, 0, 0.9375f},
    {-2, -0.3f, 0.9f}, {-1.9f, -0.3f, 0.6f}, {-1.9f, 0, 0.6f}, {1.7f, 0, 1.425f}, {1.7f, -0.66f, 1.425f}, {1.7f, -0.66f, 0.6f}, {1.7f, 0, 0.6f},
    {2.6f, 0, 1.425f}, {2.6f, -0.66f, 1.425f}, {3.1f, -0.66f, 0.825f}, {3.1f, 0, 0.825f}, {2.3f, 0, 2.1f}, {2.3f, -0.25f, 2.1f}, {2.4f, -0.25f, 2.025f}, {2.4f, 0, 2.025f},
    {2.7f, 0, 2.4f}, {2.7f, -0.25f, 2.4f}, {3.3f, -0.25f, 2.4f}, {3.3f, 0, 2.4f}, {2.8f, 0, 2.475f}, {2.8f, -0.25f, 2.475f}, {3.525f, -0.25f, 2.49375f}, {3.525f, 0, 2.49375f},
    {2.9f, 0, 2.475f}, {2.9f, -0.15f, 2.475f}, {3.45f, -0.15f, 2.5125f}, {3.45f, 0, 2.5125f}, {2.8f, 0, 2.4f}, {2.8f, -0.15f, 2.4f}, {3.2f, -0.15f, 2.4f}, {3.2f, 0, 2.4f},
    {0, 0, 3.15f}, {0.8f, 0, 3.15f}, {0.8f, -0.45f, 3.15f}, {0.45f, -0.8f, 3.15f}, {0, -0.8f, 3.15f}, {0, 0, 2.85f}, {1.4f, 0, 2.4f}, {1.4f, -0.784f, 2.4f}, {0.784f, -1.4f, 2.4f}, {0, -1.4f, 2.4f},
    {0.4f, 0, 2.55f}, {0.4f, -0.224f, 2.55f}, {0.224f, -0.4f, 2.55f}, {0, -0.4f, 2.55f}, {1.3f, 0, 2.55f}, {1.3f, -0.728f, 2.55f}, {0.728f, -1.3f, 2.55f}, {0, -1.3f, 2.55f},
    {1.3f, 0, 2.4f}, {1.3f, -0.728f, 2.4f}, {0.728f, -1.3f, 2.4f}, {0, -1.3f, 2.4f}, {0, 0, 0}, {1.425f, -0.798f, 0}, {1.5f, 0, 0.075f}, {1.425f, 0, 0}, {0.798f, -1.425f, 0}, {0, -1.5f, 0.075f},
    {0, -1.425f, 0}, {1.5f, -0.84f, 0.075f}, {0.84f, -1.5f, 0.075f}};

struct Spline { float value[4], slope[4]; };
Spline spline(float t)
{
    const float s = 1 - t;
    return {{s * s * s, 3 * t * s * s, 3 * t * t * s, t * t * t}, {-3 * s * s, 3 * s * s - 6 * t * s, 6 * t * s - 3 * t * t, 3 * t * t}};
}

} // namespace

/* The first six patches are a quarter of what they belong to, the others a half. */
extern "C" HRESULT WINAPI D3DXCreateTeapot(LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency)
{
    enum { STEPS = 6 };
    if (!ready(device, mesh, adjacency)) return D3DERR_INVALIDCALL;
    Shape shape;
    for (int patch = 0; patch < 10; ++patch) for (int copy = 0; copy < (patch < 6 ? 4 : 2); ++copy) {
        const float mx = copy & 2 ? -1 : 1, my = copy & 1 ? -1 : 1;
        DWORD at[STEPS + 1][STEPS + 1];
        for (int i = 0; i <= STEPS; ++i) for (int k = 0; k <= STEPS; ++k) {
            const Spline a = spline(static_cast<float>(i) / STEPS), b = spline(static_cast<float>(k) / STEPS);
            float p[3] = {}, da[3] = {}, db[3] = {};
            for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) for (int n = 0; n < 3; ++n) {
                const float value = POT[PATCHES[patch][r * 4 + c]][n] * (n == 0 ? mx : n == 1 ? my : 1);
                p[n] += a.value[r] * b.value[c] * value, da[n] += a.slope[r] * b.value[c] * value, db[n] += a.value[r] * b.slope[c] * value;
            }
            float normal[3] = {da[1] * db[2] - da[2] * db[1], da[2] * db[0] - da[0] * db[2], da[0] * db[1] - da[1] * db[0]};
            const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]), way = mx * my < 0 ? 1.f : -1.f;
            if (length > 1e-4f) for (float &n : normal) n *= way / length;
            else normal[0] = normal[1] = 0, normal[2] = p[2] > 1 ? 1.f : -1.f; /* the tip of the lid and the middle of the bottom */
            const float size = 0.5f; /* up is y here, and the pot stands around the origin */
            at[i][k] = shape.add(p[0] * size, (p[2] - 1.575f) * size, p[1] * size, normal[0], normal[2], normal[1]);
        }
        for (int i = 0; i < STEPS; ++i) for (int k = 0; k < STEPS; ++k) {
            if (mx * my < 0) shape.four(at[i][k], at[i][k + 1], at[i + 1][k + 1], at[i + 1][k]);
            else shape.four(at[i][k], at[i + 1][k], at[i + 1][k + 1], at[i][k + 1]);
        }
    }
    return shape.give(device, mesh, adjacency, 1e-4f);
}
