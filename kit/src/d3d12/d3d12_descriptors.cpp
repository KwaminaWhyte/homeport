// Descriptor heaps and views. A descriptor here holds a finished Vulkan view, which belongs to the resource, so that
// descriptors can be copied and written over at any time.
#include "d3d12_objects.h"

#include <algorithm>

namespace kit12 {

HRESULT Device::CreateDescriptorHeap(const D3D12_DESCRIPTOR_HEAP_DESC *desc, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (!desc || !desc->NumDescriptors || desc->Type < 0 || desc->Type >= D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES) return E_INVALIDARG;
    if ((desc->Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE) && desc->Type >= D3D12_DESCRIPTOR_HEAP_TYPE_RTV)
        return invalid("a heap of render targets or depth buffers that shaders can see");
    DescriptorHeap *heap = new DescriptorHeap(this, *desc);
    heap->first = take_slots(heap, desc->NumDescriptors);
    if (!heap->first) return heap->Release(), E_OUTOFMEMORY;
    return hand_over(heap, iid, out);
}

UINT Device::GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE) { return DESCRIPTOR_STEP; }

// Where to write, or null with a message.
static Descriptor *place(Device *device, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = device->descriptor(handle.ptr);
    if (to) *to = {};
    else report("a view was made at %llx, where there is no descriptor heap", (unsigned long long)handle.ptr);
    return to;
}

static Descriptor start(Seen seen, Backing *backing)
{
    Descriptor made = {};
    made.seen = seen, made.backing = backing, made.serial = backing->serial;
    return made;
}

static Backing *backing_of(ID3D12Resource *resource) { return resource ? static_cast<Resource *>(resource)->backing : nullptr; }

// The part of an image that a view shows, and its Vulkan view.
static bool image_view(Device *device, Descriptor *to, const Format *format, VkImageViewType type, UINT mip, UINT mips, UINT layer, UINT layers, bool target,
    UINT mapping, char plane)
{
    Backing *backing = to->backing;
    bool deep = backing->desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    UINT all_layers = deep && target ? mip_size(backing->desc.DepthOrArraySize, mip) : backing->layers();
    if (!format || mip >= backing->mips() || layer >= all_layers) return report("a view of mip %u and layer %u, which the texture lacks", mip, layer), false;
    mips = std::min(mips, backing->mips() - mip), layers = std::min(layers, all_layers - layer);
    bool has_depth = backing->aspect & VK_IMAGE_ASPECT_DEPTH_BIT;
    VkImageAspectFlags aspect = has_depth ? (target ? backing->aspect : format->aspect & backing->aspect) : backing->aspect;
    if (plane) aspect = plane == 1 ? VK_IMAGE_ASPECT_STENCIL_BIT & backing->aspect : aspect;
    if (!has_depth && !format->vulkan) return report("a view with format %d of a texture without depth", (int)format->name), false;
    if (!aspect) return report("a view with format %d of a depth texture", (int)format->name), false;
    VkComponentMapping swizzle = {};
    if (!target) {
        const VkComponentSwizzle own[4] = {format->swizzle.r, format->swizzle.g, format->swizzle.b, format->swizzle.a};
        VkComponentSwizzle parts[4];
        for (UINT i = 0; i < 4; ++i) {
            UINT from = D3D12_DECODE_SHADER_4_COMPONENT_MAPPING(i, mapping);
            parts[i] = from == D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_0 ? VK_COMPONENT_SWIZZLE_ZERO
                : from == D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1 ? VK_COMPONENT_SWIZZLE_ONE
                : from > 3 ? VK_COMPONENT_SWIZZLE_ZERO
                : own[from] == VK_COMPONENT_SWIZZLE_IDENTITY ? (from == i ? VK_COMPONENT_SWIZZLE_IDENTITY : (VkComponentSwizzle)(VK_COMPONENT_SWIZZLE_R + from))
                : own[from];
        }
        swizzle = {parts[0], parts[1], parts[2], parts[3]};
    }
    to->format = has_depth ? backing->image_format : format->vulkan;
    to->type = type, to->kind = format->kind, to->multisampled = backing->desc.SampleDesc.Count > 1;
    to->image = {mip, layer, layers, aspect};
    to->view = backing->view(device, {to->format, type, aspect, mip, mips, layer, layers, swizzle});
    return to->view != VK_NULL_HANDLE;
}

// A range of a buffer in elements of step bytes, cut to the buffer's end.
static bool buffer_range(Descriptor *to, UINT64 first, UINT64 count, UINT step)
{
    UINT64 size = to->backing->desc.Width, offset = first * step;
    if (!step || offset >= size) return report("a view that starts behind the end of its buffer"), false;
    to->buffer.offset = offset, to->buffer.size = std::min(count * step, size - offset);
    return true;
}

static bool texel_view(Device *device, Descriptor *to, const Format *format)
{
    if (!format || !format->vulkan || format->block != 1) return report("a buffer view with format %d", format ? (int)format->name : -1), false;
    if (to->buffer.offset % device->limits.minTexelBufferOffsetAlignment)
        return unsupported("a typed buffer view that does not start at a multiple of 16 bytes"), false;
    to->buffer.size = to->buffer.size / format->bytes * format->bytes;
    to->format = format->vulkan, to->kind = format->kind;
    to->texels = to->backing->texels(device, format->vulkan, to->buffer.offset, to->buffer.size);
    return to->texels != VK_NULL_HANDLE;
}

void Device::CreateConstantBufferView(const D3D12_CONSTANT_BUFFER_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    if (!to || !desc || !desc->BufferLocation) return;
    UINT64 offset = 0;
    Backing *backing = at_address(desc->BufferLocation, &offset);
    if (!backing) return report("a constant buffer view of address %llx, where there is no buffer", (unsigned long long)desc->BufferLocation);
    Descriptor made = start(Seen::constants, backing);
    if (buffer_range(&made, offset, desc->SizeInBytes, 1)) *to = made;
}

void Device::CreateShaderResourceView(ID3D12Resource *resource, const D3D12_SHADER_RESOURCE_VIEW_DESC *given, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    Backing *backing = backing_of(resource);
    if (!to || !backing) return; // a view of nothing is allowed, and reads zeros
    const D3D12_RESOURCE_DESC &r = backing->desc;
    D3D12_SHADER_RESOURCE_VIEW_DESC desc = {};
    if (given) {
        desc = *given;
    } else {
        // The whole resource, in its own format.
        bool ms = r.SampleDesc.Count > 1, array = r.DepthOrArraySize > 1;
        desc.Format = r.Format, desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        if (r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D, desc.Texture3D.MipLevels = UINT_MAX;
        else if (r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE1D && !array) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1D, desc.Texture1D.MipLevels = UINT_MAX;
        else if (r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE1D) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1DARRAY, desc.Texture1DArray = {0, UINT_MAX, 0, UINT_MAX, 0};
        else if (r.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D) return report("a shader resource view of a buffer without a description");
        else if (ms && !array) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMS;
        else if (ms) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY, desc.Texture2DMSArray = {0, UINT_MAX};
        else if (!array) desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D, desc.Texture2D.MipLevels = UINT_MAX;
        else desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY, desc.Texture2DArray = {0, UINT_MAX, 0, UINT_MAX, 0, 0};
    }
    const Format *format = format_of(desc.Format ? desc.Format : r.Format);
    if (desc.ViewDimension == D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE) return (void)unsupported("ray tracing");
    if ((desc.ViewDimension == D3D12_SRV_DIMENSION_BUFFER) != backing->is_buffer()) return report("a shader resource view of dimension %d of another kind of resource", (int)desc.ViewDimension);
    if (backing->is_buffer()) {
        const D3D12_BUFFER_SRV &b = desc.Buffer;
        bool raw = b.Flags & D3D12_BUFFER_SRV_FLAG_RAW;
        Descriptor made = start(raw || b.StructureByteStride ? Seen::raw_buffer : Seen::typed_buffer, backing);
        UINT step = raw ? 4 : b.StructureByteStride ? b.StructureByteStride : format ? format->bytes : 0;
        if (buffer_range(&made, b.FirstElement, b.NumElements, step) && (made.seen == Seen::raw_buffer || texel_view(this, &made, format))) *to = made;
        return;
    }
    Descriptor made = start(Seen::image, backing);
    VkImageViewType type;
    UINT mip = 0, mips = 1, layer = 0, layers = 1, plane = 0;
    float clamp = 0;
    switch (desc.ViewDimension) {
    case D3D12_SRV_DIMENSION_TEXTURE1D: type = VK_IMAGE_VIEW_TYPE_1D, mip = desc.Texture1D.MostDetailedMip, mips = desc.Texture1D.MipLevels, clamp = desc.Texture1D.ResourceMinLODClamp; break;
    case D3D12_SRV_DIMENSION_TEXTURE1DARRAY:
        type = VK_IMAGE_VIEW_TYPE_1D_ARRAY, mip = desc.Texture1DArray.MostDetailedMip, mips = desc.Texture1DArray.MipLevels, clamp = desc.Texture1DArray.ResourceMinLODClamp;
        layer = desc.Texture1DArray.FirstArraySlice, layers = desc.Texture1DArray.ArraySize;
        break;
    case D3D12_SRV_DIMENSION_TEXTURE2D:
        type = VK_IMAGE_VIEW_TYPE_2D, mip = desc.Texture2D.MostDetailedMip, mips = desc.Texture2D.MipLevels, plane = desc.Texture2D.PlaneSlice, clamp = desc.Texture2D.ResourceMinLODClamp;
        break;
    case D3D12_SRV_DIMENSION_TEXTURE2DARRAY:
        type = VK_IMAGE_VIEW_TYPE_2D_ARRAY, mip = desc.Texture2DArray.MostDetailedMip, mips = desc.Texture2DArray.MipLevels, clamp = desc.Texture2DArray.ResourceMinLODClamp;
        layer = desc.Texture2DArray.FirstArraySlice, layers = desc.Texture2DArray.ArraySize, plane = desc.Texture2DArray.PlaneSlice;
        break;
    case D3D12_SRV_DIMENSION_TEXTURE2DMS: type = VK_IMAGE_VIEW_TYPE_2D; break;
    case D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY: type = VK_IMAGE_VIEW_TYPE_2D_ARRAY, layer = desc.Texture2DMSArray.FirstArraySlice, layers = desc.Texture2DMSArray.ArraySize; break;
    case D3D12_SRV_DIMENSION_TEXTURE3D: type = VK_IMAGE_VIEW_TYPE_3D, mip = desc.Texture3D.MostDetailedMip, mips = desc.Texture3D.MipLevels, clamp = desc.Texture3D.ResourceMinLODClamp; break;
    case D3D12_SRV_DIMENSION_TEXTURECUBE:
        type = VK_IMAGE_VIEW_TYPE_CUBE, mip = desc.TextureCube.MostDetailedMip, mips = desc.TextureCube.MipLevels, layers = 6, clamp = desc.TextureCube.ResourceMinLODClamp;
        break;
    case D3D12_SRV_DIMENSION_TEXTURECUBEARRAY:
        type = VK_IMAGE_VIEW_TYPE_CUBE_ARRAY, mip = desc.TextureCubeArray.MostDetailedMip, mips = desc.TextureCubeArray.MipLevels, clamp = desc.TextureCubeArray.ResourceMinLODClamp;
        layer = desc.TextureCubeArray.First2DArrayFace, layers = desc.TextureCubeArray.NumCubes * 6;
        break;
    default: return report("a shader resource view of dimension %d", (int)desc.ViewDimension);
    }
    if (clamp > 0) unsupported("a shader resource view that clamps the mip level");
    if (image_view(this, &made, format, type, mip, mips, layer, layers, false, desc.Shader4ComponentMapping, (char)plane)) *to = made;
}

void Device::CreateUnorderedAccessView(ID3D12Resource *resource, ID3D12Resource *counter, const D3D12_UNORDERED_ACCESS_VIEW_DESC *given, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    Backing *backing = backing_of(resource);
    if (!to || !backing) return;
    const D3D12_RESOURCE_DESC &r = backing->desc;
    if (!(r.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)) return report("an unordered access view of a resource that does not allow it");
    D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {};
    if (given) {
        desc = *given;
    } else {
        bool array = r.DepthOrArraySize > 1;
        desc.Format = r.Format;
        if (r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D) desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D, desc.Texture3D.WSize = UINT_MAX;
        else if (r.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER) return report("an unordered access view of a buffer without a description");
        else if (r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE1D) desc.ViewDimension = array ? D3D12_UAV_DIMENSION_TEXTURE1DARRAY : D3D12_UAV_DIMENSION_TEXTURE1D;
        else desc.ViewDimension = array ? D3D12_UAV_DIMENSION_TEXTURE2DARRAY : D3D12_UAV_DIMENSION_TEXTURE2D;
        if (desc.ViewDimension == D3D12_UAV_DIMENSION_TEXTURE1DARRAY) desc.Texture1DArray.ArraySize = UINT_MAX;
        if (desc.ViewDimension == D3D12_UAV_DIMENSION_TEXTURE2DARRAY) desc.Texture2DArray.ArraySize = UINT_MAX;
    }
    const Format *format = format_of(desc.Format ? desc.Format : r.Format);
    if ((desc.ViewDimension == D3D12_UAV_DIMENSION_BUFFER) != backing->is_buffer()) return report("an unordered access view of dimension %d of another kind of resource", (int)desc.ViewDimension);
    if (backing->is_buffer()) {
        const D3D12_BUFFER_UAV &b = desc.Buffer;
        bool raw = b.Flags & D3D12_BUFFER_UAV_FLAG_RAW;
        Descriptor made = start(raw || b.StructureByteStride ? Seen::raw_buffer : Seen::typed_buffer, backing);
        made.written = true;
        UINT step = raw ? 4 : b.StructureByteStride ? b.StructureByteStride : format ? format->bytes : 0;
        if (counter) made.counter = backing_of(counter), made.counter_serial = made.counter->serial, made.buffer.counter_offset = b.CounterOffsetInBytes;
        if (buffer_range(&made, b.FirstElement, b.NumElements, step) && (made.seen == Seen::raw_buffer || texel_view(this, &made, format))) *to = made;
        return;
    }
    Descriptor made = start(Seen::image, backing);
    made.written = true;
    VkImageViewType type;
    UINT mip = 0, layer = 0, layers = 1;
    switch (desc.ViewDimension) {
    case D3D12_UAV_DIMENSION_TEXTURE1D: type = VK_IMAGE_VIEW_TYPE_1D, mip = desc.Texture1D.MipSlice; break;
    case D3D12_UAV_DIMENSION_TEXTURE1DARRAY:
        type = VK_IMAGE_VIEW_TYPE_1D_ARRAY, mip = desc.Texture1DArray.MipSlice, layer = desc.Texture1DArray.FirstArraySlice, layers = desc.Texture1DArray.ArraySize;
        break;
    case D3D12_UAV_DIMENSION_TEXTURE2D: type = VK_IMAGE_VIEW_TYPE_2D, mip = desc.Texture2D.MipSlice; break;
    case D3D12_UAV_DIMENSION_TEXTURE2DARRAY:
        type = VK_IMAGE_VIEW_TYPE_2D_ARRAY, mip = desc.Texture2DArray.MipSlice, layer = desc.Texture2DArray.FirstArraySlice, layers = desc.Texture2DArray.ArraySize;
        break;
    case D3D12_UAV_DIMENSION_TEXTURE3D:
        type = VK_IMAGE_VIEW_TYPE_3D, mip = desc.Texture3D.MipSlice;
        if (desc.Texture3D.FirstWSlice || (desc.Texture3D.WSize != UINT_MAX && desc.Texture3D.WSize < mip_size(r.DepthOrArraySize, mip)))
            return (void)unsupported("an unordered access view of a part of a 3D texture's depth");
        break;
    default: return (void)unsupported("a multisampled unordered access view");
    }
    if (image_view(this, &made, format, type, mip, 1, layer, layers, false, D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, 0)) *to = made;
}

void Device::CreateRenderTargetView(ID3D12Resource *resource, const D3D12_RENDER_TARGET_VIEW_DESC *given, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    Backing *backing = backing_of(resource);
    if (!to || !backing) return;
    const D3D12_RESOURCE_DESC &r = backing->desc;
    if (!(r.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) || backing->is_buffer()) return report("a render target view of a resource that does not allow it");
    UINT mip = 0, layer = 0, layers = given ? 1 : UINT_MAX;
    if (given) {
        switch (given->ViewDimension) {
        case D3D12_RTV_DIMENSION_TEXTURE1D: mip = given->Texture1D.MipSlice; break;
        case D3D12_RTV_DIMENSION_TEXTURE1DARRAY: mip = given->Texture1DArray.MipSlice, layer = given->Texture1DArray.FirstArraySlice, layers = given->Texture1DArray.ArraySize; break;
        case D3D12_RTV_DIMENSION_TEXTURE2D: mip = given->Texture2D.MipSlice; break;
        case D3D12_RTV_DIMENSION_TEXTURE2DARRAY: mip = given->Texture2DArray.MipSlice, layer = given->Texture2DArray.FirstArraySlice, layers = given->Texture2DArray.ArraySize; break;
        case D3D12_RTV_DIMENSION_TEXTURE2DMS: break;
        case D3D12_RTV_DIMENSION_TEXTURE2DMSARRAY: layer = given->Texture2DMSArray.FirstArraySlice, layers = given->Texture2DMSArray.ArraySize; break;
        case D3D12_RTV_DIMENSION_TEXTURE3D: mip = given->Texture3D.MipSlice, layer = given->Texture3D.FirstWSlice, layers = given->Texture3D.WSize; break;
        default: return report("a render target view of dimension %d", (int)given->ViewDimension);
        }
    }
    Descriptor made = start(Seen::target, backing);
    made.written = true;
    const Format *format = format_of(given && given->Format ? given->Format : r.Format);
    if (format && format->name == DXGI_FORMAT_A8_UNORM) return (void)unsupported("a render target with format A8_UNORM"); // it is kept in red
    VkImageViewType type = r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE1D ? VK_IMAGE_VIEW_TYPE_1D_ARRAY : VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    if (image_view(this, &made, format, type, mip, 1, layer, layers, true, 0, 0)) *to = made;
}

void Device::CreateDepthStencilView(ID3D12Resource *resource, const D3D12_DEPTH_STENCIL_VIEW_DESC *given, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    Backing *backing = backing_of(resource);
    if (!to || !backing) return;
    const D3D12_RESOURCE_DESC &r = backing->desc;
    if (!(r.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)) return report("a depth stencil view of a resource that does not allow it");
    UINT mip = 0, layer = 0, layers = given ? 1 : UINT_MAX;
    if (given) {
        switch (given->ViewDimension) {
        case D3D12_DSV_DIMENSION_TEXTURE1D: mip = given->Texture1D.MipSlice; break;
        case D3D12_DSV_DIMENSION_TEXTURE1DARRAY: mip = given->Texture1DArray.MipSlice, layer = given->Texture1DArray.FirstArraySlice, layers = given->Texture1DArray.ArraySize; break;
        case D3D12_DSV_DIMENSION_TEXTURE2D: mip = given->Texture2D.MipSlice; break;
        case D3D12_DSV_DIMENSION_TEXTURE2DARRAY: mip = given->Texture2DArray.MipSlice, layer = given->Texture2DArray.FirstArraySlice, layers = given->Texture2DArray.ArraySize; break;
        case D3D12_DSV_DIMENSION_TEXTURE2DMS: break;
        case D3D12_DSV_DIMENSION_TEXTURE2DMSARRAY: layer = given->Texture2DMSArray.FirstArraySlice, layers = given->Texture2DMSArray.ArraySize; break;
        default: return report("a depth stencil view of dimension %d", (int)given->ViewDimension);
        }
    }
    Descriptor made = start(Seen::depth, backing);
    made.written = true, made.depth_flags = given ? (uint8_t)given->Flags : 0;
    const Format *format = format_of(given && given->Format ? given->Format : r.Format);
    VkImageViewType type = r.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE1D ? VK_IMAGE_VIEW_TYPE_1D_ARRAY : VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    if (image_view(this, &made, format, type, mip, 1, layer, layers, true, 0, 0)) *to = made;
}

void Device::CreateSampler(const D3D12_SAMPLER_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    Descriptor *to = place(this, handle);
    if (!to || !desc) return;
    to->sampler = sampler(sampler_info(*desc));
    if (to->sampler) to->seen = Seen::sampler;
}

void Device::CopyDescriptors(UINT to_ranges, const D3D12_CPU_DESCRIPTOR_HANDLE *to, const UINT *to_sizes, UINT from_ranges, const D3D12_CPU_DESCRIPTOR_HANDLE *from,
    const UINT *from_sizes, D3D12_DESCRIPTOR_HEAP_TYPE)
{
    // Both sides are lists of ranges, which need not match each other. Without sizes every range has one descriptor.
    UINT to_range = 0, to_at = 0, from_range = 0, from_at = 0;
    for (;;) {
        while (to_range < to_ranges && to_at == (to_sizes ? to_sizes[to_range] : 1)) ++to_range, to_at = 0;
        while (from_range < from_ranges && from_at == (from_sizes ? from_sizes[from_range] : 1)) ++from_range, from_at = 0;
        if (to_range == to_ranges || from_range == from_ranges) return;
        Descriptor *target = descriptor(to[to_range].ptr + (UINT64)to_at * DESCRIPTOR_STEP);
        const Descriptor *source = descriptor(from[from_range].ptr + (UINT64)from_at * DESCRIPTOR_STEP);
        if (!target || !source) return report("CopyDescriptors got a handle outside every descriptor heap");
        *target = *source;
        ++to_at, ++from_at;
    }
}

void Device::CopyDescriptorsSimple(UINT count, D3D12_CPU_DESCRIPTOR_HANDLE to, D3D12_CPU_DESCRIPTOR_HANDLE from, D3D12_DESCRIPTOR_HEAP_TYPE type)
{
    CopyDescriptors(1, &to, &count, 1, &from, &count, type);
}

} // namespace kit12
