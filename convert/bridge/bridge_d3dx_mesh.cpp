// D3DX for 32-bit programs: meshes, shapes and skins. A mesh's buffers are locked as Direct3D's are: the program gets memory
// that it can reach, and what it wrote there goes back on unlock.
#include "bridge_d3d9.h"
#include "../../kit/include_d3d9/d3dx9mesh.h"
#include "../../kit/src/d3d9/d3dx_math.h"

#include <map>

SAME_LAYOUT(D3DXVECTOR3, 12);
SAME_LAYOUT(D3DXMATRIX, 64);
SAME_LAYOUT(D3DVERTEXELEMENT9, 8);
SAME_LAYOUT(D3DXATTRIBUTERANGE, 20);
SAME_LAYOUT(D3DXATTRIBUTEWEIGHTS, 60);
SAME_LAYOUT(D3DXWELDEPSILONS, 68);
SAME_LAYOUT(GLYPHMETRICSFLOAT, 24);
COM_INTERFACE(ID3DXBuffer)
COM_INTERFACE(ID3DXMesh)
COM_INTERFACE(ID3DXBaseMesh)
COM_INTERFACE(ID3DXSkinInfo)
COM_INTERFACE(IDirect3DDevice9)
COM_INTERFACE(IDirect3DVertexBuffer9)
COM_INTERFACE(IDirect3DIndexBuffer9)

namespace {

struct Lent { uint32_t guest; void *host; size_t bytes; };
std::map<std::pair<ID3DXMesh *, bool>, Lent> lent; // by the mesh, and whether it is its indices

ID3DXMesh *mesh_of(Cpu *c) { return static_cast<ID3DXMesh *>(com_object(argument(c, 0))); }

template <bool Indices> void lock(Cpu *c) // (mesh, flags, out)
{
    ID3DXMesh *mesh = mesh_of(c);
    const uint32_t flags = argument(c, 1), out = argument(c, 2);
    void *host = nullptr;
    HRESULT hr = !out ? D3DERR_INVALIDCALL : Indices ? mesh->LockIndexBuffer(flags, &host) : mesh->LockVertexBuffer(flags, &host);
    if (out) M32(out) = 0;
    if (SUCCEEDED(hr) && in_guest(host)) M32(out) = guest_address(host);
    else if (SUCCEEDED(hr)) {
        const size_t bytes = Indices ? static_cast<size_t>(mesh->GetNumFaces()) * 3 * (mesh->GetOptions() & D3DXMESH_32BIT ? 4 : 2) : static_cast<size_t>(mesh->GetNumVertices()) * mesh->GetNumBytesPerVertex();
        const auto known = lent.find({mesh, Indices}); // locked twice: both see the same
        const uint32_t guest = known != lent.end() ? known->second.guest : guest_copy(host, bytes);
        if (guest) lent[{mesh, Indices}] = {guest, host, bytes}, M32(out) = guest;
        else Indices ? mesh->UnlockIndexBuffer() : mesh->UnlockVertexBuffer(), hr = E_OUTOFMEMORY;
    }
    finish(c, static_cast<uint32_t>(hr), 3);
}
template <bool Indices> void unlock(Cpu *c)
{
    ID3DXMesh *mesh = mesh_of(c);
    const auto found = lent.find({mesh, Indices});
    if (found != lent.end()) {
        std::memcpy(found->second.host, &M8(found->second.guest), found->second.bytes);
        guest_free(found->second.guest);
        lent.erase(found);
    }
    finish(c, static_cast<uint32_t>(Indices ? mesh->UnlockIndexBuffer() : mesh->UnlockVertexBuffer()), 1);
}
void bridge_D3DXConcatenateMeshes(Cpu *c) // (meshes, count, options, places, textures, declaration, device, out)
{
    const uint32_t list = argument(c, 0), count = argument(c, 1), out = argument(c, 7);
    std::vector<ID3DXMesh *> meshes;
    for (uint32_t i = 0; list && i < count; ++i) meshes.push_back(static_cast<ID3DXMesh *>(com_object(M32(list + i * 4))));
    ID3DXMesh *made = nullptr;
    const HRESULT hr = D3DXConcatenateMeshes(list ? meshes.data() : nullptr, count, argument(c, 2), pointer<const D3DXMATRIX>(argument(c, 3)), pointer<const D3DXMATRIX>(argument(c, 4)),
                                             pointer<const D3DVERTEXELEMENT9>(argument(c, 5)), static_cast<IDirect3DDevice9 *>(com_object(argument(c, 6))), out ? &made : nullptr);
    if (out) M32(out) = made ? com_number(made, "ID3DXMesh") : 0;
    finish(c, static_cast<uint32_t>(hr), 8);
}
void bridge_D3DXCreateSkinInfoFromBlendedMesh(Cpu *c) // (mesh, bones, table, out)
{
    auto *mesh = static_cast<ID3DXBaseMesh *>(com_object(argument(c, 0)));
    const uint32_t table = argument(c, 2), out = argument(c, 3);
    std::vector<D3DXBONECOMBINATION> all;
    if (mesh && table) { // one for each number that a face has
        ID3DXMesh *whole = static_cast<ID3DXMesh *>(mesh);
        DWORD *numbers = nullptr, most = 0;
        if (SUCCEEDED(whole->LockAttributeBuffer(D3DLOCK_READONLY, &numbers))) {
            for (DWORD i = 0; i < whole->GetNumFaces(); ++i) most = std::max(most, numbers[i]);
            whole->UnlockAttributeBuffer();
        }
        for (DWORD i = 0; i <= most; ++i) {
            const uint32_t at = table + i * 24;
            all.push_back({M32(at), M32(at + 4), M32(at + 8), M32(at + 12), M32(at + 16), pointer<DWORD>(M32(at + 20))});
        }
    }
    ID3DXSkinInfo *skin = nullptr;
    const HRESULT hr = D3DXCreateSkinInfoFromBlendedMesh(mesh, argument(c, 1), table ? all.data() : nullptr, out ? &skin : nullptr);
    if (out) M32(out) = skin ? com_number(skin, "ID3DXSkinInfo") : 0;
    finish(c, static_cast<uint32_t>(hr), 4);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define MESH(name) {"ID3DXMesh::" #name, automatic_method<ID3DXMesh, &ID3DXMesh::name>}
#define BASE(I, name) {#I "::" #name, automatic_method<ID3DXMesh, &ID3DXMesh::name>}
#define BASE_MESH(I) \
    UNKNOWN(I), BASE(I, DrawSubset), BASE(I, GetNumFaces), BASE(I, GetNumVertices), BASE(I, GetFVF), BASE(I, GetDeclaration), BASE(I, GetNumBytesPerVertex), BASE(I, GetOptions), \
    BASE(I, GetDevice), BASE(I, CloneMeshFVF), BASE(I, CloneMesh), BASE(I, GetVertexBuffer), BASE(I, GetIndexBuffer), {#I "::LockVertexBuffer", lock<false>}, \
    {#I "::UnlockVertexBuffer", unlock<false>}, {#I "::LockIndexBuffer", lock<true>}, {#I "::UnlockIndexBuffer", unlock<true>}, BASE(I, GetAttributeTable), \
    BASE(I, ConvertPointRepsToAdjacency), BASE(I, ConvertAdjacencyToPointReps), BASE(I, GenerateAdjacency), BASE(I, UpdateSemantics)
#define SKIN(name) METHOD(ID3DXSkinInfo, name)

BRIDGE_TABLE(guest_bridge_d3dx_mesh) {
    CALL(D3DXGetDeclVertexSize), CALL(D3DXGetDeclLength), CALL(D3DXGetFVFVertexSize), CALL(D3DXDeclaratorFromFVF), CALL(D3DXFVFFromDeclarator),
    CALL(D3DXCreateMesh), CALL(D3DXCreateMeshFVF), CALL(D3DXCreateSkinInfo), CALL(D3DXCreateSkinInfoFVF), OWN(D3DXCreateSkinInfoFromBlendedMesh),
    CALL(D3DXCreatePolygon), CALL(D3DXCreateBox), CALL(D3DXCreateCylinder), CALL(D3DXCreateSphere), CALL(D3DXCreateTorus), CALL(D3DXCreateTeapot), CALL(D3DXCreateTextA), CALL(D3DXCreateTextW),
    CALL(D3DXComputeNormals), CALL(D3DXComputeTangent), CALL(D3DXComputeTangentFrame), CALL(D3DXComputeTangentFrameEx), CALL(D3DXCleanMesh), CALL(D3DXValidMesh), CALL(D3DXWeldVertices),
    CALL(D3DXSimplifyMesh), CALL(D3DXIntersect), CALL(D3DXIntersectSubset), OWN(D3DXConcatenateMeshes), CALL(D3DXOptimizeFaces), CALL(D3DXOptimizeVertices),

    BASE_MESH(ID3DXBaseMesh),
    BASE_MESH(ID3DXMesh), MESH(LockAttributeBuffer), MESH(UnlockAttributeBuffer), MESH(Optimize), MESH(OptimizeInplace), MESH(SetAttributeTable),

    UNKNOWN(ID3DXSkinInfo), SKIN(SetBoneInfluence), SKIN(SetBoneVertexInfluence), SKIN(GetNumBoneInfluences), SKIN(GetBoneInfluence), SKIN(GetBoneVertexInfluence), SKIN(GetMaxVertexInfluences),
    SKIN(GetNumBones), SKIN(FindBoneVertexInfluenceIndex), SKIN(GetMaxFaceInfluences), SKIN(SetMinBoneInfluence), SKIN(GetMinBoneInfluence), SKIN(SetBoneName), SKIN(GetBoneName),
    SKIN(SetBoneOffsetMatrix), SKIN(GetBoneOffsetMatrix), SKIN(Clone), SKIN(Remap), SKIN(SetFVF), SKIN(SetDeclaration), SKIN(GetFVF), SKIN(GetDeclaration),
    {"ID3DXSkinInfo::UpdateSkinnedMesh", automatic_method<ID3DXSkinInfo, &ID3DXSkinInfo::UpdateSkinnedMesh, 8>}, SKIN(ConvertToBlendedMesh), SKIN(ConvertToIndexedBlendedMesh),
    {nullptr, nullptr},
};
