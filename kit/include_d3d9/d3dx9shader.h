/* D3DX 9 shader constants. Written for the kit from Microsoft's public D3DX reference. */
#ifndef KIT_D3DX9SHADER_H
#define KIT_D3DX9SHADER_H

#include "d3dx9core.h"

/* From the maths of D3DX. */
typedef struct D3DXVECTOR4 D3DXVECTOR4;
typedef struct D3DXMATRIX D3DXMATRIX;

typedef LPCSTR D3DXHANDLE; /* what a table gave, or the constant's name itself */
typedef D3DXHANDLE *LPD3DXHANDLE;

typedef enum _D3DXREGISTER_SET {
    D3DXRS_BOOL = 0,
    D3DXRS_INT4 = 1,
    D3DXRS_FLOAT4 = 2,
    D3DXRS_SAMPLER = 3,
    D3DXRS_FORCE_DWORD = 0x7fffffff
} D3DXREGISTER_SET, *LPD3DXREGISTER_SET;

typedef enum _D3DXPARAMETER_CLASS {
    D3DXPC_SCALAR = 0,
    D3DXPC_VECTOR = 1,
    D3DXPC_MATRIX_ROWS = 2,
    D3DXPC_MATRIX_COLUMNS = 3,
    D3DXPC_OBJECT = 4,
    D3DXPC_STRUCT = 5,
    D3DXPC_FORCE_DWORD = 0x7fffffff
} D3DXPARAMETER_CLASS, *LPD3DXPARAMETER_CLASS;

typedef enum _D3DXPARAMETER_TYPE {
    D3DXPT_VOID = 0,
    D3DXPT_BOOL = 1,
    D3DXPT_INT = 2,
    D3DXPT_FLOAT = 3,
    D3DXPT_STRING = 4,
    D3DXPT_TEXTURE = 5,
    D3DXPT_TEXTURE1D = 6,
    D3DXPT_TEXTURE2D = 7,
    D3DXPT_TEXTURE3D = 8,
    D3DXPT_TEXTURECUBE = 9,
    D3DXPT_SAMPLER = 10,
    D3DXPT_SAMPLER1D = 11,
    D3DXPT_SAMPLER2D = 12,
    D3DXPT_SAMPLER3D = 13,
    D3DXPT_SAMPLERCUBE = 14,
    D3DXPT_PIXELSHADER = 15,
    D3DXPT_VERTEXSHADER = 16,
    D3DXPT_PIXELFRAGMENT = 17,
    D3DXPT_VERTEXFRAGMENT = 18,
    D3DXPT_UNSUPPORTED = 19,
    D3DXPT_FORCE_DWORD = 0x7fffffff
} D3DXPARAMETER_TYPE, *LPD3DXPARAMETER_TYPE;

typedef struct _D3DXCONSTANTTABLE_DESC {
    LPCSTR Creator;
    DWORD Version;
    UINT Constants;
} D3DXCONSTANTTABLE_DESC, *LPD3DXCONSTANTTABLE_DESC;

typedef struct _D3DXCONSTANT_DESC {
    LPCSTR Name;
    D3DXREGISTER_SET RegisterSet;
    UINT RegisterIndex, RegisterCount;
    D3DXPARAMETER_CLASS Class;
    D3DXPARAMETER_TYPE Type;
    UINT Rows, Columns, Elements, StructMembers;
    UINT Bytes;
    LPCVOID DefaultValue;
} D3DXCONSTANT_DESC, *LPD3DXCONSTANT_DESC;

#undef INTERFACE
#define INTERFACE ID3DXConstantTable
DECLARE_INTERFACE_(ID3DXConstantTable, ID3DXBuffer) {
#ifndef __cplusplus /* in C++ these come from ID3DXBuffer */
    STDMETHOD(QueryInterface)(THIS_ REFIID iid, void **out) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD_(LPVOID, GetBufferPointer)(THIS) PURE;
    STDMETHOD_(DWORD, GetBufferSize)(THIS) PURE;
#endif
    STDMETHOD(GetDesc)(THIS_ D3DXCONSTANTTABLE_DESC *desc) PURE;
    STDMETHOD(GetConstantDesc)(THIS_ D3DXHANDLE constant, D3DXCONSTANT_DESC *desc, UINT *count) PURE;
    STDMETHOD_(UINT, GetSamplerIndex)(THIS_ D3DXHANDLE constant) PURE;
    STDMETHOD_(D3DXHANDLE, GetConstant)(THIS_ D3DXHANDLE constant, UINT index) PURE;
    STDMETHOD_(D3DXHANDLE, GetConstantByName)(THIS_ D3DXHANDLE constant, LPCSTR name) PURE;
    STDMETHOD_(D3DXHANDLE, GetConstantElement)(THIS_ D3DXHANDLE constant, UINT index) PURE;
    STDMETHOD(SetDefaults)(THIS_ LPDIRECT3DDEVICE9 device) PURE;
    STDMETHOD(SetValue)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, LPCVOID data, UINT bytes) PURE;
    STDMETHOD(SetBool)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, BOOL value) PURE;
    STDMETHOD(SetBoolArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const BOOL *values, UINT count) PURE;
    STDMETHOD(SetInt)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, INT value) PURE;
    STDMETHOD(SetIntArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const INT *values, UINT count) PURE;
    STDMETHOD(SetFloat)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, FLOAT value) PURE;
    STDMETHOD(SetFloatArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const FLOAT *values, UINT count) PURE;
    STDMETHOD(SetVector)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXVECTOR4 *vector) PURE;
    STDMETHOD(SetVectorArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXVECTOR4 *vectors, UINT count) PURE;
    STDMETHOD(SetMatrix)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX *matrix) PURE;
    STDMETHOD(SetMatrixArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX *matrices, UINT count) PURE;
    STDMETHOD(SetMatrixPointerArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX **matrices, UINT count) PURE;
    STDMETHOD(SetMatrixTranspose)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX *matrix) PURE;
    STDMETHOD(SetMatrixTransposeArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX *matrices, UINT count) PURE;
    STDMETHOD(SetMatrixTransposePointerArray)(THIS_ LPDIRECT3DDEVICE9 device, D3DXHANDLE constant, const D3DXMATRIX **matrices, UINT count) PURE;
};
#undef INTERFACE
typedef ID3DXConstantTable *LPD3DXCONSTANTTABLE;

#ifdef __cplusplus
extern "C" {
#endif

extern const GUID IID_ID3DXConstantTable;

HRESULT WINAPI D3DXGetShaderConstantTable(const DWORD *function, LPD3DXCONSTANTTABLE *table);
HRESULT WINAPI D3DXGetShaderConstantTableEx(const DWORD *function, DWORD flags, LPD3DXCONSTANTTABLE *table);
/* S_FALSE when the shader has no such comment. */
HRESULT WINAPI D3DXFindShaderComment(const DWORD *function, DWORD fourcc, LPCVOID *data, UINT *bytes);
UINT WINAPI D3DXGetShaderSize(const DWORD *function);
DWORD WINAPI D3DXGetShaderVersion(const DWORD *function);
/* The newest profile that the device can run. */
LPCSTR WINAPI D3DXGetVertexShaderProfile(LPDIRECT3DDEVICE9 device);
LPCSTR WINAPI D3DXGetPixelShaderProfile(LPDIRECT3DDEVICE9 device);

#ifdef __cplusplus
}
#endif

#endif
