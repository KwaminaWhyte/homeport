/* D3DX 9 effects. Written for the kit from Microsoft's public D3DX reference; d3dx9.h brings it. */
#ifndef KIT_D3DX9EFFECT_H
#define KIT_D3DX9EFFECT_H

#include "d3dx9draw.h"
#include "d3dx9shader.h"

typedef struct D3DXVECTOR4 D3DXVECTOR4;

#define D3DXFX_DONOTSAVESTATE (1 << 0)
#define D3DXFX_DONOTSAVESHADERSTATE (1 << 1)
#define D3DXFX_DONOTSAVESAMPLERSTATE (1 << 2)
#define D3DXFX_NOT_CLONEABLE (1 << 11)
#define D3DXFX_LARGEADDRESSAWARE (1 << 17)
#define D3DX_PARAMETER_SHARED (1 << 0)
#define D3DX_PARAMETER_LITERAL (1 << 1)
#define D3DX_PARAMETER_ANNOTATION (1 << 2)

typedef struct _D3DXMACRO {
    LPCSTR Name, Definition;
} D3DXMACRO, *LPD3DXMACRO;
typedef struct ID3DXInclude *LPD3DXINCLUDE; /* the program's own object */

typedef struct _D3DXEFFECT_DESC {
    LPCSTR Creator;
    UINT Parameters, Techniques, Functions;
} D3DXEFFECT_DESC;
typedef struct _D3DXPARAMETER_DESC {
    LPCSTR Name, Semantic;
    D3DXPARAMETER_CLASS Class;
    D3DXPARAMETER_TYPE Type;
    UINT Rows, Columns, Elements, Annotations, StructMembers;
    DWORD Flags;
    UINT Bytes;
} D3DXPARAMETER_DESC;
typedef struct _D3DXTECHNIQUE_DESC {
    LPCSTR Name;
    UINT Passes, Annotations;
} D3DXTECHNIQUE_DESC;
typedef struct _D3DXPASS_DESC {
    LPCSTR Name;
    UINT Annotations;
    const DWORD *pVertexShaderFunction, *pPixelShaderFunction;
} D3DXPASS_DESC;
typedef struct _D3DXFUNCTION_DESC {
    LPCSTR Name;
    UINT Annotations;
} D3DXFUNCTION_DESC;

#undef INTERFACE
#define INTERFACE ID3DXEffectPool
DECLARE_INTERFACE_(ID3DXEffectPool, IUnknown) {
    KIT_D3DX_IUNKNOWN
};
#undef INTERFACE
typedef ID3DXEffectPool *LPD3DXEFFECTPOOL;

/* An object of the program's own, which gets the settings instead of the device. */
#define INTERFACE ID3DXEffectStateManager
DECLARE_INTERFACE_(ID3DXEffectStateManager, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(SetTransform)(THIS_ D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) PURE;
    STDMETHOD(SetMaterial)(THIS_ const D3DMATERIAL9 *material) PURE;
    STDMETHOD(SetLight)(THIS_ DWORD index, const D3DLIGHT9 *light) PURE;
    STDMETHOD(LightEnable)(THIS_ DWORD index, BOOL enable) PURE;
    STDMETHOD(SetRenderState)(THIS_ D3DRENDERSTATETYPE state, DWORD value) PURE;
    STDMETHOD(SetTexture)(THIS_ DWORD stage, LPDIRECT3DBASETEXTURE9 texture) PURE;
    STDMETHOD(SetTextureStageState)(THIS_ DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) PURE;
    STDMETHOD(SetSamplerState)(THIS_ DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) PURE;
    STDMETHOD(SetNPatchMode)(THIS_ FLOAT segments) PURE;
    STDMETHOD(SetFVF)(THIS_ DWORD fvf) PURE;
    STDMETHOD(SetVertexShader)(THIS_ LPDIRECT3DVERTEXSHADER9 shader) PURE;
    STDMETHOD(SetVertexShaderConstantF)(THIS_ UINT index, const FLOAT *values, UINT count) PURE;
    STDMETHOD(SetVertexShaderConstantI)(THIS_ UINT index, const INT *values, UINT count) PURE;
    STDMETHOD(SetVertexShaderConstantB)(THIS_ UINT index, const BOOL *values, UINT count) PURE;
    STDMETHOD(SetPixelShader)(THIS_ LPDIRECT3DPIXELSHADER9 shader) PURE;
    STDMETHOD(SetPixelShaderConstantF)(THIS_ UINT index, const FLOAT *values, UINT count) PURE;
    STDMETHOD(SetPixelShaderConstantI)(THIS_ UINT index, const INT *values, UINT count) PURE;
    STDMETHOD(SetPixelShaderConstantB)(THIS_ UINT index, const BOOL *values, UINT count) PURE;
};
#undef INTERFACE
typedef ID3DXEffectStateManager *LPD3DXEFFECTSTATEMANAGER;

#define INTERFACE ID3DXBaseEffect
DECLARE_INTERFACE_(ID3DXBaseEffect, IUnknown) {
    KIT_D3DX_IUNKNOWN
#define KIT_D3DX_BASE_EFFECT \
    STDMETHOD(GetDesc)(THIS_ D3DXEFFECT_DESC *desc) PURE; \
    STDMETHOD(GetParameterDesc)(THIS_ D3DXHANDLE parameter, D3DXPARAMETER_DESC *desc) PURE; \
    STDMETHOD(GetTechniqueDesc)(THIS_ D3DXHANDLE technique, D3DXTECHNIQUE_DESC *desc) PURE; \
    STDMETHOD(GetPassDesc)(THIS_ D3DXHANDLE pass, D3DXPASS_DESC *desc) PURE; \
    STDMETHOD(GetFunctionDesc)(THIS_ D3DXHANDLE function, D3DXFUNCTION_DESC *desc) PURE; \
    STDMETHOD_(D3DXHANDLE, GetParameter)(THIS_ D3DXHANDLE parent, UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetParameterByName)(THIS_ D3DXHANDLE parent, LPCSTR name) PURE; \
    STDMETHOD_(D3DXHANDLE, GetParameterBySemantic)(THIS_ D3DXHANDLE parent, LPCSTR semantic) PURE; \
    STDMETHOD_(D3DXHANDLE, GetParameterElement)(THIS_ D3DXHANDLE parent, UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetTechnique)(THIS_ UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetTechniqueByName)(THIS_ LPCSTR name) PURE; \
    STDMETHOD_(D3DXHANDLE, GetPass)(THIS_ D3DXHANDLE technique, UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetPassByName)(THIS_ D3DXHANDLE technique, LPCSTR name) PURE; \
    STDMETHOD_(D3DXHANDLE, GetFunction)(THIS_ UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetFunctionByName)(THIS_ LPCSTR name) PURE; \
    STDMETHOD_(D3DXHANDLE, GetAnnotation)(THIS_ D3DXHANDLE object, UINT index) PURE; \
    STDMETHOD_(D3DXHANDLE, GetAnnotationByName)(THIS_ D3DXHANDLE object, LPCSTR name) PURE; \
    STDMETHOD(SetValue)(THIS_ D3DXHANDLE parameter, LPCVOID data, UINT bytes) PURE; \
    STDMETHOD(GetValue)(THIS_ D3DXHANDLE parameter, LPVOID data, UINT bytes) PURE; \
    STDMETHOD(SetBool)(THIS_ D3DXHANDLE parameter, BOOL value) PURE; \
    STDMETHOD(GetBool)(THIS_ D3DXHANDLE parameter, BOOL *value) PURE; \
    STDMETHOD(SetBoolArray)(THIS_ D3DXHANDLE parameter, const BOOL *values, UINT count) PURE; \
    STDMETHOD(GetBoolArray)(THIS_ D3DXHANDLE parameter, BOOL *values, UINT count) PURE; \
    STDMETHOD(SetInt)(THIS_ D3DXHANDLE parameter, INT value) PURE; \
    STDMETHOD(GetInt)(THIS_ D3DXHANDLE parameter, INT *value) PURE; \
    STDMETHOD(SetIntArray)(THIS_ D3DXHANDLE parameter, const INT *values, UINT count) PURE; \
    STDMETHOD(GetIntArray)(THIS_ D3DXHANDLE parameter, INT *values, UINT count) PURE; \
    STDMETHOD(SetFloat)(THIS_ D3DXHANDLE parameter, FLOAT value) PURE; \
    STDMETHOD(GetFloat)(THIS_ D3DXHANDLE parameter, FLOAT *value) PURE; \
    STDMETHOD(SetFloatArray)(THIS_ D3DXHANDLE parameter, const FLOAT *values, UINT count) PURE; \
    STDMETHOD(GetFloatArray)(THIS_ D3DXHANDLE parameter, FLOAT *values, UINT count) PURE; \
    STDMETHOD(SetVector)(THIS_ D3DXHANDLE parameter, const D3DXVECTOR4 *vector) PURE; \
    STDMETHOD(GetVector)(THIS_ D3DXHANDLE parameter, D3DXVECTOR4 *vector) PURE; \
    STDMETHOD(SetVectorArray)(THIS_ D3DXHANDLE parameter, const D3DXVECTOR4 *vectors, UINT count) PURE; \
    STDMETHOD(GetVectorArray)(THIS_ D3DXHANDLE parameter, D3DXVECTOR4 *vectors, UINT count) PURE; \
    STDMETHOD(SetMatrix)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX *matrix) PURE; \
    STDMETHOD(GetMatrix)(THIS_ D3DXHANDLE parameter, D3DXMATRIX *matrix) PURE; \
    STDMETHOD(SetMatrixArray)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX *matrices, UINT count) PURE; \
    STDMETHOD(GetMatrixArray)(THIS_ D3DXHANDLE parameter, D3DXMATRIX *matrices, UINT count) PURE; \
    STDMETHOD(SetMatrixPointerArray)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX **matrices, UINT count) PURE; \
    STDMETHOD(GetMatrixPointerArray)(THIS_ D3DXHANDLE parameter, D3DXMATRIX **matrices, UINT count) PURE; \
    STDMETHOD(SetMatrixTranspose)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX *matrix) PURE; \
    STDMETHOD(GetMatrixTranspose)(THIS_ D3DXHANDLE parameter, D3DXMATRIX *matrix) PURE; \
    STDMETHOD(SetMatrixTransposeArray)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX *matrices, UINT count) PURE; \
    STDMETHOD(GetMatrixTransposeArray)(THIS_ D3DXHANDLE parameter, D3DXMATRIX *matrices, UINT count) PURE; \
    STDMETHOD(SetMatrixTransposePointerArray)(THIS_ D3DXHANDLE parameter, const D3DXMATRIX **matrices, UINT count) PURE; \
    STDMETHOD(GetMatrixTransposePointerArray)(THIS_ D3DXHANDLE parameter, D3DXMATRIX **matrices, UINT count) PURE; \
    STDMETHOD(SetString)(THIS_ D3DXHANDLE parameter, LPCSTR text) PURE; \
    STDMETHOD(GetString)(THIS_ D3DXHANDLE parameter, LPCSTR *text) PURE; \
    STDMETHOD(SetTexture)(THIS_ D3DXHANDLE parameter, LPDIRECT3DBASETEXTURE9 texture) PURE; \
    STDMETHOD(GetTexture)(THIS_ D3DXHANDLE parameter, LPDIRECT3DBASETEXTURE9 *texture) PURE; \
    STDMETHOD(GetPixelShader)(THIS_ D3DXHANDLE parameter, LPDIRECT3DPIXELSHADER9 *shader) PURE; \
    STDMETHOD(GetVertexShader)(THIS_ D3DXHANDLE parameter, LPDIRECT3DVERTEXSHADER9 *shader) PURE; \
    STDMETHOD(SetArrayRange)(THIS_ D3DXHANDLE parameter, UINT start, UINT stop) PURE;
    KIT_D3DX_BASE_EFFECT
};
#undef INTERFACE
typedef ID3DXBaseEffect *LPD3DXBASEEFFECT;

#define INTERFACE ID3DXEffect
DECLARE_INTERFACE_(ID3DXEffect, ID3DXBaseEffect) {
#ifndef __cplusplus /* in C++ these come from ID3DXBaseEffect */
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_BASE_EFFECT
#endif
    STDMETHOD(GetPool)(THIS_ LPD3DXEFFECTPOOL *pool) PURE;
    STDMETHOD(SetTechnique)(THIS_ D3DXHANDLE technique) PURE;
    STDMETHOD_(D3DXHANDLE, GetCurrentTechnique)(THIS) PURE;
    STDMETHOD(ValidateTechnique)(THIS_ D3DXHANDLE technique) PURE;
    STDMETHOD(FindNextValidTechnique)(THIS_ D3DXHANDLE technique, D3DXHANDLE *next) PURE;
    STDMETHOD_(BOOL, IsParameterUsed)(THIS_ D3DXHANDLE parameter, D3DXHANDLE technique) PURE;
    STDMETHOD(Begin)(THIS_ UINT *passes, DWORD flags) PURE;
    STDMETHOD(BeginPass)(THIS_ UINT pass) PURE;
    STDMETHOD(CommitChanges)(THIS) PURE;
    STDMETHOD(EndPass)(THIS) PURE;
    STDMETHOD(End)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
    STDMETHOD(SetStateManager)(THIS_ LPD3DXEFFECTSTATEMANAGER manager) PURE;
    STDMETHOD(GetStateManager)(THIS_ LPD3DXEFFECTSTATEMANAGER *manager) PURE;
    STDMETHOD(BeginParameterBlock)(THIS) PURE;
    STDMETHOD_(D3DXHANDLE, EndParameterBlock)(THIS) PURE;
    STDMETHOD(ApplyParameterBlock)(THIS_ D3DXHANDLE block) PURE;
    STDMETHOD(DeleteParameterBlock)(THIS_ D3DXHANDLE block) PURE;
    STDMETHOD(CloneEffect)(THIS_ LPDIRECT3DDEVICE9 device, ID3DXEffect **effect) PURE;
    STDMETHOD(SetRawValue)(THIS_ D3DXHANDLE parameter, LPCVOID data, UINT offset, UINT bytes) PURE;
};
#undef INTERFACE
typedef ID3DXEffect *LPD3DXEFFECT;

#ifdef __cplusplus
extern "C" {
#endif

extern const GUID IID_ID3DXEffectPool, IID_ID3DXBaseEffect, IID_ID3DXEffect, IID_ID3DXEffectStateManager;

/* Effects made with the same pool share the parameters that are marked so. */
HRESULT WINAPI D3DXCreateEffectPool(LPD3DXEFFECTPOOL *pool);
HRESULT WINAPI D3DXCreateEffect(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT bytes, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
/* skipped: parameters that the program sets by itself, with ; between their names. */
HRESULT WINAPI D3DXCreateEffectEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT bytes, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR skipped, DWORD flags,
                                  LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromFileA(LPDIRECT3DDEVICE9 device, LPCSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                         LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromFileW(LPDIRECT3DDEVICE9 device, LPCWSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                         LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromFileExA(LPDIRECT3DDEVICE9 device, LPCSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR skipped, DWORD flags,
                                           LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromFileExW(LPDIRECT3DDEVICE9 device, LPCWSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR skipped, DWORD flags,
                                           LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
/* From raw data (RT_RCDATA) among the resources of a module; null for the program itself. */
HRESULT WINAPI D3DXCreateEffectFromResourceA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                             LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromResourceW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                             LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromResourceExA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR skipped,
                                               DWORD flags, LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);
HRESULT WINAPI D3DXCreateEffectFromResourceExW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR skipped,
                                               DWORD flags, LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors);

#ifdef __cplusplus
}
#endif

#endif
