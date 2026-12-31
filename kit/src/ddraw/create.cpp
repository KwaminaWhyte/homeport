/* Making surfaces and DirectDraw objects, and finding the ones there are. */
#include "ddraw_kit.h"

#include <algorithm>
#include <wchar.h>

HRESULT (*kit_ddraw_wrap)(void **object, int version) = NULL;

enum : DWORD { ALL_MANAGED = DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE, MOST_LEVELS = 32 };

/* What a depth buffer holds is said as a number of bits before version 4, or as a format. */
static HRESULT depth_format(const DDSURFACEDESC2 &desc, Surface::Shape *shape)
{
    if (desc.dwFlags & DDSD_PIXELFORMAT) {
        if (!format_from(&desc.ddpfPixelFormat, &shape->format) || !(shape->format.flags & DDPF_ZBUFFER)) return DDERR_INVALIDPIXELFORMAT;
        return DD_OK;
    }
    if (!(desc.dwFlags & DDSD_ZBUFFERBITDEPTH)) return DDERR_INVALIDPARAMS;
    shape->z_bits = desc.dwMipMapCount; /* the same place */
    if (shape->z_bits != 16 && shape->z_bits != 24 && shape->z_bits != 32) return DDERR_INVALIDPARAMS;
    shape->format = z_format_of_depth(shape->z_bits);
    return DD_OK;
}

/* The levels of a mip chain, from the whole picture down to 1x1 unless the program counts them itself. */
static HRESULT count_levels(const DDSURFACEDESC2 &desc, Surface::Shape *shape)
{
    const DWORD caps = shape->caps.dwCaps;
    if (!(caps & DDSCAPS_MIPMAP)) return DD_OK;
    if (!(caps & DDSCAPS_TEXTURE)) return DDERR_INVALIDCAPS;
    const bool told = (desc.dwFlags & DDSD_MIPMAPCOUNT) != 0;
    if (told && (!desc.dwMipMapCount || desc.dwMipMapCount > MOST_LEVELS)) return DDERR_INVALIDPARAMS;
    shape->levels = 1;
    if (!(caps & DDSCAPS_COMPLEX)) return DD_OK;
    for (LONG size = std::max(shape->width, shape->height); size > 1; size /= 2) ++shape->levels;
    if (told) shape->levels = desc.dwMipMapCount;
    return DD_OK;
}

/* Hangs the smaller levels under `top`, one under the other. */
static bool add_levels(Surface *root, Surface *top, Surface::Shape shape, int version)
{
    shape.caps.dwCaps2 = (shape.caps.dwCaps2 & ~(DWORD)(DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_ALLFACES)) | DDSCAPS2_MIPMAPSUBLEVEL;
    for (Surface *above = top; shape.levels > 1;) {
        --shape.levels;
        shape.width = std::max(shape.width / 2, (LONG)1), shape.height = std::max(shape.height / 2, (LONG)1);
        Surface *level = new Surface(shape, version);
        root->adopt(level, above);
        if (!level->ready()) return false;
        above = level;
    }
    return true;
}

static bool add_buffers(Surface *front, Surface::Shape shape, DWORD count, int version)
{
    const DWORD of_front = DDSCAPS_FRONTBUFFER | DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE;
    Surface *above = front;
    for (DWORD i = 0; i < count; ++i) {
        shape.caps.dwCaps = (shape.caps.dwCaps & ~of_front & ~(DWORD)DDSCAPS_BACKBUFFER) | (i ? 0 : DDSCAPS_BACKBUFFER);
        Surface *buffer = new Surface(shape, version);
        front->adopt(buffer, above);
        if (!buffer->ready()) return false;
        above = buffer;
    }
    if (count) above->link(front); /* the chain is a ring */
    return true;
}

/* Memory: the program's own, one that DirectDraw manages, or whichever of the two kinds was asked for. */
static HRESULT choose_memory(const DDSURFACEDESC2 &desc, Surface::Shape *shape)
{
    DWORD &caps = shape->caps.dwCaps;
    if (shape->caps.dwCaps2 & ALL_MANAGED) {
        if (!(caps & DDSCAPS_TEXTURE) || caps & (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY)) return DDERR_INVALIDCAPS;
        caps |= DDSCAPS_SYSTEMMEMORY;
    }
    if (caps & DDSCAPS_SYSTEMMEMORY && caps & DDSCAPS_VIDEOMEMORY) return DDERR_INVALIDCAPS;
    if (!(caps & DDSCAPS_SYSTEMMEMORY)) caps |= DDSCAPS_VIDEOMEMORY | (caps & DDSCAPS_NONLOCALVIDMEM ? 0 : DDSCAPS_LOCALVIDMEM);
    if (!(desc.dwFlags & DDSD_LPSURFACE) || !(caps & DDSCAPS_SYSTEMMEMORY) || caps & DDSCAPS_COMPLEX || shape->caps.dwCaps2 & ALL_MANAGED) return DD_OK;
    if (!desc.lpSurface) return DDERR_INVALIDPARAMS;
    shape->memory = desc.lpSurface;
    if (desc.dwFlags & DDSD_PITCH && !shape->format.fourcc) {
        if (desc.lPitch < (shape->width * (LONG)shape->format.bits + 7) / 8) return DDERR_INVALIDPARAMS;
        shape->pitch = desc.lPitch;
    }
    return DD_OK;
}

/* A surface that is not shown yet, even when it is a primary one. */
HRESULT DirectDraw::make_surface(const DDSURFACEDESC2 &desc, int version, Surface **out)
{
    if (!(desc.dwFlags & DDSD_CAPS)) return DDERR_INVALIDPARAMS;
    if (!level_set_) return DDERR_NOCOOPERATIVELEVELSET;
    Surface::Shape shape = {display.width, display.height, format_of_depth(display.bits), desc.ddsCaps, 0, 0, NULL, 0};
    DWORD &caps = shape.caps.dwCaps;
    if (caps & DDSCAPS_OVERLAY) return DDERR_NOOVERLAYHW;
    if (caps & DDSCAPS_ALPHA) return DDERR_NOALPHAHW;
    const DWORD buffers = desc.dwFlags & DDSD_BACKBUFFERCOUNT ? desc.dwBackBufferCount : 0;
    if (buffers && !(caps & DDSCAPS_FLIP && caps & DDSCAPS_COMPLEX)) return DDERR_INVALIDCAPS;
    if (caps & DDSCAPS_FLIP && (!buffers || caps & (DDSCAPS_ZBUFFER | DDSCAPS_MIPMAP))) return DDERR_INVALIDCAPS;
    if (buffers > 8) return DDERR_OUTOFVIDEOMEMORY;
    if (buffers) caps |= DDSCAPS_FRONTBUFFER;

    const DWORD faces = shape.caps.dwCaps2 & DDSCAPS2_CUBEMAP_ALLFACES;
    const bool cube = (shape.caps.dwCaps2 & DDSCAPS2_CUBEMAP) != 0;
    if (caps & DDSCAPS_PRIMARYSURFACE) {
        if (display.primary && display.primary->owner() && display.primary->owner()->wanted()) return DDERR_PRIMARYSURFACEALREADYEXISTS;
        if (desc.dwFlags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT)) return DDERR_INVALIDPARAMS;
        if (caps & (DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER) || cube) return DDERR_INVALIDCAPS;
        if (buffers && !display.exclusive) return DDERR_NOEXCLUSIVEMODE;
        caps = (caps & ~(DWORD)DDSCAPS_SYSTEMMEMORY) | DDSCAPS_VISIBLE;
    } else {
        if (!(desc.dwFlags & DDSD_WIDTH) || !(desc.dwFlags & DDSD_HEIGHT)) return DDERR_INVALIDPARAMS;
        shape.width = (LONG)desc.dwWidth, shape.height = (LONG)desc.dwHeight;
        if (shape.width <= 0 || shape.height <= 0 || shape.width > 16384 || shape.height > 16384) return DDERR_INVALIDPARAMS;
        if (caps & DDSCAPS_ZBUFFER) {
            HRESULT result = depth_format(desc, &shape);
            if (result != DD_OK) return result;
        } else if (desc.dwFlags & DDSD_PIXELFORMAT) {
            if (!format_from(&desc.ddpfPixelFormat, &shape.format) || shape.format.flags & DDPF_ZBUFFER) return DDERR_INVALIDPIXELFORMAT;
            if (yuv_bits(shape.format.fourcc) && caps & (DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE)) return DDERR_INVALIDPIXELFORMAT; /* only for copies to what is shown */
        }
        if (cube && (!(caps & DDSCAPS_TEXTURE) || !(caps & DDSCAPS_COMPLEX))) return DDERR_INVALIDCAPS;
        if (cube && (!faces || shape.width != shape.height)) return DDERR_INVALIDPARAMS;
    }
    HRESULT result = count_levels(desc, &shape);
    if (result == DD_OK) result = choose_memory(desc, &shape);
    if (result != DD_OK) return result;

    /* The first face asked for is the surface the program gets, and the others hang on it. */
    Surface *made = NULL;
    bool whole = true;
    for (DWORD face = DDSCAPS2_CUBEMAP_POSITIVEX; face <= DDSCAPS2_CUBEMAP_NEGATIVEZ && whole; face <<= 1) {
        if (cube && !(faces & face)) continue;
        if (cube) shape.caps.dwCaps2 = (shape.caps.dwCaps2 & ~(DWORD)DDSCAPS2_CUBEMAP_ALLFACES) | face;
        Surface *side = new Surface(shape, version);
        if (made) made->adopt(side, made);
        else made = side;
        whole = side->ready() && add_levels(made, side, shape, version);
        if (!cube) break;
    }
    if (whole) whole = add_buffers(made, shape, buffers, version);
    if (!whole) {
        made->release();
        return DDERR_OUTOFMEMORY;
    }
    if (desc.dwFlags & DDSD_CKSRCBLT) made->set_color_key(DDCKEY_SRCBLT | DDCKEY_COLORSPACE, &desc.ddckCKSrcBlt);
    if (desc.dwFlags & DDSD_CKDESTBLT) made->set_color_key(DDCKEY_DESTBLT | DDCKEY_COLORSPACE, &desc.ddckCKDestBlt);
    *out = made;
    return DD_OK;
}

HRESULT DirectDraw::create_surface(const DDSURFACEDESC2 &desc, int version, Surface **surface)
{
    HRESULT result = make_surface(desc, version, surface);
    if (result != DD_OK) return result;
    (*surface)->belong_to(this);
    if (!(desc.ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE)) return DD_OK;
    display.primary = *surface;
    if (display.exclusive) display_open();
    return DD_OK;
}

HRESULT DirectDraw::duplicate_surface(const Surface *from, int version, Surface **surface)
{
    if (!from) return DDERR_INVALIDPARAMS;
    if (!from->ready()) return DDERR_SURFACELOST;
    *surface = from->duplicate(version);
    if (!*surface) return DDERR_CANTDUPLICATE;
    (*surface)->belong_to(this);
    return DD_OK;
}

HRESULT DirectDraw::enum_surfaces(DWORD flags, const DDSURFACEDESC2 *wanted, int version, const SurfaceListener &listener)
{
    const DWORD search = flags & (DDENUMSURFACES_CANBECREATED | DDENUMSURFACES_DOESEXIST), match = flags & ~search;
    if (match != DDENUMSURFACES_ALL && (!wanted || (match != DDENUMSURFACES_MATCH && match != DDENUMSURFACES_NOMATCH))) return DDERR_INVALIDPARAMS;
    DDSURFACEDESC2 desc;
    if (search == DDENUMSURFACES_CANBECREATED) { /* described without a surface: the one made to find out goes again */
        if (match != DDENUMSURFACES_MATCH) return DDERR_INVALIDPARAMS;
        Surface *trial = NULL;
        if (make_surface(*wanted, version, &trial) != DD_OK) return DD_OK;
        trial->describe(&desc, version);
        trial->release();
        listener(NULL, desc);
        return DD_OK;
    }
    if (search != DDENUMSURFACES_DOESEXIST) return DDERR_INVALIDPARAMS;
    const std::vector<Surface *> all = owned_surfaces; /* the callback may release surfaces, and make new ones */
    for (Surface *surface : all) {
        if (std::find(owned_surfaces.begin(), owned_surfaces.end(), surface) == owned_surfaces.end() || surface->owner() != this) continue;
        if (match != DDENUMSURFACES_ALL && surface->matches(*wanted, version) != (match == DDENUMSURFACES_MATCH)) continue;
        surface->describe(&desc, version);
        surface->add_ref(); /* the callback's to release */
        if (!listener(surface, desc)) break;
    }
    return DD_OK;
}

/* Gives the program an object, with Direct3D in front of it when that is there. */
template <class Interface> static HRESULT give(IUnknown *made, int version, Interface **out)
{
    void *object = made;
    HRESULT result = kit_ddraw_wrap ? kit_ddraw_wrap(&object, version) : DD_OK;
    if (FAILED(result)) made->Release();
    else *out = static_cast<Interface *>(object);
    return result;
}

static HRESULT make_draw(const GUID *guid, IUnknown *outer, DirectDraw **out)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    /* The two small values ask for the emulated or the hardware driver; there is one driver here. */
    if (guid && (ULONG_PTR)guid != DDCREATE_EMULATIONONLY && (ULONG_PTR)guid != DDCREATE_HARDWAREONLY)
        return DDERR_INVALIDDIRECTDRAWGUID;
    if (!display.width) display_reset();
    *out = new DirectDraw;
    return DD_OK;
}

HRESULT WINAPI DirectDrawCreate(GUID *guid, LPDIRECTDRAW *out, IUnknown *outer)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    DirectDraw *made;
    HRESULT result = make_draw(guid, outer, &made);
    return result == DD_OK ? give(made->view(1), 1, out) : result;
}

HRESULT WINAPI DirectDrawCreateEx(GUID *guid, LPVOID *out, REFIID iid, IUnknown *outer)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    if (!(iid == IID_IDirectDraw7)) return DDERR_INVALIDPARAMS;
    DirectDraw *made;
    HRESULT result = make_draw(guid, outer, &made);
    return result == DD_OK ? give(made->view(7), 7, out) : result;
}

HRESULT WINAPI DirectDrawCreateClipper(DWORD, LPDIRECTDRAWCLIPPER *out, IUnknown *outer)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    IDirectDrawClipper *made;
    HRESULT result = make_clipper(&made, outer);
    return result == DD_OK ? give(made, 0, out) : result;
}

/* One display: the primary one, which has no GUID and, for the newer calls, no monitor to name. */
HRESULT WINAPI DirectDrawEnumerateA(LPDDENUMCALLBACKA callback, LPVOID context)
{
    if (!callback) return DDERR_INVALIDPARAMS;
    char description[] = "Primary Display Driver", name[] = "display";
    callback(NULL, description, name, context);
    return DD_OK;
}

HRESULT WINAPI DirectDrawEnumerateExA(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD flags)
{
    if (!callback || flags & ~(DWORD)(DDENUM_ATTACHEDSECONDARYDEVICES | DDENUM_DETACHEDSECONDARYDEVICES | DDENUM_NONDISPLAYDEVICES)) return DDERR_INVALIDPARAMS;
    char description[] = "Primary Display Driver", name[] = "display";
    callback(NULL, description, name, context, NULL);
    return DD_OK;
}

HRESULT WINAPI DirectDrawEnumerateW(LPDDENUMCALLBACKW callback, LPVOID context)
{
    if (!callback) return DDERR_INVALIDPARAMS;
    WCHAR description[64], name[16];
    MultiByteToWideChar(CP_ACP, 0, "Primary Display Driver", -1, description, ARRAYSIZE(description));
    MultiByteToWideChar(CP_ACP, 0, "display", -1, name, ARRAYSIZE(name));
    callback(NULL, description, name, context);
    return DD_OK;
}

HRESULT WINAPI DirectDrawEnumerateExW(LPDDENUMCALLBACKEXW callback, LPVOID context, DWORD flags)
{
    if (!callback || flags & ~(DWORD)(DDENUM_ATTACHEDSECONDARYDEVICES | DDENUM_DETACHEDSECONDARYDEVICES | DDENUM_NONDISPLAYDEVICES)) return DDERR_INVALIDPARAMS;
    WCHAR description[64], name[16];
    MultiByteToWideChar(CP_ACP, 0, "Primary Display Driver", -1, description, ARRAYSIZE(description));
    MultiByteToWideChar(CP_ACP, 0, "display", -1, name, ARRAYSIZE(name));
    callback(NULL, description, name, context, NULL);
    return DD_OK;
}
