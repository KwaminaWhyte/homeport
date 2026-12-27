/* The DirectDraw objects. The primary surface of a full-screen program is what the kit's window shows; one of a
 * windowed program writes through to the program's own window. */
#ifndef KIT_DDRAW_KIT_H
#define KIT_DDRAW_KIT_H

#include "pixels.h"

#include <vector>

extern "C" {
#include "../window/kit.h"
}

template <class Interface> class Counted : public Interface {
  public:
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = references_ ? --references_ : 0;
        if (!left) last_release();
        return left;
    }

  protected:
    virtual ~Counted() {}
    virtual void last_release() { delete this; }
    HRESULT query_known(REFIID wanted, void **out, bool known)
    {
        if (!out) return DDERR_INVALIDPARAMS;
        known = known || wanted == IID_IUnknown;
        *out = known ? static_cast<Interface *>(this) : NULL;
        if (known) AddRef();
        return known ? DD_OK : E_NOINTERFACE;
    }
    HRESULT query(REFIID wanted, REFIID own, void **out) { return query_known(wanted, out, wanted == own); }
    ULONG references_ = 1;
};

class Palette final : public Counted<IDirectDrawPalette> {
  public:
    Palette(DWORD caps, const PALETTEENTRY *entries);
    PALETTEENTRY colors[256];

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return query(iid, IID_IDirectDrawPalette, out); }
    STDMETHODIMP GetCaps(LPDWORD caps) override;
    STDMETHODIMP GetEntries(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) override;
    STDMETHODIMP Initialize(LPDIRECTDRAW, DWORD, LPPALETTEENTRY) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP SetEntries(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) override;

  private:
    DWORD caps_;
};

class Clipper final : public Counted<IDirectDrawClipper> {
  public:
    /* The rectangles drawing is allowed in, or false when neither a window nor a list is set. */
    bool rects(std::vector<RECT> *out) const;

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return query(iid, IID_IDirectDrawClipper, out); }
    STDMETHODIMP GetClipList(LPRECT rect, LPRGNDATA list, LPDWORD size) override;
    STDMETHODIMP GetHWnd(HWND *hwnd) override;
    STDMETHODIMP Initialize(LPDIRECTDRAW, DWORD) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP IsClipListChanged(BOOL *changed) override;
    STDMETHODIMP SetClipList(LPRGNDATA list, DWORD flags) override;
    STDMETHODIMP SetHWnd(DWORD flags, HWND hwnd) override;

  private:
    HWND hwnd_ = NULL;
    std::vector<RECT> list_;
};

class Surface final : public Counted<IDirectDrawSurface> {
  public:
    Surface(LONG width, LONG height, const PixelFormat &format, DWORD caps);
    ~Surface() override;
    bool ready() const { return memory_ != NULL; }
    void add_back_buffer(Surface *buffer);
    const PALETTEENTRY *palette() const;
    bool uses(const Palette *palette) const { return palette_ == palette; }
    const Image &image() const { return image_; }
    const PixelFormat &format() const { return format_; }
    void describe(DDSURFACEDESC *out) const;
    /* Whether everything the description asks for is true of this surface. */
    bool matches(const DDSURFACEDESC &wanted) const;
    /* Lists this surface and its back buffers under the DirectDraw object that made them, until either goes. */
    void belong_to(IDirectDraw *owner);
    IDirectDraw *owner() const { return owner_; }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        bool known = iid == IID_IDirectDrawSurface || iid == IID_IDirectDrawSurface2 || iid == IID_IDirectDrawSurface3 ||
                     iid == IID_IDirectDrawSurface4 || iid == IID_IDirectDrawSurface7;
        return query_known(iid, out, known);
    }
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP AddAttachedSurface(LPDIRECTDRAWSURFACE) override { return DDERR_CANNOTATTACHSURFACE; }
    STDMETHODIMP AddOverlayDirtyRect(LPRECT) override { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP Blt(LPRECT dest, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags, LPDDBLTFX fx) override;
    STDMETHODIMP BltBatch(LPDDBLTBATCH batch, DWORD count, DWORD flags) override;
    STDMETHODIMP BltFast(DWORD x, DWORD y, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags) override;
    STDMETHODIMP DeleteAttachedSurface(DWORD, LPDIRECTDRAWSURFACE) override { return DDERR_CANNOTDETACHSURFACE; }
    STDMETHODIMP EnumAttachedSurfaces(LPVOID context, LPDDENUMSURFACESCALLBACK callback) override;
    STDMETHODIMP EnumOverlayZOrders(DWORD, LPVOID, LPDDENUMSURFACESCALLBACK) override { return DDERR_NOOVERLAYHW; }
    STDMETHODIMP Flip(LPDIRECTDRAWSURFACE target, DWORD flags) override;
    STDMETHODIMP GetAttachedSurface(LPDDSCAPS caps, LPDIRECTDRAWSURFACE *attached) override;
    STDMETHODIMP GetBltStatus(DWORD) override { return DD_OK; }
    STDMETHODIMP GetCaps(LPDDSCAPS caps) override;
    STDMETHODIMP GetClipper(LPDIRECTDRAWCLIPPER *clipper) override;
    STDMETHODIMP GetColorKey(DWORD flags, LPDDCOLORKEY key) override;
    STDMETHODIMP GetDC(HDC *dc) override;
    STDMETHODIMP GetFlipStatus(DWORD) override { return DD_OK; }
    STDMETHODIMP GetOverlayPosition(LPLONG, LPLONG) override { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP GetPalette(LPDIRECTDRAWPALETTE *palette) override;
    STDMETHODIMP GetPixelFormat(LPDDPIXELFORMAT format) override;
    STDMETHODIMP GetSurfaceDesc(LPDDSURFACEDESC desc) override;
    STDMETHODIMP Initialize(LPDIRECTDRAW, LPDDSURFACEDESC) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP IsLost() override { return DD_OK; }
    STDMETHODIMP Lock(LPRECT rect, LPDDSURFACEDESC desc, DWORD flags, HANDLE event) override;
    STDMETHODIMP ReleaseDC(HDC dc) override;
    STDMETHODIMP Restore() override { return DD_OK; }
    STDMETHODIMP SetClipper(LPDIRECTDRAWCLIPPER clipper) override;
    STDMETHODIMP SetColorKey(DWORD flags, LPDDCOLORKEY key) override;
    STDMETHODIMP SetOverlayPosition(LONG, LONG) override { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP SetPalette(LPDIRECTDRAWPALETTE palette) override;
    STDMETHODIMP Unlock(LPVOID pointer) override;
    STDMETHODIMP UpdateOverlay(LPRECT, LPDIRECTDRAWSURFACE, LPRECT, DWORD, LPDDOVERLAYFX) override { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP UpdateOverlayDisplay(DWORD) override { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP UpdateOverlayZOrder(DWORD, LPDIRECTDRAWSURFACE) override { return DDERR_NOTAOVERLAYSURFACE; }

  private:
    void last_release() override;
    bool busy() const { return locked_ || dc_; }
    bool contains(const RECT &rect) const;
    HRESULT draw(const RECT &dest, const Surface *source, const RECT &src, const ColorKeys &keys, DWORD color,
                 bool mirror_x, bool mirror_y);
    void changed(const RECT &rect);

    BYTE *memory_;
    Image image_;
    PixelFormat format_;
    DWORD caps_;
    IDirectDraw *owner_ = NULL;         /* no reference is held */
    Surface *front_ = NULL;             /* set on a back buffer */
    std::vector<Surface *> back_;       /* set on a front buffer, which owns them */
    Palette *palette_ = NULL;
    Clipper *clipper_ = NULL;
    bool has_key_[2] = {false, false};  /* source, destination */
    DDCOLORKEY key_[2];
    bool locked_ = false;
    HDC dc_ = NULL;
    HBITMAP dc_bitmap_ = NULL;
    HGDIOBJ dc_old_ = NULL;
    std::vector<uint32_t> dc_before_;
};

/* Every surface that belongs to a DirectDraw object, oldest first. */
extern std::vector<Surface *> owned_surfaces;

/* display.cpp: the screen, which every DirectDraw object shares. */
struct Display {
    HWND hwnd;
    LONG width, height;
    DWORD bits;
    bool exclusive;
    Surface *primary;
};
extern Display display;
void display_reset(void);
void display_open(void);
void display_changed(const RECT &rect);
/* The time until the 60 Hz display next starts a frame. */
void display_wait_frame(void);
DWORD display_scan_line(void);

#endif
