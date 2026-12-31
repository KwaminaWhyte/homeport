/* D3DXCreateText: words as a solid shape, in the font of a device context. The reference tells the measures (parts of the font's height),
 * that the depth goes towards negative z, and that a vertex has a position and a normal. The rest is the kit's: one face alone
 * when there is no depth, and which corners are smooth. */
#include "mesh.h"
#include "../opengl/letters.h"

#include <string>

using namespace kit_mesh;

namespace {

struct Corner { D3DXVECTOR3 at, normal; };

void add(Data &data, std::initializer_list<Corner> corners)
{
    for (const Corner &corner : corners) {
        const BYTE *from = reinterpret_cast<const BYTE *>(&corner);
        data.vertices.insert(data.vertices.end(), from, from + sizeof corner);
    }
}
DWORD next(const Data &data) { return static_cast<DWORD>(data.vertices.size() / sizeof(Corner)); }

/* Seen from negative z, where Direct3D looks from, the front is at -depth. */
void add(Data &data, const KitLetter &letter, float x, float depth)
{
    for (const bool front : {true, false}) {
        if (!front && depth <= 0) break;
        const float z = front ? -depth : 0;
        for (int i = 0; i + 2 < letter.triangle_points; i += 3) {
            const DWORD first = next(data);
            for (int n = 0; n < 3; ++n) {
                const POINTFLOAT &p = letter.triangles[i + n];
                add(data, {{{x + p.x, p.y, z}, {0, 0, front ? -1.0f : 1.0f}}});
            }
            if (front) data.indices.insert(data.indices.end(), {first, first + 2, first + 1});
            else data.indices.insert(data.indices.end(), {first, first + 1, first + 2});
        }
    }
    const POINTFLOAT *p = letter.points;
    for (int row = 0; depth > 0 && row < letter.row_count; p += letter.rows[row++]) {
        const int count = letter.rows[row];
        for (int i = 0; i < count; ++i) {
            const POINTFLOAT a = p[i], b = p[(i + 1) % count], from = kit_letter_normal(p, count, i, false), to = kit_letter_normal(p, count, i, true);
            const DWORD first = next(data);
            add(data, {{{x + a.x, a.y, 0}, {from.x, from.y, 0}}, {{x + a.x, a.y, -depth}, {from.x, from.y, 0}},
                       {{x + b.x, b.y, -depth}, {to.x, to.y, 0}}, {{x + b.x, b.y, 0}, {to.x, to.y, 0}}});
            data.indices.insert(data.indices.end(), {first, first + 1, first + 2, first + 2, first + 3, first});
        }
    }
}

/* Vertices that are the same become one. */
void join(Data &data)
{
    std::vector<DWORD> order(data.count()), old, place(data.count());
    for (DWORD i = 0; i < order.size(); ++i) order[i] = i;
    const auto compare = [&](DWORD a, DWORD b) { return std::memcmp(data.vertex(a), data.vertex(b), data.stride); };
    std::sort(order.begin(), order.end(), [&](DWORD a, DWORD b) { const int c = compare(a, b); return c ? c < 0 : a < b; });
    std::vector<DWORD> first(data.count());
    for (size_t i = 0; i < order.size(); ++i) first[order[i]] = i && !compare(order[i - 1], order[i]) ? first[order[i - 1]] : order[i];
    for (DWORD i = 0; i < first.size(); ++i) {
        if (first[i] == i) place[i] = static_cast<DWORD>(old.size()), old.push_back(i);
        else place[i] = place[first[i]]; /* the first one of them comes before it */
    }
    for (DWORD &index : data.indices) index = place[index];
    data.order_vertices(old);
}

HRESULT text_mesh(IDirect3DDevice9 *device, HDC dc, const std::u16string &text, float deviation, float depth, ID3DXMesh **mesh, ID3DXBuffer **adjacency, GLYPHMETRICSFLOAT *metrics)
{
    if (mesh) *mesh = nullptr;
    if (adjacency) *adjacency = nullptr;
    Data data;
    if (!device || !dc || !mesh || text.empty() || !(deviation >= 0) || !(depth >= 0) || !layout_of(D3DFVF_XYZ | D3DFVF_NORMAL, data.layout)) return D3DERR_INVALIDCALL;
    KitLetters *letters = kit_letters_open(dc, deviation);
    if (!letters) return E_FAIL;
    data.stride = sizeof(Corner);
    float x = 0;
    bool good = true;
    for (const char16_t code : text) {
        KitLetter letter;
        good = kit_letters_read(letters, static_cast<WCHAR>(code), &letter);
        if (!good) break;
        add(data, letter, x, depth);
        x += letter.metrics.gmfCellIncX;
        if (metrics) *metrics++ = letter.metrics;
    }
    kit_letters_close(letters);
    if (!good || data.indices.empty()) return E_FAIL; /* spaces alone have no faces, and a mesh needs one */
    join(data);
    data.attributes.assign(data.faces(), 0);
    HRESULT hr = create(device, static_cast<DWORD>(D3DXMESH_MANAGED) | (data.count() > 0xffff ? static_cast<DWORD>(D3DXMESH_32BIT) : 0), data, mesh);
    if (FAILED(hr) || !adjacency) return hr;
    std::vector<DWORD> touches(data.indices.size());
    touching(data.indices, points_within(data, 0), touches.data());
    hr = buffer_of(touches, adjacency);
    if (FAILED(hr)) (*mesh)->Release(), *mesh = nullptr;
    return hr;
}

} // namespace

extern "C" HRESULT WINAPI D3DXCreateTextW(LPDIRECT3DDEVICE9 device, HDC dc, LPCWSTR text, FLOAT deviation, FLOAT extrusion, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency, GLYPHMETRICSFLOAT *metrics)
{
    std::u16string letters;
    for (; text && *text; ++text) letters += static_cast<char16_t>(*text);
    return text_mesh(device, dc, letters, deviation, extrusion, mesh, adjacency, metrics);
}
extern "C" HRESULT WINAPI D3DXCreateTextA(LPDIRECT3DDEVICE9 device, HDC dc, LPCSTR text, FLOAT deviation, FLOAT extrusion, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency, GLYPHMETRICSFLOAT *metrics)
{
    const int count = text ? MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0) : 0;
    std::vector<WCHAR> wide(static_cast<size_t>(count) + 1);
    if (count) MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), count);
    return D3DXCreateTextW(device, dc, wide.data(), deviation, extrusion, mesh, adjacency, metrics);
}
