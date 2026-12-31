/* D3DX 9 meshes, shapes, skins and .x files. Written for the kit from Microsoft's public D3DX reference; d3dx9.h brings it. */
#ifndef KIT_D3DX9MESH_H
#define KIT_D3DX9MESH_H

#include "d3dx9draw.h"
#include "d3dx9effect.h"
#include "d3dx9xof.h"

#define UNUSED16 (0xffff)
#define UNUSED32 (0xffffffff)

enum _D3DXMESH {
    D3DXMESH_32BIT = 0x001, D3DXMESH_DONOTCLIP = 0x002, D3DXMESH_POINTS = 0x004, D3DXMESH_RTPATCHES = 0x008,
    D3DXMESH_VB_SYSTEMMEM = 0x010, D3DXMESH_VB_MANAGED = 0x020, D3DXMESH_VB_WRITEONLY = 0x040, D3DXMESH_VB_DYNAMIC = 0x080,
    D3DXMESH_IB_SYSTEMMEM = 0x100, D3DXMESH_IB_MANAGED = 0x200, D3DXMESH_IB_WRITEONLY = 0x400, D3DXMESH_IB_DYNAMIC = 0x800,
    D3DXMESH_VB_SHARE = 0x1000, D3DXMESH_USEHWONLY = 0x2000, D3DXMESH_NPATCHES = 0x4000, D3DXMESH_VB_SOFTWAREPROCESSING = 0x8000,
    D3DXMESH_SYSTEMMEM = 0x110, D3DXMESH_MANAGED = 0x220, D3DXMESH_WRITEONLY = 0x440, D3DXMESH_DYNAMIC = 0x880, D3DXMESH_SOFTWAREPROCESSING = 0x8000
};
enum _D3DXMESHOPT {
    D3DXMESHOPT_DEVICEINDEPENDENT = 0x00400000, D3DXMESHOPT_COMPACT = 0x01000000, D3DXMESHOPT_ATTRSORT = 0x02000000, D3DXMESHOPT_VERTEXCACHE = 0x04000000,
    D3DXMESHOPT_STRIPREORDER = 0x08000000, D3DXMESHOPT_IGNOREVERTS = 0x10000000, D3DXMESHOPT_DONOTSPLIT = 0x20000000
};
enum _D3DXMESHSIMP { D3DXMESHSIMP_VERTEX = 1, D3DXMESHSIMP_FACE = 2 };
typedef enum _D3DXCLEANTYPE { D3DXCLEAN_BACKFACING = 1, D3DXCLEAN_BOWTIES = 2, D3DXCLEAN_SKINNING = 1, D3DXCLEAN_OPTIMIZATION = 1, D3DXCLEAN_SIMPLIFICATION = 3 } D3DXCLEANTYPE;
typedef enum _D3DXTANGENT {
    D3DXTANGENT_WRAP_U = 0x01, D3DXTANGENT_WRAP_V = 0x02, D3DXTANGENT_WRAP_UV = 0x03, D3DXTANGENT_DONT_NORMALIZE_PARTIALS = 0x04, D3DXTANGENT_DONT_ORTHOGONALIZE = 0x08,
    D3DXTANGENT_ORTHOGONALIZE_FROM_V = 0x010, D3DXTANGENT_ORTHOGONALIZE_FROM_U = 0x020, D3DXTANGENT_WEIGHT_BY_AREA = 0x040, D3DXTANGENT_WEIGHT_EQUAL = 0x080,
    D3DXTANGENT_WIND_CW = 0x0100, D3DXTANGENT_CALCULATE_NORMALS = 0x0200, D3DXTANGENT_GENERATE_IN_PLACE = 0x0400
} D3DXTANGENT;
#define D3DXTANGENT_NONE ((D3DXTANGENT)0)

typedef struct _D3DXATTRIBUTERANGE { DWORD AttribId, FaceStart, FaceCount, VertexStart, VertexCount; } D3DXATTRIBUTERANGE, *LPD3DXATTRIBUTERANGE;
typedef struct _D3DXMATERIAL {
    D3DMATERIAL9 MatD3D;
    LPSTR pTextureFilename;
} D3DXMATERIAL, *LPD3DXMATERIAL;
typedef enum _D3DXEFFECTDEFAULTTYPE { D3DXEDT_STRING = 1, D3DXEDT_FLOATS = 2, D3DXEDT_DWORD = 3 } D3DXEFFECTDEFAULTTYPE;
typedef struct _D3DXEFFECTDEFAULT {
    LPSTR pParamName;
    D3DXEFFECTDEFAULTTYPE Type;
    DWORD NumBytes;
    LPVOID pValue;
} D3DXEFFECTDEFAULT, *LPD3DXEFFECTDEFAULT;
typedef struct _D3DXEFFECTINSTANCE {
    LPSTR pEffectFilename;
    DWORD NumDefaults;
    LPD3DXEFFECTDEFAULT pDefaults;
} D3DXEFFECTINSTANCE, *LPD3DXEFFECTINSTANCE;
typedef struct _D3DXATTRIBUTEWEIGHTS { FLOAT Position, Boundary, Normal, Diffuse, Specular, Texcoord[8], Tangent, Binormal; } D3DXATTRIBUTEWEIGHTS, *LPD3DXATTRIBUTEWEIGHTS;
enum _D3DXWELDEPSILONSFLAGS { D3DXWELDEPSILONS_WELDALL = 1, D3DXWELDEPSILONS_WELDPARTIALMATCHES = 2, D3DXWELDEPSILONS_DONOTREMOVEVERTICES = 4, D3DXWELDEPSILONS_DONOTSPLIT = 8 };
typedef struct _D3DXWELDEPSILONS { FLOAT Position, BlendWeights, Normal, PSize, Specular, Diffuse, Texcoord[8], Tangent, Binormal, TessFactor; } D3DXWELDEPSILONS, *LPD3DXWELDEPSILONS;
typedef struct _D3DXBONECOMBINATION {
    DWORD AttribId, FaceStart, FaceCount, VertexStart, VertexCount;
    DWORD *BoneId;
} D3DXBONECOMBINATION, *LPD3DXBONECOMBINATION;
typedef struct _D3DXINTERSECTINFO {
    DWORD FaceIndex;
    FLOAT U, V, Dist;
} D3DXINTERSECTINFO, *LPD3DXINTERSECTINFO;

#ifdef UNICODE
#define D3DXLoadMeshFromX D3DXLoadMeshFromXW
#define D3DXSaveMeshToX D3DXSaveMeshToXW
#else
#define D3DXLoadMeshFromX D3DXLoadMeshFromXA
#define D3DXSaveMeshToX D3DXSaveMeshToXA
#endif

#ifndef KIT_GLYPHMETRICSFLOAT /* wingdi.h has these on Windows */
#define KIT_GLYPHMETRICSFLOAT
typedef struct _POINTFLOAT { FLOAT x, y; } POINTFLOAT, *PPOINTFLOAT;
typedef struct _GLYPHMETRICSFLOAT {
    FLOAT gmfBlackBoxX, gmfBlackBoxY;
    POINTFLOAT gmfptGlyphOrigin;
    FLOAT gmfCellIncX, gmfCellIncY;
} GLYPHMETRICSFLOAT, *PGLYPHMETRICSFLOAT, *LPGLYPHMETRICSFLOAT;
#endif

struct ID3DXMesh;

#define KIT_D3DX_BASE_MESH \
    STDMETHOD(DrawSubset)(THIS_ DWORD attribute) PURE; \
    STDMETHOD_(DWORD, GetNumFaces)(THIS) PURE; \
    STDMETHOD_(DWORD, GetNumVertices)(THIS) PURE; \
    STDMETHOD_(DWORD, GetFVF)(THIS) PURE; \
    STDMETHOD(GetDeclaration)(THIS_ D3DVERTEXELEMENT9 *declaration) PURE; \
    STDMETHOD_(DWORD, GetNumBytesPerVertex)(THIS) PURE; \
    STDMETHOD_(DWORD, GetOptions)(THIS) PURE; \
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE; \
    STDMETHOD(CloneMeshFVF)(THIS_ DWORD options, DWORD fvf, LPDIRECT3DDEVICE9 device, struct ID3DXMesh **clone) PURE; \
    STDMETHOD(CloneMesh)(THIS_ DWORD options, const D3DVERTEXELEMENT9 *declaration, LPDIRECT3DDEVICE9 device, struct ID3DXMesh **clone) PURE; \
    STDMETHOD(GetVertexBuffer)(THIS_ LPDIRECT3DVERTEXBUFFER9 *buffer) PURE; \
    STDMETHOD(GetIndexBuffer)(THIS_ LPDIRECT3DINDEXBUFFER9 *buffer) PURE; \
    STDMETHOD(LockVertexBuffer)(THIS_ DWORD flags, LPVOID *data) PURE; \
    STDMETHOD(UnlockVertexBuffer)(THIS) PURE; \
    STDMETHOD(LockIndexBuffer)(THIS_ DWORD flags, LPVOID *data) PURE; \
    STDMETHOD(UnlockIndexBuffer)(THIS) PURE; \
    STDMETHOD(GetAttributeTable)(THIS_ D3DXATTRIBUTERANGE *table, DWORD *count) PURE; \
    STDMETHOD(ConvertPointRepsToAdjacency)(THIS_ const DWORD *points, DWORD *adjacency) PURE; \
    STDMETHOD(ConvertAdjacencyToPointReps)(THIS_ const DWORD *adjacency, DWORD *points) PURE; \
    STDMETHOD(GenerateAdjacency)(THIS_ FLOAT epsilon, DWORD *adjacency) PURE; \
    STDMETHOD(UpdateSemantics)(THIS_ D3DVERTEXELEMENT9 *declaration) PURE;

#undef INTERFACE
#define INTERFACE ID3DXBaseMesh
DECLARE_INTERFACE_(ID3DXBaseMesh, IUnknown) {
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_BASE_MESH
};
#undef INTERFACE
typedef struct ID3DXBaseMesh *LPD3DXBASEMESH;

#define INTERFACE ID3DXMesh
DECLARE_INTERFACE_(ID3DXMesh, ID3DXBaseMesh) {
#ifndef __cplusplus /* in C++ these come from ID3DXBaseMesh */
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_BASE_MESH
#endif
    STDMETHOD(LockAttributeBuffer)(THIS_ DWORD flags, DWORD **data) PURE;
    STDMETHOD(UnlockAttributeBuffer)(THIS) PURE;
    STDMETHOD(Optimize)(THIS_ DWORD flags, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices, struct ID3DXMesh **mesh) PURE;
    STDMETHOD(OptimizeInplace)(THIS_ DWORD flags, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices) PURE;
    STDMETHOD(SetAttributeTable)(THIS_ const D3DXATTRIBUTERANGE *table, DWORD count) PURE;
};
#undef INTERFACE
typedef struct ID3DXMesh *LPD3DXMESH;

#define INTERFACE ID3DXSkinInfo
DECLARE_INTERFACE_(ID3DXSkinInfo, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(SetBoneInfluence)(THIS_ DWORD bone, DWORD count, const DWORD *vertices, const FLOAT *weights) PURE;
    STDMETHOD(SetBoneVertexInfluence)(THIS_ DWORD bone, DWORD influence, FLOAT weight) PURE;
    STDMETHOD_(DWORD, GetNumBoneInfluences)(THIS_ DWORD bone) PURE;
    STDMETHOD(GetBoneInfluence)(THIS_ DWORD bone, DWORD *vertices, FLOAT *weights) PURE;
    STDMETHOD(GetBoneVertexInfluence)(THIS_ DWORD bone, DWORD influence, FLOAT *weight, DWORD *vertex) PURE;
    STDMETHOD(GetMaxVertexInfluences)(THIS_ DWORD *most) PURE;
    STDMETHOD_(DWORD, GetNumBones)(THIS) PURE;
    STDMETHOD(FindBoneVertexInfluenceIndex)(THIS_ DWORD bone, DWORD vertex, DWORD *influence) PURE;
    STDMETHOD(GetMaxFaceInfluences)(THIS_ LPDIRECT3DINDEXBUFFER9 indices, DWORD faces, DWORD *most) PURE;
    STDMETHOD(SetMinBoneInfluence)(THIS_ FLOAT least) PURE;
    STDMETHOD_(FLOAT, GetMinBoneInfluence)(THIS) PURE;
    STDMETHOD(SetBoneName)(THIS_ DWORD bone, LPCSTR name) PURE;
    STDMETHOD_(LPCSTR, GetBoneName)(THIS_ DWORD bone) PURE;
    STDMETHOD(SetBoneOffsetMatrix)(THIS_ DWORD bone, const D3DXMATRIX *offset) PURE;
    STDMETHOD_(D3DXMATRIX *, GetBoneOffsetMatrix)(THIS_ DWORD bone) PURE;
    STDMETHOD(Clone)(THIS_ struct ID3DXSkinInfo **clone) PURE;
    STDMETHOD(Remap)(THIS_ DWORD vertices, DWORD *remap) PURE;
    STDMETHOD(SetFVF)(THIS_ DWORD fvf) PURE;
    STDMETHOD(SetDeclaration)(THIS_ const D3DVERTEXELEMENT9 *declaration) PURE;
    STDMETHOD_(DWORD, GetFVF)(THIS) PURE;
    STDMETHOD(GetDeclaration)(THIS_ D3DVERTEXELEMENT9 *declaration) PURE;
    STDMETHOD(UpdateSkinnedMesh)(THIS_ const D3DXMATRIX *bones, const D3DXMATRIX *inverse_transposes, LPCVOID source, LPVOID target) PURE;
    STDMETHOD(ConvertToBlendedMesh)(THIS_ LPD3DXMESH mesh, DWORD options, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices, DWORD *most_influences,
                                    DWORD *combinations, LPD3DXBUFFER *table, LPD3DXMESH *blended) PURE;
    STDMETHOD(ConvertToIndexedBlendedMesh)(THIS_ LPD3DXMESH mesh, DWORD options, DWORD palette, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices,
                                           DWORD *most_influences, DWORD *combinations, LPD3DXBUFFER *table, LPD3DXMESH *blended) PURE;
};
#undef INTERFACE
typedef struct ID3DXSkinInfo *LPD3DXSKININFO;

#ifdef __cplusplus
extern "C" {
#endif

extern const GUID IID_ID3DXBaseMesh, IID_ID3DXMesh, IID_ID3DXSkinInfo;

/* Layouts of vertices. D3DXFVFFromDeclarator refuses what no FVF says. */
UINT WINAPI D3DXGetDeclVertexSize(const D3DVERTEXELEMENT9 *declaration, DWORD stream);
UINT WINAPI D3DXGetDeclLength(const D3DVERTEXELEMENT9 *declaration);
UINT WINAPI D3DXGetFVFVertexSize(DWORD fvf);
HRESULT WINAPI D3DXDeclaratorFromFVF(DWORD fvf, D3DVERTEXELEMENT9 *declaration);
HRESULT WINAPI D3DXFVFFromDeclarator(const D3DVERTEXELEMENT9 *declaration, DWORD *fvf);

HRESULT WINAPI D3DXCreateMesh(DWORD faces, DWORD vertices, DWORD options, const D3DVERTEXELEMENT9 *declaration, LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXCreateMeshFVF(DWORD faces, DWORD vertices, DWORD options, DWORD fvf, LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXCreateSkinInfo(DWORD vertices, const D3DVERTEXELEMENT9 *declaration, DWORD bones, LPD3DXSKININFO *skin);
HRESULT WINAPI D3DXCreateSkinInfoFVF(DWORD vertices, DWORD fvf, DWORD bones, LPD3DXSKININFO *skin);
HRESULT WINAPI D3DXCreateSkinInfoFromBlendedMesh(LPD3DXBASEMESH mesh, DWORD bones, const D3DXBONECOMBINATION *table, LPD3DXSKININFO *skin);

/* Shapes around the origin, with positions and normals. */
HRESULT WINAPI D3DXCreatePolygon(LPDIRECT3DDEVICE9 device, FLOAT length, UINT sides, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateBox(LPDIRECT3DDEVICE9 device, FLOAT width, FLOAT height, FLOAT depth, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateCylinder(LPDIRECT3DDEVICE9 device, FLOAT radius1, FLOAT radius2, FLOAT length, UINT slices, UINT stacks, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateSphere(LPDIRECT3DDEVICE9 device, FLOAT radius, UINT slices, UINT stacks, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateTorus(LPDIRECT3DDEVICE9 device, FLOAT inner, FLOAT outer, UINT sides, UINT rings, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateTeapot(LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency);
HRESULT WINAPI D3DXCreateTextA(LPDIRECT3DDEVICE9 device, HDC dc, LPCSTR text, FLOAT deviation, FLOAT extrusion, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency, GLYPHMETRICSFLOAT *metrics);
HRESULT WINAPI D3DXCreateTextW(LPDIRECT3DDEVICE9 device, HDC dc, LPCWSTR text, FLOAT deviation, FLOAT extrusion, LPD3DXMESH *mesh, LPD3DXBUFFER *adjacency, GLYPHMETRICSFLOAT *metrics);

/* Work on meshes. */
HRESULT WINAPI D3DXComputeNormals(LPD3DXBASEMESH mesh, const DWORD *adjacency);
HRESULT WINAPI D3DXComputeTangent(LPD3DXMESH mesh, DWORD texture_index, DWORD tangent_index, DWORD binormal_index, DWORD wrap, const DWORD *adjacency);
HRESULT WINAPI D3DXComputeTangentFrame(LPD3DXMESH mesh, DWORD options);
HRESULT WINAPI D3DXComputeTangentFrameEx(LPD3DXMESH mesh, DWORD texture_semantic, DWORD texture_index, DWORD u_semantic, DWORD u_index, DWORD v_semantic, DWORD v_index, DWORD normal_semantic,
                                         DWORD normal_index, DWORD options, const DWORD *adjacency, FLOAT partial_edge, FLOAT singular_point, FLOAT normal_edge, LPD3DXMESH *out, LPD3DXBUFFER *vertices);
HRESULT WINAPI D3DXCleanMesh(D3DXCLEANTYPE type, LPD3DXMESH mesh, const DWORD *adjacency, LPD3DXMESH *clean, DWORD *new_adjacency, LPD3DXBUFFER *text);
HRESULT WINAPI D3DXValidMesh(LPD3DXMESH mesh, const DWORD *adjacency, LPD3DXBUFFER *text);
HRESULT WINAPI D3DXWeldVertices(LPD3DXMESH mesh, DWORD flags, const D3DXWELDEPSILONS *epsilons, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices);
HRESULT WINAPI D3DXSimplifyMesh(LPD3DXMESH mesh, const DWORD *adjacency, const D3DXATTRIBUTEWEIGHTS *attribute_weights, const FLOAT *vertex_weights, DWORD least, DWORD options, LPD3DXMESH *simple);
HRESULT WINAPI D3DXIntersect(LPD3DXBASEMESH mesh, const D3DXVECTOR3 *from, const D3DXVECTOR3 *direction, BOOL *hit, DWORD *face, FLOAT *u, FLOAT *v, FLOAT *distance, LPD3DXBUFFER *all,
                             DWORD *count);
HRESULT WINAPI D3DXIntersectSubset(LPD3DXBASEMESH mesh, DWORD attribute, const D3DXVECTOR3 *from, const D3DXVECTOR3 *direction, BOOL *hit, DWORD *face, FLOAT *u, FLOAT *v, FLOAT *distance,
                                   LPD3DXBUFFER *all, DWORD *count);
HRESULT WINAPI D3DXConcatenateMeshes(LPD3DXMESH *meshes, UINT count, DWORD options, const D3DXMATRIX *places, const D3DXMATRIX *textures, const D3DVERTEXELEMENT9 *declaration,
                                     LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh);
/* .x files */
HRESULT WINAPI D3DXLoadMeshFromXA(LPCSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXLoadMeshFromXW(LPCWSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXLoadMeshFromXInMemory(LPCVOID memory, DWORD size, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects,
                                         DWORD *count, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXLoadMeshFromXResource(HMODULE module, LPCSTR name, LPCSTR type, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials,
                                         LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXLoadMeshFromXof(LPD3DXFILEDATA object, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count,
                                   LPD3DXMESH *mesh);
HRESULT WINAPI D3DXLoadSkinMeshFromXof(LPD3DXFILEDATA object, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count,
                                       LPD3DXSKININFO *skin, LPD3DXMESH *mesh);
HRESULT WINAPI D3DXSaveMeshToXA(LPCSTR file, LPD3DXMESH mesh, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, DWORD format);
HRESULT WINAPI D3DXSaveMeshToXW(LPCWSTR file, LPD3DXMESH mesh, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, DWORD format);

HRESULT WINAPI D3DXOptimizeFaces(LPCVOID indices, UINT faces, UINT vertices, BOOL wide, DWORD *remap);
HRESULT WINAPI D3DXOptimizeVertices(LPCVOID indices, UINT faces, UINT vertices, BOOL wide, DWORD *remap);

#ifdef __cplusplus
}
#endif

#endif
