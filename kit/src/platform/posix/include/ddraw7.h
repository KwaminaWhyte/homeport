/* DirectDraw 7, from Microsoft's documentation. Included at the end of ddraw.h. */
#ifndef RR95_DDRAW7_H
#define RR95_DDRAW7_H

RR95_EXTERN_C_BEGIN

DEFINE_GUID(IID_IDirectDraw7, 0x15E65EC0, 0x3B9C, 0x11D2, 0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B);
DEFINE_GUID(IID_IDirectDrawSurface7, 0x06675A80, 0x3B9B, 0x11D2, 0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B);

typedef struct IDirectDraw7 IDirectDraw7, *LPDIRECTDRAW7;
typedef struct IDirectDrawSurface7 IDirectDrawSurface7, *LPDIRECTDRAWSURFACE7;

typedef struct _DDSCAPS2 {
    DWORD dwCaps;
    DWORD dwCaps2;
    DWORD dwCaps3;
    union {
        DWORD dwCaps4;
        DWORD dwVolumeDepth;
    };
} DDSCAPS2, *LPDDSCAPS2;
typedef struct _DDSURFACEDESC2 {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwHeight;
    DWORD dwWidth;
    union {
        LONG lPitch;
        DWORD dwLinearSize;
    };
    union {
        DWORD dwBackBufferCount;
        DWORD dwDepth;
    };
    union {
        DWORD dwMipMapCount;
        DWORD dwRefreshRate;
        DWORD dwSrcVBHandle;
    };
    DWORD dwAlphaBitDepth;
    DWORD dwReserved;
    LPVOID lpSurface;
    union {
        DDCOLORKEY ddckCKDestOverlay;
        DWORD dwEmptyFaceColor;
    };
    DDCOLORKEY ddckCKDestBlt;
    DDCOLORKEY ddckCKSrcOverlay;
    DDCOLORKEY ddckCKSrcBlt;
    union {
        DDPIXELFORMAT ddpfPixelFormat;
        DWORD dwFVF;
    };
    DDSCAPS2 ddsCaps;
    DWORD dwTextureStage;
} DDSURFACEDESC2, *LPDDSURFACEDESC2;
typedef struct tagDDDEVICEIDENTIFIER2 {
    char szDriver[512];
    char szDescription[512];
    LARGE_INTEGER liDriverVersion;
    DWORD dwVendorId;
    DWORD dwDeviceId;
    DWORD dwSubSysId;
    DWORD dwRevision;
    GUID guidDeviceIdentifier;
    DWORD dwWHQLLevel;
} DDDEVICEIDENTIFIER2, *LPDDDEVICEIDENTIFIER2;
typedef HRESULT (CALLBACK *LPDDENUMMODESCALLBACK2)(LPDDSURFACEDESC2, LPVOID);
typedef HRESULT (CALLBACK *LPDDENUMSURFACESCALLBACK7)(LPDIRECTDRAWSURFACE7, LPDDSURFACEDESC2, LPVOID);
#define DDSCL_SETFOCUSWINDOW 0x00000080
#define DDSCL_MULTITHREADED 0x00000400
#define DDSCL_FPUSETUP 0x00000800

#undef INTERFACE
#define INTERFACE IDirectDraw7
DECLARE_INTERFACE_(IDirectDraw7, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Compact)(THIS) PURE;
    STDMETHOD(CreateClipper)(THIS_ DWORD flags, LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer) PURE;
    STDMETHOD(CreatePalette)(THIS_ DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *palette,
        IUnknown *outer) PURE;
    STDMETHOD(CreateSurface)(THIS_ LPDDSURFACEDESC2 desc, LPDIRECTDRAWSURFACE7 *surface, IUnknown *outer) PURE;
    STDMETHOD(DuplicateSurface)(THIS_ LPDIRECTDRAWSURFACE7 source, LPDIRECTDRAWSURFACE7 *duplicate) PURE;
    STDMETHOD(EnumDisplayModes)(THIS_ DWORD flags, LPDDSURFACEDESC2 desc, LPVOID context,
        LPDDENUMMODESCALLBACK2 callback) PURE;
    STDMETHOD(EnumSurfaces)(THIS_ DWORD flags, LPDDSURFACEDESC2 desc, LPVOID context,
        LPDDENUMSURFACESCALLBACK7 callback) PURE;
    STDMETHOD(FlipToGDISurface)(THIS) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDDCAPS driver, LPDDCAPS hel) PURE;
    STDMETHOD(GetDisplayMode)(THIS_ LPDDSURFACEDESC2 desc) PURE;
    STDMETHOD(GetFourCCCodes)(THIS_ LPDWORD count, LPDWORD codes) PURE;
    STDMETHOD(GetGDISurface)(THIS_ LPDIRECTDRAWSURFACE7 *surface) PURE;
    STDMETHOD(GetMonitorFrequency)(THIS_ LPDWORD frequency) PURE;
    STDMETHOD(GetScanLine)(THIS_ LPDWORD line) PURE;
    STDMETHOD(GetVerticalBlankStatus)(THIS_ LPBOOL in_blank) PURE;
    STDMETHOD(Initialize)(THIS_ GUID *guid) PURE;
    STDMETHOD(RestoreDisplayMode)(THIS) PURE;
    STDMETHOD(SetCooperativeLevel)(THIS_ HWND hwnd, DWORD flags) PURE;
    STDMETHOD(SetDisplayMode)(THIS_ DWORD width, DWORD height, DWORD bpp, DWORD refresh_rate, DWORD flags) PURE;
    STDMETHOD(WaitForVerticalBlank)(THIS_ DWORD flags, HANDLE event) PURE;
    STDMETHOD(GetAvailableVidMem)(THIS_ LPDDSCAPS2 caps, LPDWORD total, LPDWORD available) PURE;
    STDMETHOD(GetSurfaceFromDC)(THIS_ HDC dc, LPDIRECTDRAWSURFACE7 *surface) PURE;
    STDMETHOD(RestoreAllSurfaces)(THIS) PURE;
    STDMETHOD(TestCooperativeLevel)(THIS) PURE;
    STDMETHOD(GetDeviceIdentifier)(THIS_ LPDDDEVICEIDENTIFIER2 identifier, DWORD flags) PURE;
    STDMETHOD(StartModeTest)(THIS_ LPSIZE modes, DWORD count, DWORD flags) PURE;
    STDMETHOD(EvaluateMode)(THIS_ DWORD flags, DWORD *seconds) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectDrawSurface7
DECLARE_INTERFACE_(IDirectDrawSurface7, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(AddAttachedSurface)(THIS_ LPDIRECTDRAWSURFACE7 attached) PURE;
    STDMETHOD(AddOverlayDirtyRect)(THIS_ LPRECT rect) PURE;
    STDMETHOD(Blt)(THIS_ LPRECT dest, LPDIRECTDRAWSURFACE7 source, LPRECT src, DWORD flags, LPDDBLTFX fx) PURE;
    STDMETHOD(BltBatch)(THIS_ LPDDBLTBATCH batch, DWORD count, DWORD flags) PURE;
    STDMETHOD(BltFast)(THIS_ DWORD x, DWORD y, LPDIRECTDRAWSURFACE7 source, LPRECT src, DWORD flags) PURE;
    STDMETHOD(DeleteAttachedSurface)(THIS_ DWORD flags, LPDIRECTDRAWSURFACE7 attached) PURE;
    STDMETHOD(EnumAttachedSurfaces)(THIS_ LPVOID context, LPDDENUMSURFACESCALLBACK7 callback) PURE;
    STDMETHOD(EnumOverlayZOrders)(THIS_ DWORD flags, LPVOID context, LPDDENUMSURFACESCALLBACK7 callback) PURE;
    STDMETHOD(Flip)(THIS_ LPDIRECTDRAWSURFACE7 target, DWORD flags) PURE;
    STDMETHOD(GetAttachedSurface)(THIS_ LPDDSCAPS2 caps, LPDIRECTDRAWSURFACE7 *attached) PURE;
    STDMETHOD(GetBltStatus)(THIS_ DWORD flags) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDDSCAPS2 caps) PURE;
    STDMETHOD(GetClipper)(THIS_ LPDIRECTDRAWCLIPPER *clipper) PURE;
    STDMETHOD(GetColorKey)(THIS_ DWORD flags, LPDDCOLORKEY key) PURE;
    STDMETHOD(GetDC)(THIS_ HDC *dc) PURE;
    STDMETHOD(GetFlipStatus)(THIS_ DWORD flags) PURE;
    STDMETHOD(GetOverlayPosition)(THIS_ LPLONG x, LPLONG y) PURE;
    STDMETHOD(GetPalette)(THIS_ LPDIRECTDRAWPALETTE *palette) PURE;
    STDMETHOD(GetPixelFormat)(THIS_ LPDDPIXELFORMAT format) PURE;
    STDMETHOD(GetSurfaceDesc)(THIS_ LPDDSURFACEDESC2 desc) PURE;
    STDMETHOD(Initialize)(THIS_ LPDIRECTDRAW dd, LPDDSURFACEDESC2 desc) PURE;
    STDMETHOD(IsLost)(THIS) PURE;
    STDMETHOD(Lock)(THIS_ LPRECT rect, LPDDSURFACEDESC2 desc, DWORD flags, HANDLE event) PURE;
    STDMETHOD(ReleaseDC)(THIS_ HDC dc) PURE;
    STDMETHOD(Restore)(THIS) PURE;
    STDMETHOD(SetClipper)(THIS_ LPDIRECTDRAWCLIPPER clipper) PURE;
    STDMETHOD(SetColorKey)(THIS_ DWORD flags, LPDDCOLORKEY key) PURE;
    STDMETHOD(SetOverlayPosition)(THIS_ LONG x, LONG y) PURE;
    STDMETHOD(SetPalette)(THIS_ LPDIRECTDRAWPALETTE palette) PURE;
    STDMETHOD(Unlock)(THIS_ LPRECT rect) PURE;
    STDMETHOD(UpdateOverlay)(THIS_ LPRECT src, LPDIRECTDRAWSURFACE7 dest, LPRECT dest_rect, DWORD flags,
        LPDDOVERLAYFX fx) PURE;
    STDMETHOD(UpdateOverlayDisplay)(THIS_ DWORD flags) PURE;
    STDMETHOD(UpdateOverlayZOrder)(THIS_ DWORD flags, LPDIRECTDRAWSURFACE7 reference) PURE;
    STDMETHOD(GetDDInterface)(THIS_ LPVOID *dd) PURE;
    STDMETHOD(PageLock)(THIS_ DWORD flags) PURE;
    STDMETHOD(PageUnlock)(THIS_ DWORD flags) PURE;
    STDMETHOD(SetSurfaceDesc)(THIS_ LPDDSURFACEDESC2 desc, DWORD flags) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID tag, LPVOID data, DWORD bytes, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID tag, LPVOID data, LPDWORD bytes) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID tag) PURE;
    STDMETHOD(GetUniquenessValue)(THIS_ LPDWORD value) PURE;
    STDMETHOD(ChangeUniquenessValue)(THIS) PURE;
    STDMETHOD(SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD(GetPriority)(THIS_ LPDWORD priority) PURE;
    STDMETHOD(SetLOD)(THIS_ DWORD level) PURE;
    STDMETHOD(GetLOD)(THIS_ LPDWORD level) PURE;
};

HRESULT WINAPI DirectDrawCreateEx(GUID *guid, LPVOID *out, REFIID iid, IUnknown *outer);

RR95_EXTERN_C_END

#endif
