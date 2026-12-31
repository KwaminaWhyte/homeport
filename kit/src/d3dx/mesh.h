/* What the parts of D3DX that work on meshes share. */
#ifndef KIT_D3DX_MESH_H
#define KIT_D3DX_MESH_H

#include "../../include_d3d9/d3dx9mesh.h"
#include "../d3d9/d3dx_math.h"
#include "memory.h"

#include <vector>

namespace kit_mesh {

using Layout = std::vector<D3DVERTEXELEMENT9>; /* with D3DDECL_END at the end */
bool layout_of(const D3DVERTEXELEMENT9 *declaration, Layout &out); /* false for one that is not a mesh's: more than one stream, too long, over 64 KB */
bool layout_of(DWORD fvf, Layout &out);
bool same_layout(const Layout &a, const Layout &b);
const D3DVERTEXELEMENT9 *find(const Layout &layout, int usage, int index = 0);
const D3DVERTEXELEMENT9 *find_position(const Layout &layout); /* transformed ones too */
struct Four { float v[4]; };
Four read_element(const BYTE *vertex, const D3DVERTEXELEMENT9 &element);
void write_element(BYTE *vertex, const D3DVERTEXELEMENT9 &element, const Four &value);

/* A mesh outside its buffers. */
struct Data {
    Layout layout;
    UINT stride = 0;
    std::vector<BYTE> vertices;
    std::vector<DWORD> indices, attributes; /* three and one for each face */
    std::vector<D3DXATTRIBUTERANGE> table;

    size_t faces() const { return indices.size() / 3; }
    size_t count() const { return stride ? vertices.size() / stride : 0; }
    BYTE *vertex(size_t i) { return vertices.data() + i * stride; }
    const BYTE *vertex(size_t i) const { return vertices.data() + i * stride; }
    D3DXVECTOR3 position(size_t i) const;
    void set_layout(const Layout &to); /* with the values that both have */
    void order_vertices(const std::vector<DWORD> &old); /* for each new vertex, the one that it was */
};
HRESULT read(ID3DXBaseMesh *mesh, Data &out);
HRESULT write(ID3DXBaseMesh *mesh, const Data &data); /* the vertices and indices of one of the same size */
HRESULT create(IDirect3DDevice9 *device, DWORD options, const Data &data, ID3DXMesh **out);

/* order.cpp: which faces touch, and orders of faces. */
std::vector<DWORD> points_within(const Data &data, float epsilon); /* for each vertex the first one at its place */
void touching(const std::vector<DWORD> &indices, const std::vector<DWORD> &points, DWORD *adjacency);
std::vector<DWORD> points_of(const std::vector<DWORD> &indices, const DWORD *adjacency, size_t vertices);
struct Orders { std::vector<DWORD> faces, vertices, adjacency; }; /* for each new one the old one */
void optimize(Data &data, DWORD flags, const DWORD *adjacency, Orders &out);
std::vector<DWORD> cache_order(const DWORD *indices, size_t faces, size_t vertices); /* faces that share vertices come near each other */

struct Combination { DWORD attribute, first_face, faces, first_vertex, vertices; std::vector<DWORD> bones; };
HRESULT table_of(const std::vector<Combination> &all, ID3DXBuffer **out); /* D3DXBONECOMBINATION, with the bones behind them */

HRESULT buffer_of(const std::vector<DWORD> &words, ID3DXBuffer **out); /* does nothing when out is null */

} // namespace kit_mesh

#endif
