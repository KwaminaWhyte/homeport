// The Direct3D 12 structures that hold pointers or sizes, for a 32-bit program (P = uint32_t) and for the kit (uint64_t).
// Every other one looks the same to both. tests/graphics/d3d12/layouts.cpp compares the kit's side with Microsoft's header.
#ifndef CONVERT_D3D12_LAYOUTS_H
#define CONVERT_D3D12_LAYOUTS_H

#include <cstdint>

namespace d3d12_layouts {

template <class P> struct Code { P data, size; };
template <class P> struct Range { P begin, end; };
template <class P> struct FeatureLevels { uint32_t count; P asked; uint32_t best; };
template <class P> struct DiscardRegion { uint32_t rect_count; P rects; uint32_t first, count; };
template <class P> struct PresentParameters { uint32_t rect_count; P rects, scroll_rect, scroll_offset; };

template <class P> struct Barrier {
    uint32_t type, flags;
    union {
        struct { P resource; uint32_t subresource, before, after; } transition;
        struct { P before, after; } aliasing;
        P resource; // unordered access
    };
};

template <class P> struct CopyLocation {
    P resource;
    uint32_t type;
    union {
        struct { uint64_t offset; uint32_t format, width, height, depth, pitch; } footprint;
        uint32_t subresource;
    };
};

template <class P> struct InputElement { P name; uint32_t index, format, slot, offset, kind, step; };

template <class P> struct GraphicsPipeline {
    P root;
    Code<P> vertex, pixel, domain, hull, geometry;
    struct { P entries; uint32_t entry_count; P strides; uint32_t stride_count, raster_stream; } stream_output;
    uint32_t blend[82], sample_mask, rasterizer[11], depth_stencil[13];
    struct { P elements; uint32_t count; } input;
    uint32_t strip_cut, topology, target_count, target_formats[8], depth_format, samples, quality, node_mask;
    Code<P> cached;
    uint32_t flags;
};

template <class P> struct ViewInstancing { uint32_t count; P places; uint32_t flags; };

template <class P> struct ComputePipeline {
    P root;
    Code<P> compute;
    uint32_t node_mask;
    Code<P> cached;
    uint32_t flags;
};

template <class P> struct RootParameter { // the same in every version
    uint32_t type;
    union {
        struct { uint32_t range_count; P ranges; } table;
        uint32_t values[3];
    };
    uint32_t visibility;
};
template <class P> struct RootSignature { uint32_t parameter_count; P parameters; uint32_t sampler_count; P samplers; uint32_t flags; };
template <class P> struct VersionedRootSignature { uint32_t version; RootSignature<P> desc; };

static_assert(sizeof(Barrier<uint32_t>) == 24 && sizeof(CopyLocation<uint32_t>) == 40 && sizeof(InputElement<uint32_t>) == 28);
static_assert(sizeof(GraphicsPipeline<uint32_t>) == 572 && sizeof(ComputePipeline<uint32_t>) == 28);
static_assert(sizeof(RootParameter<uint32_t>) == 20 && sizeof(RootSignature<uint32_t>) == 20 && sizeof(FeatureLevels<uint32_t>) == 12);

} // namespace d3d12_layouts
#endif
