/* What else a surface keeps: memory of the program's own, private data, texture settings and the gamma ramp. */
#include "ddraw_kit.h"

/* A surface in system memory may show pixels that the program has already. */
HRESULT Surface::set_desc(const DDSURFACEDESC2 &desc)
{
    const DWORD known = DDSD_LPSURFACE | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    const DWORD asked = desc.dwFlags;
    if (asked & DDSD_CAPS) return DDERR_INVALIDCAPS;
    if (!asked || asked & ~known) return DDERR_INVALIDPARAMS;
    if (!(shape_.caps.dwCaps & DDSCAPS_SYSTEMMEMORY) || shape_.caps.dwCaps & DDSCAPS_PRIMARYSURFACE || managed() || root_ || !own_.empty())
        return DDERR_INVALIDSURFACETYPE;
    if (!(asked & DDSD_LPSURFACE) || !desc.lpSurface) return DDERR_INVALIDPARAMS;
    if (busy()) return DDERR_SURFACEBUSY;
    Shape next = shape_;
    if (asked & DDSD_PIXELFORMAT && !format_from(&desc.ddpfPixelFormat, &next.format)) return DDERR_INVALIDPIXELFORMAT;
    if (asked & DDSD_WIDTH) next.width = (LONG)desc.dwWidth;
    if (asked & DDSD_HEIGHT) next.height = (LONG)desc.dwHeight;
    if (next.width <= 0 || next.height <= 0 || next.width > 16384 || next.height > 16384) return DDERR_INVALIDPARAMS;
    /* Another width or pixel size needs a pitch to go with it. */
    if (!(asked & DDSD_PITCH) && (next.width != shape_.width || next.format.bits != shape_.format.bits)) return DDERR_INVALIDPARAMS;
    const Block block = block_of(next.format);
    const LONG row = (next.width + block.width - 1) / block.width * block.bytes, pitch = asked & DDSD_PITCH ? desc.lPitch : image_.pitch;
    if (!is_dxt(next.format) && (pitch < row || pitch & 3)) return DDERR_INVALIDPARAMS;
    next.memory = desc.lpSurface;
    memory_ = std::make_shared<Memory>(desc.lpSurface);
    shape_ = next;
    image_ = {memory_->at(), is_dxt(next.format) ? row : pitch, next.width, next.height, next.format.bits};
    touch();
    return DD_OK;
}

/* Another picture. Private data may be good for one picture only. 0 means that nothing is known about it, so it is skipped. */
HRESULT Surface::touch()
{
    if (!++changes_) ++changes_;
    return DD_OK;
}

HRESULT Surface::get_uniqueness(DWORD *value) const
{
    if (!value) return DDERR_INVALIDPARAMS;
    *value = changes_;
    return DD_OK;
}

static void let_go_of(const PrivateData &data)
{
    IUnknown *object;
    if (!(data.flags & DDSPD_IUNKNOWNPOINTER)) return;
    memcpy(&object, data.bytes.data(), sizeof object);
    if (object) object->Release();
}

HRESULT Surface::set_private(REFGUID tag, const void *data, DWORD bytes, DWORD flags)
{
    if (!data || !bytes || flags & ~(DWORD)(DDSPD_IUNKNOWNPOINTER | DDSPD_VOLATILE)) return DDERR_INVALIDPARAMS;
    PrivateData next = {{}, flags, changes_};
    if (flags & DDSPD_IUNKNOWNPOINTER) { /* the pointer itself is what is given */
        if (bytes != sizeof(IUnknown *)) return DDERR_INVALIDPARAMS;
        IUnknown *object = static_cast<IUnknown *>(const_cast<void *>(data));
        object->AddRef();
        next.bytes.resize(sizeof object);
        memcpy(next.bytes.data(), &object, sizeof object);
    } else {
        next.bytes.assign((const BYTE *)data, (const BYTE *)data + bytes);
    }
    free_private(tag);
    private_[tag] = next;
    return DD_OK;
}

HRESULT Surface::get_private(REFGUID tag, void *data, DWORD *bytes)
{
    if (!bytes) return DDERR_INVALIDPARAMS;
    auto found = private_.find(tag);
    if (found == private_.end()) return DDERR_NOTFOUND;
    const PrivateData &kept = found->second;
    if (kept.flags & DDSPD_VOLATILE && kept.changes != changes_) return DDERR_EXPIRED;
    const DWORD room = *bytes;
    *bytes = (DWORD)kept.bytes.size();
    if (room < *bytes) return DDERR_MOREDATA;
    if (!data) return DDERR_INVALIDPARAMS;
    memcpy(data, kept.bytes.data(), kept.bytes.size());
    return DD_OK;
}

HRESULT Surface::free_private(REFGUID tag)
{
    auto found = private_.find(tag);
    if (found == private_.end()) return DDERR_NOTFOUND;
    const PrivateData gone = found->second;
    private_.erase(found);
    let_go_of(gone);
    return DD_OK;
}

void Surface::free_all_private()
{
    while (!private_.empty()) free_private(GUID(private_.begin()->first));
}

/* Only for textures that DirectDraw moves in and out of video memory, and only for the whole of one. */
HRESULT Surface::set_managed(DWORD Managed::*which, DWORD value)
{
    if (!managed() || root_) return DDERR_INVALIDOBJECT;
    if (which == &Managed::lod && value >= (shape_.levels ? shape_.levels : 1)) return DDERR_INVALIDPARAMS;
    managed_.*which = value;
    return DD_OK;
}

HRESULT Surface::get_managed(DWORD Managed::*which, DWORD *value) const
{
    if (!value) return DDERR_INVALIDPARAMS;
    if (!managed() || root_) return DDERR_INVALIDOBJECT;
    *value = managed_.*which;
    return DD_OK;
}

HRESULT Surface::get_ramp(DDGAMMARAMP *ramp) const
{
    if (!ramp) return DDERR_INVALIDPARAMS;
    if (ramp_) {
        *ramp = *ramp_;
        return DD_OK;
    }
    for (DWORD i = 0; i < 256; ++i) ramp->red[i] = ramp->green[i] = ramp->blue[i] = (WORD)(i * 257);
    return DD_OK;
}

HRESULT Surface::set_ramp(const DDGAMMARAMP *ramp)
{
    if (!ramp) return DDERR_INVALIDPARAMS;
    bool plain = true;
    for (DWORD i = 0; i < 256; ++i) plain &= ramp->red[i] >> 8 == (int)i && ramp->green[i] >> 8 == (int)i && ramp->blue[i] >> 8 == (int)i;
    ramp_.reset(plain ? NULL : new DDGAMMARAMP(*ramp));
    if (display.primary == this) display_changed(whole());
    return DD_OK;
}

/* A level is matched by its size, so a chain with the largest levels left out can be loaded too. */
static Surface *level_of(Surface *surface, LONG width, LONG height)
{
    DDSCAPS2 sublevel = {};
    sublevel.dwCaps = DDSCAPS_MIPMAP;
    while (surface && (surface->image().width != width || surface->image().height != height)) surface = surface->find_attached(sublevel);
    return surface;
}

HRESULT Surface::load(Surface *from)
{
    if (!ready() || !from->ready()) return DDERR_SURFACELOST;
    if (from == this) return DD_OK;
    DDSCAPS2 sublevel = {};
    sublevel.dwCaps = DDSCAPS_MIPMAP;
    bool any = false;
    for (Surface *to = this; to; to = to->find_attached(sublevel)) {
        Surface *source = level_of(from, to->image_.width, to->image_.height);
        if (!source) continue;
        HRESULT result = to->blt(NULL, source, NULL, DDBLT_WAIT, NULL);
        if (result != DD_OK) return result;
        any = true;
    }
    if (!any) return DDERR_INVALIDPARAMS;
    for (int which : {0, 1}) {
        if (from->has_key_[which]) has_key_[which] = true, key_[which] = from->key_[which];
    }
    if (palette_ && from->palette_) palette_->SetEntries(0, 0, palette_->count(), from->palette_->colors);
    shape_.caps.dwCaps &= ~(DWORD)DDSCAPS_ALLOCONLOAD;
    return DD_OK;
}
