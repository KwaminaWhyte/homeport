/* The DirectDraw objects. The primary surface of a full-screen program is what the kit's window shows; one of a
 * windowed program writes through to the program's own window. */
#ifndef KIT_DDRAW_KIT_H
#define KIT_DDRAW_KIT_H

#include "kit_ddraw.h"
#include "pixels.h"

#include <functional>
#include <map>
#include <memory>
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
        if (!left) delete this;
        return left;
    }

  protected:
    virtual ~Counted() {}
    HRESULT query(REFIID wanted, REFIID own, void **out)
    {
        if (!out) return DDERR_INVALIDPARAMS;
        bool known = wanted == own || wanted == IID_IUnknown;
        *out = known ? static_cast<Interface *>(this) : NULL;
        if (known) AddRef();
        return known ? DD_OK : E_NOINTERFACE;
    }
    ULONG references_ = 1;
};

class Palette final : public Counted<IDirectDrawPalette> {
  public:
    Palette(DWORD caps, const PALETTEENTRY *entries);
    PALETTEENTRY colors[256];
    DWORD count() const { return caps_ & DDPCAPS_4BIT ? 16 : 256; }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return query(iid, IID_IDirectDrawPalette, out); }
    STDMETHODIMP GetCaps(LPDWORD caps) override;
    STDMETHODIMP GetEntries(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) override;
    STDMETHODIMP Initialize(LPDIRECTDRAW, DWORD, LPPALETTEENTRY) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP SetEntries(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) override;

  private:
    DWORD caps_;
};
HRESULT make_palette(DWORD flags, const PALETTEENTRY *entries, LPDIRECTDRAWPALETTE *palette, IUnknown *outer);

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
HRESULT make_clipper(LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer);

/* memory.cpp: the bytes of a surface. They come from kit_take_memory when it is set and has room, are zero, and go back
 * where they came from. Those of the program itself are only pointed at. */
class Memory {
  public:
    Memory() {}
    explicit Memory(size_t size);
    explicit Memory(void *of_program) : kind_(PROGRAM), at_((BYTE *)of_program) {}
    ~Memory();
    Memory(const Memory &) = delete;
    Memory &operator=(const Memory &) = delete;
    BYTE *at() const { return at_; }

  private:
    enum { HEAP, TAKEN, PROGRAM } kind_ = HEAP;
    BYTE *at_ = NULL;
    size_t size_ = 0;
};

class Surface;
class DirectDraw;
/* The surface behind a pointer to any version of its interface. */
Surface *surface_of_any(const void *any);
/* Gets a surface or NULL, and its description. False ends the search. A surface comes with a reference for the program. */
typedef std::function<bool(Surface *, const DDSURFACEDESC2 &)> SurfaceListener;
typedef std::function<bool(const DDSURFACEDESC2 &)> ModeListener;

/* What private data hangs on a surface under one tag. */
struct PrivateData {
    std::vector<BYTE> bytes;
    DWORD flags;
    DWORD changes; /* of the surface when it was set */
};
struct Managed {
    DWORD priority, lod;
};

/* One surface behind all versions of its interface, which versions.h has. A surface made together with others, such as a back
 * buffer, a mip level or a face of a cube, belongs to the first of them, its root, and goes with it. */
class Surface final {
  public:
    struct Shape {
        LONG width, height;
        PixelFormat format;
        DDSCAPS2 caps;
        DWORD levels;       /* this mip level and the smaller ones, or 0 when it is not one */
        DWORD z_bits;       /* asked for as a number, else 0 */
        void *memory;       /* the program's own, else NULL */
        LONG pitch;         /* of that memory */
    };
    Surface(const Shape &shape, int version);

    HRESULT query(REFIID iid, void **out);
    ULONG add_ref() { return ++references_; }
    ULONG release();
    IUnknown *view(int version) const;

    /* False without memory: there was none, or the root this one belonged to is gone. */
    bool ready() const { return image_.pixels != NULL; }
    const Image &image() const { return image_; }
    const PixelFormat &format() const { return shape_.format; }
    const DDSCAPS2 &caps() const { return shape_.caps; }
    const PALETTEENTRY *palette() const;
    bool uses(const Palette *palette) const { return palette_ == palette; }
    bool lent_as(HDC dc) const { return dc_ && dc_ == dc; }
    const DDGAMMARAMP *ramp() const { return ramp_.get(); }
    void describe(DDSURFACEDESC2 *out, int version) const;
    /* Whether everything the description asks for is true of this surface. */
    bool matches(const DDSURFACEDESC2 &wanted, int version) const;

    /* Lists this surface and those that belong to it under the DirectDraw object that made them, until either goes. */
    void belong_to(DirectDraw *owner);
    DirectDraw *owner() const { return owner_; }
    bool belongs() const { return root_ != NULL; }
    HRESULT get_draw(LPVOID *draw) const;

    /* surface_attach.cpp. `own` belongs to this root from now on, and hangs directly on `parent`. */
    void adopt(Surface *own, Surface *parent);
    /* Another surface with the same memory, or NULL when this one is of a kind that cannot have any. */
    Surface *duplicate(int version) const;
    void link(Surface *next) { attached_.push_back({next, false}); }
    HRESULT attach(Surface *surface, int version);
    HRESULT detach(DWORD flags, Surface *surface);
    HRESULT enum_attached(int version, const SurfaceListener &listener);
    Surface *find_attached(const DDSCAPS2 &wanted) const;
    HRESULT flip(const Surface *target);

    /* surface_draw.cpp */
    HRESULT blt(const RECT *dest, Surface *from, const RECT *src, DWORD flags, const DDBLTFX *fx);
    HRESULT blt_batch(const DDBLTBATCH *batch, DWORD count);
    HRESULT blt_fast(DWORD x, DWORD y, Surface *from, const RECT *src, DWORD flags);
    HRESULT lock(const RECT *rect, DDSURFACEDESC2 *desc, int version);
    HRESULT unlock(const RECT *rect);
    HRESULT unlock(const void *pixels);
    HRESULT get_dc(HDC *dc);
    HRESULT release_dc(HDC dc);

    HRESULT get_clipper(LPDIRECTDRAWCLIPPER *clipper) const;
    HRESULT set_clipper(LPDIRECTDRAWCLIPPER clipper);
    HRESULT get_color_key(DWORD flags, LPDDCOLORKEY key) const;
    HRESULT set_color_key(DWORD flags, const DDCOLORKEY *key);
    HRESULT get_palette(LPDIRECTDRAWPALETTE *palette) const;
    HRESULT set_palette(LPDIRECTDRAWPALETTE palette);
    HRESULT get_pixel_format(LPDDPIXELFORMAT format) const;

    /* surface_data.cpp */
    HRESULT set_desc(const DDSURFACEDESC2 &desc);
    HRESULT set_private(REFGUID tag, const void *data, DWORD bytes, DWORD flags);
    HRESULT get_private(REFGUID tag, void *data, DWORD *bytes);
    HRESULT free_private(REFGUID tag);
    HRESULT get_uniqueness(DWORD *value) const;
    HRESULT touch();
    HRESULT set_managed(DWORD Managed::*which, DWORD value);
    HRESULT get_managed(DWORD Managed::*which, DWORD *value) const;
    HRESULT get_ramp(DDGAMMARAMP *ramp) const;
    HRESULT set_ramp(const DDGAMMARAMP *ramp);
    /* What IDirect3DTexture::Load does: takes the picture, its mip levels, colour key and palette from another texture. */
    HRESULT load(Surface *from);

  private:
    struct Views;
    struct Attached {
        Surface *surface;
        bool counted; /* the program attached it, and it holds a reference */
    };
    struct Locked {
        RECT rect;
        const void *pixels;
    };
    ~Surface();
    void retire();
    void lose_memory();
    void free_all_private();
    void drop_attached(size_t at);
    void forget(const Surface *gone);
    bool managed() const { return (shape_.caps.dwCaps2 & (DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE)) != 0; }
    bool busy() const { return !locks_.empty() || dc_; }
    bool contains(const RECT &rect) const;
    RECT whole() const { return {0, 0, image_.width, image_.height}; }
    std::vector<Surface *> flip_chain() const;
    HRESULT blt_other(const RECT &to, const Surface *from, const RECT &in, DWORD flags, const ColorKeys &keys, DWORD effects);
    HRESULT blt_blocks(const RECT &to, const Surface *from, const RECT &in);
    void draw(const RECT &dest, const Image *source, const RECT &src, const ColorKeys &keys, DWORD color, bool mirror_x, bool mirror_y);
    void changed(const RECT &rect);
    HRESULT unlocked(size_t at);

    Views *views_;
    ULONG references_ = 1;
    const int version_;                 /* of the DirectDraw interface that made it */
    Shape shape_;
    std::shared_ptr<Memory> memory_;    /* shared with its duplicates */
    Image image_;                       /* for DXT the pitch is that of a row of blocks */
    DirectDraw *owner_ = NULL;          /* held only by the surfaces of version 4 and 7 */
    Surface *root_ = NULL;              /* set on one that belongs to another */
    std::vector<Surface *> own_;        /* set on a root: all that belong to it */
    std::vector<Attached> attached_;    /* directly */
    Surface *attached_to_ = NULL;       /* by the program */
    Palette *palette_ = NULL;
    Clipper *clipper_ = NULL;
    bool has_key_[2] = {false, false};  /* source, destination */
    DDCOLORKEY key_[2];
    std::vector<Locked> locks_;
    HDC dc_ = NULL;
    HBITMAP dc_bitmap_ = NULL;
    HGDIOBJ dc_old_ = NULL;
    std::vector<uint32_t> dc_before_;
    DWORD changes_ = 0;
    struct BeforeGuid {
        bool operator()(const GUID &a, const GUID &b) const { return memcmp(&a, &b, sizeof a) < 0; }
    };
    std::map<GUID, PrivateData, BeforeGuid> private_;
    Managed managed_ = {0, 0};
    std::unique_ptr<DDGAMMARAMP> ramp_;
};

/* One DirectDraw behind all versions of its interface. Surfaces made by version 4 and 7 keep it alive; the others lose it when
 * the program lets go. */
class DirectDraw final {
  public:
    DirectDraw();
    HRESULT query(REFIID iid, void **out);
    ULONG add_ref() { return ++references_; }
    ULONG release();
    IUnknown *view(int version) const;
    void hold() { ++held_; }
    void let_go();
    bool wanted() const { return references_ != 0; }

    /* create.cpp */
    HRESULT create_surface(const DDSURFACEDESC2 &desc, int version, Surface **surface);
    HRESULT duplicate_surface(const Surface *from, int version, Surface **surface);
    HRESULT enum_surfaces(DWORD flags, const DDSURFACEDESC2 *wanted, int version, const SurfaceListener &listener);

    void enum_modes(const DDSURFACEDESC2 *wanted, const ModeListener &listener);
    HRESULT get_caps(LPDDCAPS driver, LPDDCAPS hel);
    HRESULT get_codes(LPDWORD count, LPDWORD codes);
    HRESULT get_memory(LPDWORD total, LPDWORD available);
    void get_mode(DDSURFACEDESC2 *desc);
    HRESULT get_scan_line(LPDWORD line);
    HRESULT get_blank(LPBOOL in_blank);
    HRESULT wait_blank(DWORD flags);
    HRESULT restore_mode();
    HRESULT set_level(HWND hwnd, DWORD flags);
    HRESULT set_mode(DWORD width, DWORD height, DWORD bpp);
    Surface *gdi_surface();
    Surface *surface_with(HDC dc);

  private:
    struct Views;
    ~DirectDraw();
    HRESULT make_surface(const DDSURFACEDESC2 &desc, int version, Surface **out);

    Views *views_;
    ULONG references_ = 1, held_ = 0;
    bool level_set_ = false, mode_set_ = false;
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
    const DirectDraw *user; /* the one that set the cooperative level last */
};
extern Display display;
void display_reset(void);
void display_open(void);
void display_changed(const RECT &rect);
/* The time until the 60 Hz display next starts a frame. */
void display_wait_frame(void);
DWORD display_scan_line(void);

#endif
