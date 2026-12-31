/* D3DX 9 animations and hierarchies of frames. Written for the kit from Microsoft's public D3DX reference; d3dx9.h brings it. */
#ifndef KIT_D3DX9ANIM_H
#define KIT_D3DX9ANIM_H

#include "d3dx9mesh.h"
#include "d3dx9types.h"

typedef enum _D3DXMESHDATATYPE { D3DXMESHTYPE_MESH = 1, D3DXMESHTYPE_PMESH = 2, D3DXMESHTYPE_PATCHMESH = 3, D3DXMESHTYPE_FORCE_DWORD = 0x7fffffff } D3DXMESHDATATYPE;
typedef struct _D3DXMESHDATA {
    D3DXMESHDATATYPE Type;
    union {
        LPD3DXMESH pMesh;
        struct ID3DXPMesh *pPMesh; /* the kit has no progressive meshes and no patches */
        struct ID3DXPatchMesh *pPatchMesh;
    };
} D3DXMESHDATA, *LPD3DXMESHDATA;
typedef struct _D3DXMESHCONTAINER {
    LPSTR Name;
    D3DXMESHDATA MeshData;
    LPD3DXMATERIAL pMaterials;
    LPD3DXEFFECTINSTANCE pEffects;
    DWORD NumMaterials;
    DWORD *pAdjacency;
    LPD3DXSKININFO pSkinInfo;
    struct _D3DXMESHCONTAINER *pNextMeshContainer;
} D3DXMESHCONTAINER, *LPD3DXMESHCONTAINER;
typedef struct _D3DXFRAME {
    LPSTR Name;
    D3DXMATRIX TransformationMatrix;
    LPD3DXMESHCONTAINER pMeshContainer;
    struct _D3DXFRAME *pFrameSibling, *pFrameFirstChild;
} D3DXFRAME, *LPD3DXFRAME;

typedef struct _D3DXKEY_VECTOR3 { FLOAT Time; D3DXVECTOR3 Value; } D3DXKEY_VECTOR3, *LPD3DXKEY_VECTOR3;
typedef struct _D3DXKEY_QUATERNION { FLOAT Time; D3DXQUATERNION Value; } D3DXKEY_QUATERNION, *LPD3DXKEY_QUATERNION;
typedef struct _D3DXKEY_CALLBACK { FLOAT Time; LPVOID pCallbackData; } D3DXKEY_CALLBACK, *LPD3DXKEY_CALLBACK;
typedef enum _D3DXCOMPRESSION_FLAGS { D3DXCOMPRESS_DEFAULT = 0, D3DXCOMPRESS_FORCE_DWORD = 0x7fffffff } D3DXCOMPRESSION_FLAGS;
typedef enum _D3DXPLAYBACK_TYPE { D3DXPLAY_LOOP = 0, D3DXPLAY_ONCE = 1, D3DXPLAY_PINGPONG = 2, D3DXPLAY_FORCE_DWORD = 0x7fffffff } D3DXPLAYBACK_TYPE;
typedef enum _D3DXCALLBACK_SEARCH_FLAGS {
    D3DXCALLBACK_SEARCH_EXCLUDING_INITIAL_POSITION = 1, D3DXCALLBACK_SEARCH_BEHIND_INITIAL_POSITION = 2, D3DXCALLBACK_SEARCH_FORCE_DWORD = 0x7fffffff
} D3DXCALLBACK_SEARCH_FLAGS;

typedef enum _D3DXPRIORITY_TYPE { D3DXPRIORITY_LOW = 0, D3DXPRIORITY_HIGH = 1, D3DXPRIORITY_FORCE_DWORD = 0x7fffffff } D3DXPRIORITY_TYPE;
typedef struct _D3DXTRACK_DESC {
    D3DXPRIORITY_TYPE Priority;
    FLOAT Weight, Speed;
    double Position;
    BOOL Enable;
} D3DXTRACK_DESC, *LPD3DXTRACK_DESC;
typedef enum _D3DXEVENT_TYPE {
    D3DXEVENT_TRACKSPEED = 0, D3DXEVENT_TRACKWEIGHT = 1, D3DXEVENT_TRACKPOSITION = 2, D3DXEVENT_TRACKENABLE = 3, D3DXEVENT_PRIORITYBLEND = 4, D3DXEVENT_FORCE_DWORD = 0x7fffffff
} D3DXEVENT_TYPE;
typedef enum _D3DXTRANSITION_TYPE { D3DXTRANSITION_LINEAR = 0, D3DXTRANSITION_EASEINEASEOUT = 1, D3DXTRANSITION_FORCE_DWORD = 0x7fffffff } D3DXTRANSITION_TYPE;
typedef struct _D3DXEVENT_DESC {
    D3DXEVENT_TYPE Type;
    UINT Track;
    double StartTime, Duration;
    D3DXTRANSITION_TYPE Transition;
    union { FLOAT Weight, Speed; double Position; BOOL Enable; };
} D3DXEVENT_DESC, *LPD3DXEVENT_DESC;
typedef DWORD D3DXEVENTHANDLE, *LPD3DXEVENTHANDLE;

/* What the program itself writes. These have no IUnknown. */
#undef INTERFACE
#define INTERFACE ID3DXAllocateHierarchy
DECLARE_INTERFACE(ID3DXAllocateHierarchy) {
    STDMETHOD(CreateFrame)(THIS_ LPCSTR name, LPD3DXFRAME *frame) PURE;
    STDMETHOD(CreateMeshContainer)(THIS_ LPCSTR name, const D3DXMESHDATA *data, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, const DWORD *adjacency,
                                   LPD3DXSKININFO skin, LPD3DXMESHCONTAINER *container) PURE;
    STDMETHOD(DestroyFrame)(THIS_ LPD3DXFRAME frame) PURE;
    STDMETHOD(DestroyMeshContainer)(THIS_ LPD3DXMESHCONTAINER container) PURE;
};
#undef INTERFACE
typedef struct ID3DXAllocateHierarchy *LPD3DXALLOCATEHIERARCHY;
#define INTERFACE ID3DXLoadUserData
DECLARE_INTERFACE(ID3DXLoadUserData) {
    STDMETHOD(LoadTopLevelData)(THIS_ LPD3DXFILEDATA object) PURE;
    STDMETHOD(LoadFrameChildData)(THIS_ LPD3DXFRAME frame, LPD3DXFILEDATA object) PURE;
    STDMETHOD(LoadMeshChildData)(THIS_ LPD3DXMESHCONTAINER container, LPD3DXFILEDATA object) PURE;
};
#undef INTERFACE
typedef struct ID3DXLoadUserData *LPD3DXLOADUSERDATA;
#define INTERFACE ID3DXSaveUserData
DECLARE_INTERFACE(ID3DXSaveUserData) {
    STDMETHOD(AddFrameChildData)(THIS_ const D3DXFRAME *frame, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) PURE;
    STDMETHOD(AddMeshChildData)(THIS_ const D3DXMESHCONTAINER *container, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) PURE;
    STDMETHOD(AddTopLevelDataObjectsPre)(THIS_ LPD3DXFILESAVEOBJECT save) PURE;
    STDMETHOD(AddTopLevelDataObjectsPost)(THIS_ LPD3DXFILESAVEOBJECT save) PURE;
    STDMETHOD(RegisterTemplates)(THIS_ LPD3DXFILE file) PURE;
    STDMETHOD(SaveTemplates)(THIS_ LPD3DXFILESAVEOBJECT save) PURE;
};
#undef INTERFACE
typedef struct ID3DXSaveUserData *LPD3DXSAVEUSERDATA;
#define INTERFACE ID3DXAnimationCallbackHandler
DECLARE_INTERFACE(ID3DXAnimationCallbackHandler) {
    STDMETHOD(HandleCallback)(THIS_ UINT track, LPVOID data) PURE;
};
#undef INTERFACE
typedef struct ID3DXAnimationCallbackHandler *LPD3DXANIMATIONCALLBACKHANDLER;

#define KIT_D3DX_ANIMATION_SET \
    STDMETHOD_(LPCSTR, GetName)(THIS) PURE; \
    STDMETHOD_(double, GetPeriod)(THIS) PURE; \
    STDMETHOD_(double, GetPeriodicPosition)(THIS_ double position) PURE; \
    STDMETHOD_(UINT, GetNumAnimations)(THIS) PURE; \
    STDMETHOD(GetAnimationNameByIndex)(THIS_ UINT index, LPCSTR *name) PURE; \
    STDMETHOD(GetAnimationIndexByName)(THIS_ LPCSTR name, UINT *index) PURE; \
    STDMETHOD(GetSRT)(THIS_ double position, UINT animation, D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation) PURE; \
    STDMETHOD(GetCallback)(THIS_ double position, DWORD flags, double *at, LPVOID *data) PURE;

#define INTERFACE ID3DXAnimationSet
DECLARE_INTERFACE_(ID3DXAnimationSet, IUnknown) {
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_ANIMATION_SET
};
#undef INTERFACE
typedef struct ID3DXAnimationSet *LPD3DXANIMATIONSET;
#define INTERFACE ID3DXKeyframedAnimationSet
DECLARE_INTERFACE_(ID3DXKeyframedAnimationSet, ID3DXAnimationSet) {
#ifndef __cplusplus /* in C++ these come from ID3DXAnimationSet */
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_ANIMATION_SET
#endif
    STDMETHOD_(D3DXPLAYBACK_TYPE, GetPlaybackType)(THIS) PURE;
    STDMETHOD_(double, GetSourceTicksPerSecond)(THIS) PURE;
    STDMETHOD_(UINT, GetNumScaleKeys)(THIS_ UINT animation) PURE;
    STDMETHOD(GetScaleKeys)(THIS_ UINT animation, LPD3DXKEY_VECTOR3 keys) PURE;
    STDMETHOD(GetScaleKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_VECTOR3 out) PURE;
    STDMETHOD(SetScaleKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_VECTOR3 value) PURE;
    STDMETHOD_(UINT, GetNumRotationKeys)(THIS_ UINT animation) PURE;
    STDMETHOD(GetRotationKeys)(THIS_ UINT animation, LPD3DXKEY_QUATERNION keys) PURE;
    STDMETHOD(GetRotationKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_QUATERNION out) PURE;
    STDMETHOD(SetRotationKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_QUATERNION value) PURE;
    STDMETHOD_(UINT, GetNumTranslationKeys)(THIS_ UINT animation) PURE;
    STDMETHOD(GetTranslationKeys)(THIS_ UINT animation, LPD3DXKEY_VECTOR3 keys) PURE;
    STDMETHOD(GetTranslationKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_VECTOR3 out) PURE;
    STDMETHOD(SetTranslationKey)(THIS_ UINT animation, UINT key, LPD3DXKEY_VECTOR3 value) PURE;
    STDMETHOD_(UINT, GetNumCallbackKeys)(THIS) PURE;
    STDMETHOD(GetCallbackKeys)(THIS_ LPD3DXKEY_CALLBACK keys) PURE;
    STDMETHOD(GetCallbackKey)(THIS_ UINT key, LPD3DXKEY_CALLBACK out) PURE;
    STDMETHOD(SetCallbackKey)(THIS_ UINT key, LPD3DXKEY_CALLBACK value) PURE;
    STDMETHOD(UnregisterScaleKey)(THIS_ UINT animation, UINT key) PURE;
    STDMETHOD(UnregisterRotationKey)(THIS_ UINT animation, UINT key) PURE;
    STDMETHOD(UnregisterTranslationKey)(THIS_ UINT animation, UINT key) PURE;
    STDMETHOD(RegisterAnimationSRTKeys)(THIS_ LPCSTR name, UINT scales, UINT rotations, UINT translations, const D3DXKEY_VECTOR3 *scale, const D3DXKEY_QUATERNION *rotation,
                                        const D3DXKEY_VECTOR3 *translation, DWORD *index) PURE;
    STDMETHOD(Compress)(THIS_ DWORD flags, FLOAT lossiness, LPD3DXFRAME hierarchy, LPD3DXBUFFER *data) PURE;
    STDMETHOD(UnregisterAnimation)(THIS_ UINT index) PURE;
};
#undef INTERFACE
typedef struct ID3DXKeyframedAnimationSet *LPD3DXKEYFRAMEDANIMATIONSET;
#define INTERFACE ID3DXCompressedAnimationSet
DECLARE_INTERFACE_(ID3DXCompressedAnimationSet, ID3DXAnimationSet) {
#ifndef __cplusplus
    KIT_D3DX_IUNKNOWN
    KIT_D3DX_ANIMATION_SET
#endif
    STDMETHOD_(D3DXPLAYBACK_TYPE, GetPlaybackType)(THIS) PURE;
    STDMETHOD_(double, GetSourceTicksPerSecond)(THIS) PURE;
    STDMETHOD(GetCompressedData)(THIS_ LPD3DXBUFFER *data) PURE;
    STDMETHOD_(UINT, GetNumCallbackKeys)(THIS) PURE;
    STDMETHOD(GetCallbackKeys)(THIS_ LPD3DXKEY_CALLBACK keys) PURE;
};
#undef INTERFACE
typedef struct ID3DXCompressedAnimationSet *LPD3DXCOMPRESSEDANIMATIONSET;

#define INTERFACE ID3DXAnimationController
DECLARE_INTERFACE_(ID3DXAnimationController, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD_(UINT, GetMaxNumAnimationOutputs)(THIS) PURE;
    STDMETHOD_(UINT, GetMaxNumAnimationSets)(THIS) PURE;
    STDMETHOD_(UINT, GetMaxNumTracks)(THIS) PURE;
    STDMETHOD_(UINT, GetMaxNumEvents)(THIS) PURE;
    STDMETHOD(RegisterAnimationOutput)(THIS_ LPCSTR name, D3DXMATRIX *matrix, D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation) PURE;
    STDMETHOD(RegisterAnimationSet)(THIS_ LPD3DXANIMATIONSET set) PURE;
    STDMETHOD(UnregisterAnimationSet)(THIS_ LPD3DXANIMATIONSET set) PURE;
    STDMETHOD_(UINT, GetNumAnimationSets)(THIS) PURE;
    STDMETHOD(GetAnimationSet)(THIS_ UINT index, LPD3DXANIMATIONSET *set) PURE;
    STDMETHOD(GetAnimationSetByName)(THIS_ LPCSTR name, LPD3DXANIMATIONSET *set) PURE;
    STDMETHOD(AdvanceTime)(THIS_ double delta, LPD3DXANIMATIONCALLBACKHANDLER handler) PURE;
    STDMETHOD(ResetTime)(THIS) PURE;
    STDMETHOD_(double, GetTime)(THIS) PURE;
    STDMETHOD(SetTrackAnimationSet)(THIS_ UINT track, LPD3DXANIMATIONSET set) PURE;
    STDMETHOD(GetTrackAnimationSet)(THIS_ UINT track, LPD3DXANIMATIONSET *set) PURE;
    STDMETHOD(SetTrackPriority)(THIS_ UINT track, D3DXPRIORITY_TYPE priority) PURE;
    STDMETHOD(SetTrackSpeed)(THIS_ UINT track, FLOAT speed) PURE;
    STDMETHOD(SetTrackWeight)(THIS_ UINT track, FLOAT weight) PURE;
    STDMETHOD(SetTrackPosition)(THIS_ UINT track, double position) PURE;
    STDMETHOD(SetTrackEnable)(THIS_ UINT track, BOOL enable) PURE;
    STDMETHOD(SetTrackDesc)(THIS_ UINT track, LPD3DXTRACK_DESC desc) PURE;
    STDMETHOD(GetTrackDesc)(THIS_ UINT track, LPD3DXTRACK_DESC desc) PURE;
    STDMETHOD(SetPriorityBlend)(THIS_ FLOAT weight) PURE;
    STDMETHOD_(FLOAT, GetPriorityBlend)(THIS) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, KeyTrackSpeed)(THIS_ UINT track, FLOAT speed, double start, double duration, D3DXTRANSITION_TYPE transition) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, KeyTrackWeight)(THIS_ UINT track, FLOAT weight, double start, double duration, D3DXTRANSITION_TYPE transition) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, KeyTrackPosition)(THIS_ UINT track, double position, double start) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, KeyTrackEnable)(THIS_ UINT track, BOOL enable, double start) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, KeyPriorityBlend)(THIS_ FLOAT weight, double start, double duration, D3DXTRANSITION_TYPE transition) PURE;
    STDMETHOD(UnkeyEvent)(THIS_ D3DXEVENTHANDLE event) PURE;
    STDMETHOD(UnkeyAllTrackEvents)(THIS_ UINT track) PURE;
    STDMETHOD(UnkeyAllPriorityBlends)(THIS) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, GetCurrentTrackEvent)(THIS_ UINT track, D3DXEVENT_TYPE type) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, GetCurrentPriorityBlend)(THIS) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, GetUpcomingTrackEvent)(THIS_ UINT track, D3DXEVENTHANDLE event) PURE;
    STDMETHOD_(D3DXEVENTHANDLE, GetUpcomingPriorityBlend)(THIS_ D3DXEVENTHANDLE event) PURE;
    STDMETHOD(ValidateEvent)(THIS_ D3DXEVENTHANDLE event) PURE;
    STDMETHOD(GetEventDesc)(THIS_ D3DXEVENTHANDLE event, LPD3DXEVENT_DESC desc) PURE;
    STDMETHOD(CloneAnimationController)(THIS_ UINT outputs, UINT sets, UINT tracks, UINT events, struct ID3DXAnimationController **clone) PURE;
};
#undef INTERFACE
typedef struct ID3DXAnimationController *LPD3DXANIMATIONCONTROLLER;

#ifdef UNICODE
#define D3DXLoadMeshHierarchyFromX D3DXLoadMeshHierarchyFromXW
#define D3DXSaveMeshHierarchyToFile D3DXSaveMeshHierarchyToFileW
#else
#define D3DXLoadMeshHierarchyFromX D3DXLoadMeshHierarchyFromXA
#define D3DXSaveMeshHierarchyToFile D3DXSaveMeshHierarchyToFileA
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern const GUID IID_ID3DXAnimationSet, IID_ID3DXKeyframedAnimationSet, IID_ID3DXCompressedAnimationSet, IID_ID3DXAnimationController;

HRESULT WINAPI D3DXLoadMeshHierarchyFromXA(LPCSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader, LPD3DXFRAME *root,
                                           LPD3DXANIMATIONCONTROLLER *controller);
HRESULT WINAPI D3DXLoadMeshHierarchyFromXW(LPCWSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader, LPD3DXFRAME *root,
                                           LPD3DXANIMATIONCONTROLLER *controller);
HRESULT WINAPI D3DXLoadMeshHierarchyFromXInMemory(LPCVOID data, DWORD size, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader,
                                                  LPD3DXFRAME *root, LPD3DXANIMATIONCONTROLLER *controller);
HRESULT WINAPI D3DXSaveMeshHierarchyToFileA(LPCSTR file, DWORD format, const D3DXFRAME *root, LPD3DXANIMATIONCONTROLLER controller, LPD3DXSAVEUSERDATA saver);
HRESULT WINAPI D3DXSaveMeshHierarchyToFileW(LPCWSTR file, DWORD format, const D3DXFRAME *root, LPD3DXANIMATIONCONTROLLER controller, LPD3DXSAVEUSERDATA saver);

HRESULT WINAPI D3DXFrameDestroy(LPD3DXFRAME root, LPD3DXALLOCATEHIERARCHY memory);
HRESULT WINAPI D3DXFrameAppendChild(LPD3DXFRAME parent, const D3DXFRAME *child);
LPD3DXFRAME WINAPI D3DXFrameFind(const D3DXFRAME *root, LPCSTR name);
HRESULT WINAPI D3DXFrameRegisterNamedMatrices(LPD3DXFRAME root, LPD3DXANIMATIONCONTROLLER controller);
UINT WINAPI D3DXFrameNumNamedMatrices(const D3DXFRAME *root);
HRESULT WINAPI D3DXFrameCalculateBoundingSphere(const D3DXFRAME *root, D3DXVECTOR3 *centre, FLOAT *radius);

HRESULT WINAPI D3DXCreateKeyframedAnimationSet(LPCSTR name, double ticks, D3DXPLAYBACK_TYPE playback, UINT animations, UINT callbacks, const D3DXKEY_CALLBACK *keys,
                                               LPD3DXKEYFRAMEDANIMATIONSET *set);
HRESULT WINAPI D3DXCreateCompressedAnimationSet(LPCSTR name, double ticks, D3DXPLAYBACK_TYPE playback, LPD3DXBUFFER data, UINT callbacks, const D3DXKEY_CALLBACK *keys,
                                                LPD3DXCOMPRESSEDANIMATIONSET *set);
HRESULT WINAPI D3DXCreateAnimationController(UINT outputs, UINT sets, UINT tracks, UINT events, LPD3DXANIMATIONCONTROLLER *controller);

#ifdef __cplusplus
}
#endif

#endif
