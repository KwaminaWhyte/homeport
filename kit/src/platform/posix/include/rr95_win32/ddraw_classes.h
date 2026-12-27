/* The DirectDraw interfaces as C++ sees them: the same methods in the same order as the C tables. */
#ifndef RR95_WIN32_DDRAW_CLASSES_H
#define RR95_WIN32_DDRAW_CLASSES_H

struct IDirectDraw : public IUnknown {
    STDMETHOD(Compact)() PURE;
    STDMETHOD(CreateClipper)(DWORD flags, LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer) PURE;
    STDMETHOD(CreatePalette)(DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *palette, IUnknown *outer) PURE;
    STDMETHOD(CreateSurface)(LPDDSURFACEDESC desc, LPDIRECTDRAWSURFACE *surface, IUnknown *outer) PURE;
    STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE source, LPDIRECTDRAWSURFACE *duplicate) PURE;
    STDMETHOD(EnumDisplayModes)(DWORD flags, LPDDSURFACEDESC desc, LPVOID context,
                                LPDDENUMMODESCALLBACK callback) PURE;
    STDMETHOD(EnumSurfaces)(DWORD flags, LPDDSURFACEDESC desc, LPVOID context,
                            LPDDENUMSURFACESCALLBACK callback) PURE;
    STDMETHOD(FlipToGDISurface)() PURE;
    STDMETHOD(GetCaps)(LPDDCAPS driver, LPDDCAPS hel) PURE;
    STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC desc) PURE;
    STDMETHOD(GetFourCCCodes)(LPDWORD count, LPDWORD codes) PURE;
    STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE *surface) PURE;
    STDMETHOD(GetMonitorFrequency)(LPDWORD frequency) PURE;
    STDMETHOD(GetScanLine)(LPDWORD line) PURE;
    STDMETHOD(GetVerticalBlankStatus)(LPBOOL in_blank) PURE;
    STDMETHOD(Initialize)(GUID *guid) PURE;
    STDMETHOD(RestoreDisplayMode)() PURE;
    STDMETHOD(SetCooperativeLevel)(HWND hwnd, DWORD flags) PURE;
    STDMETHOD(SetDisplayMode)(DWORD width, DWORD height, DWORD bpp) PURE;
    STDMETHOD(WaitForVerticalBlank)(DWORD flags, HANDLE event) PURE;
};

struct IDirectDrawSurface : public IUnknown {
    STDMETHOD(AddAttachedSurface)(LPDIRECTDRAWSURFACE attached) PURE;
    STDMETHOD(AddOverlayDirtyRect)(LPRECT rect) PURE;
    STDMETHOD(Blt)(LPRECT dest, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags, LPDDBLTFX fx) PURE;
    STDMETHOD(BltBatch)(LPDDBLTBATCH batch, DWORD count, DWORD flags) PURE;
    STDMETHOD(BltFast)(DWORD x, DWORD y, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags) PURE;
    STDMETHOD(DeleteAttachedSurface)(DWORD flags, LPDIRECTDRAWSURFACE attached) PURE;
    STDMETHOD(EnumAttachedSurfaces)(LPVOID context, LPDDENUMSURFACESCALLBACK callback) PURE;
    STDMETHOD(EnumOverlayZOrders)(DWORD flags, LPVOID context, LPDDENUMSURFACESCALLBACK callback) PURE;
    STDMETHOD(Flip)(LPDIRECTDRAWSURFACE target, DWORD flags) PURE;
    STDMETHOD(GetAttachedSurface)(LPDDSCAPS caps, LPDIRECTDRAWSURFACE *attached) PURE;
    STDMETHOD(GetBltStatus)(DWORD flags) PURE;
    STDMETHOD(GetCaps)(LPDDSCAPS caps) PURE;
    STDMETHOD(GetClipper)(LPDIRECTDRAWCLIPPER *clipper) PURE;
    STDMETHOD(GetColorKey)(DWORD flags, LPDDCOLORKEY key) PURE;
    STDMETHOD(GetDC)(HDC *dc) PURE;
    STDMETHOD(GetFlipStatus)(DWORD flags) PURE;
    STDMETHOD(GetOverlayPosition)(LPLONG x, LPLONG y) PURE;
    STDMETHOD(GetPalette)(LPDIRECTDRAWPALETTE *palette) PURE;
    STDMETHOD(GetPixelFormat)(LPDDPIXELFORMAT format) PURE;
    STDMETHOD(GetSurfaceDesc)(LPDDSURFACEDESC desc) PURE;
    STDMETHOD(Initialize)(LPDIRECTDRAW dd, LPDDSURFACEDESC desc) PURE;
    STDMETHOD(IsLost)() PURE;
    STDMETHOD(Lock)(LPRECT rect, LPDDSURFACEDESC desc, DWORD flags, HANDLE event) PURE;
    STDMETHOD(ReleaseDC)(HDC dc) PURE;
    STDMETHOD(Restore)() PURE;
    STDMETHOD(SetClipper)(LPDIRECTDRAWCLIPPER clipper) PURE;
    STDMETHOD(SetColorKey)(DWORD flags, LPDDCOLORKEY key) PURE;
    STDMETHOD(SetOverlayPosition)(LONG x, LONG y) PURE;
    STDMETHOD(SetPalette)(LPDIRECTDRAWPALETTE palette) PURE;
    STDMETHOD(Unlock)(LPVOID pointer) PURE;
    STDMETHOD(UpdateOverlay)(LPRECT src, LPDIRECTDRAWSURFACE dest, LPRECT dest_rect, DWORD flags,
                             LPDDOVERLAYFX fx) PURE;
    STDMETHOD(UpdateOverlayDisplay)(DWORD flags) PURE;
    STDMETHOD(UpdateOverlayZOrder)(DWORD flags, LPDIRECTDRAWSURFACE reference) PURE;
};

struct IDirectDrawPalette : public IUnknown {
    STDMETHOD(GetCaps)(LPDWORD caps) PURE;
    STDMETHOD(GetEntries)(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) PURE;
    STDMETHOD(Initialize)(LPDIRECTDRAW dd, DWORD flags, LPPALETTEENTRY entries) PURE;
    STDMETHOD(SetEntries)(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) PURE;
};

struct IDirectDrawClipper : public IUnknown {
    STDMETHOD(GetClipList)(LPRECT rect, LPRGNDATA list, LPDWORD size) PURE;
    STDMETHOD(GetHWnd)(HWND *hwnd) PURE;
    STDMETHOD(Initialize)(LPDIRECTDRAW dd, DWORD flags) PURE;
    STDMETHOD(IsClipListChanged)(BOOL *changed) PURE;
    STDMETHOD(SetClipList)(LPRGNDATA list, DWORD flags) PURE;
    STDMETHOD(SetHWnd)(DWORD flags, HWND hwnd) PURE;
};

#endif
