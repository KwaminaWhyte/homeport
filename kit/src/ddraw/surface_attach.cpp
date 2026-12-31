/* Surfaces that hang on others: back buffers, mip levels, the faces of a cube, and depth buffers. */
#include "ddraw_kit.h"

#include <algorithm>

Surface *Surface::duplicate(int version) const
{
    const DWORD never = DDSCAPS_PRIMARYSURFACE | DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE | DDSCAPS_ZBUFFER;
    if (shape_.caps.dwCaps & never || root_ || !own_.empty()) return NULL;
    Shape shape = shape_;
    shape.memory = image_.pixels, shape.pitch = image_.pitch;
    Surface *made = new Surface(shape, version);
    made->shape_.memory = shape_.memory, made->shape_.pitch = shape_.pitch;
    made->memory_ = memory_, made->image_ = image_;
    for (int i = 0; i < 2; ++i) made->has_key_[i] = has_key_[i], made->key_[i] = key_[i];
    return made;
}

void Surface::adopt(Surface *own, Surface *parent)
{
    own->root_ = this;
    own->references_ = 0;
    own_.push_back(own);
    parent->link(own);
}

/* The program hangs a depth buffer on what it draws to. Before version 4 it may also build a flipping chain or a mip chain. */
HRESULT Surface::attach(Surface *surface, int version)
{
    if (!surface) return DDERR_INVALIDPARAMS;
    if (surface == this || surface->root_ || attached_to_ == surface) return DDERR_CANNOTATTACHSURFACE;
    if (surface->attached_to_) return DDERR_SURFACEALREADYATTACHED;
    DWORD own = shape_.caps.dwCaps, its = surface->shape_.caps.dwCaps;
    if (its & DDSCAPS_ZBUFFER) {
        if (own & DDSCAPS_ZBUFFER) return DDERR_CANNOTATTACHSURFACE;
        for (size_t i = 0; i < attached_.size(); ++i) { /* a new one takes the place of the last */
            if (!(attached_[i].surface->shape_.caps.dwCaps & DDSCAPS_ZBUFFER)) continue;
            drop_attached(i);
            break;
        }
    } else if (version >= 4) {
        return DDERR_CANNOTATTACHSURFACE;
    } else if (!same_format(shape_.format, surface->shape_.format)) {
        return DDERR_CANNOTATTACHSURFACE;
    } else if (own & its & DDSCAPS_MIPMAP) {
        if (surface->shape_.width != std::max(shape_.width / 2, (LONG)1) || surface->shape_.height != std::max(shape_.height / 2, (LONG)1))
            return DDERR_CANNOTATTACHSURFACE;
    } else {
        const DWORD never = DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER | DDSCAPS_PRIMARYSURFACE;
        if (its & never || own & (DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER)) return DDERR_CANNOTATTACHSURFACE;
        if (surface->shape_.width != shape_.width || surface->shape_.height != shape_.height) return DDERR_CANNOTATTACHSURFACE;
        if (!(own & DDSCAPS_BACKBUFFER)) shape_.caps.dwCaps |= DDSCAPS_FRONTBUFFER;
        shape_.caps.dwCaps |= DDSCAPS_FLIP;
        surface->shape_.caps.dwCaps |= DDSCAPS_FLIP | DDSCAPS_BACKBUFFER;
    }
    surface->add_ref();
    surface->attached_to_ = this;
    attached_.push_back({surface, true});
    return DD_OK;
}

void Surface::drop_attached(size_t at)
{
    Attached gone = attached_[at];
    attached_.erase(attached_.begin() + (ptrdiff_t)at);
    if (!gone.counted) return;
    const DWORD chain = DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER | DDSCAPS_BACKBUFFER;
    if (gone.surface->shape_.caps.dwCaps & DDSCAPS_FLIP) {
        gone.surface->shape_.caps.dwCaps &= ~chain;
        if (!attached_to_) shape_.caps.dwCaps &= ~chain;
    }
    gone.surface->attached_to_ = NULL;
    gone.surface->release();
}

void Surface::forget(const Surface *gone)
{
    attached_.erase(std::remove_if(attached_.begin(), attached_.end(), [=](const Attached &one) { return one.surface == gone; }), attached_.end());
}

HRESULT Surface::detach(DWORD flags, Surface *surface)
{
    if (flags) return DDERR_INVALIDPARAMS;
    for (size_t i = attached_.size(); i-- > 0;) {
        if (surface && attached_[i].surface != surface) continue;
        if (attached_[i].counted) drop_attached(i);
        else if (surface) return DDERR_CANNOTDETACHSURFACE; /* made together, so they stay together */
        if (surface) return DD_OK;
    }
    return surface ? DDERR_SURFACENOTATTACHED : DD_OK;
}

HRESULT Surface::enum_attached(int version, const SurfaceListener &listener)
{
    const std::vector<Attached> all = attached_; /* the callback may detach them */
    for (const Attached &attached : all) {
        DDSURFACEDESC2 desc;
        attached.surface->describe(&desc, version);
        attached.surface->add_ref();
        if (!listener(attached.surface, desc)) break;
    }
    return DD_OK;
}

Surface *Surface::find_attached(const DDSCAPS2 &wanted) const
{
    for (const Attached &attached : attached_) {
        const DDSCAPS2 &have = attached.surface->shape_.caps;
        if ((have.dwCaps & wanted.dwCaps) == wanted.dwCaps && (have.dwCaps2 & wanted.dwCaps2) == wanted.dwCaps2) return attached.surface;
    }
    return NULL;
}

/* The buffers behind this one, in the order they will be shown. */
std::vector<Surface *> Surface::flip_chain() const
{
    std::vector<Surface *> chain;
    for (const Surface *at = this; at;) {
        Surface *next = NULL;
        for (const Attached &attached : at->attached_) {
            if (attached.surface->shape_.caps.dwCaps & DDSCAPS_FLIP) {
                next = attached.surface;
                break;
            }
        }
        if (!next || next == this || std::find(chain.begin(), chain.end(), next) != chain.end()) break;
        chain.push_back(next);
        at = next;
    }
    return chain;
}

HRESULT Surface::flip(const Surface *target)
{
    if (!ready()) return DDERR_SURFACELOST;
    const std::vector<Surface *> back = shape_.caps.dwCaps & DDSCAPS_FRONTBUFFER ? flip_chain() : std::vector<Surface *>();
    if (back.empty()) return DDERR_NOTFLIPPABLE;
    if (display.primary == this && !display.exclusive) return DDERR_NOEXCLUSIVEMODE;
    size_t chosen = 0;
    while (target && chosen < back.size() && back[chosen] != target) ++chosen;
    if (chosen == back.size()) return DDERR_INVALIDPARAMS;
    if (busy()) return DDERR_SURFACEBUSY;
    for (const Surface *buffer : back) {
        if (buffer->busy()) return DDERR_SURFACEBUSY;
    }
    auto swap = [](Surface *a, Surface *b) {
        a->memory_.swap(b->memory_);
        std::swap(a->image_, b->image_);
    };
    if (target) {
        swap(this, back[chosen]);
    } else {
        Surface *before = this;
        for (Surface *buffer : back) {
            swap(before, buffer);
            before = buffer;
        }
    }
    touch();
    for (Surface *buffer : back) buffer->touch();
    if (display.primary != this) return DD_OK;
    /* The new picture appears at the next frame, and drawing waits for that. Games keep time by it. */
    display_wait_frame();
    kit_display_changed(true);
    return DD_OK;
}
