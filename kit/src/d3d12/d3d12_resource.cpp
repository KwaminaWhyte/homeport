// Resources and heaps: buffers and textures, their memory, and how textures are laid out in buffers.
#include "d3d12_objects.h"

#include <algorithm>

namespace kit12 {

// -- Backings, which are used again but never freed ---------------------------

// Never destroyed: the kit's threads may still come here while the program exits.
static std::mutex &backings_mutex = *new std::mutex;
static std::deque<Backing> &backings = *new std::deque<Backing>;
static std::vector<Backing *> &free_backings = *new std::vector<Backing *>;

static Backing *take_backing()
{
    std::lock_guard<std::mutex> lock(backings_mutex);
    if (free_backings.empty()) return &backings.emplace_back();
    Backing *backing = free_backings.back();
    free_backings.pop_back();
    return backing;
}

static void give_backing(Backing *backing)
{
    std::lock_guard<std::mutex> lock(backings_mutex);
    free_backings.push_back(backing);
}

static bool same_swizzle(const VkComponentMapping &a, const VkComponentMapping &b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

VkImageView Backing::view(Device *device, const ViewKey &key)
{
    std::lock_guard<std::mutex> lock(mutex);
    for (auto &made : views) {
        const ViewKey &k = made.first;
        if (k.format == key.format && k.type == key.type && k.aspect == key.aspect && k.mip == key.mip && k.mips == key.mips && k.layer == key.layer &&
            k.layers == key.layers && same_swizzle(k.swizzle, key.swizzle))
            return made.second;
    }
    VkImageViewCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image, info.viewType = key.type, info.format = key.format, info.components = key.swizzle;
    info.subresourceRange = {key.aspect, key.mip, key.mips, key.layer, key.layers};
    VkImageView made = VK_NULL_HANDLE;
    VkResult result = vkCreateImageView(device->vulkan, &info, nullptr, &made);
    if (result) return failed(result, "vkCreateImageView"), VK_NULL_HANDLE;
    views.push_back({key, made});
    return made;
}

VkBufferView Backing::texels(Device *device, VkFormat view_format, UINT64 offset, UINT64 size)
{
    std::lock_guard<std::mutex> lock(mutex);
    VkBufferView &made = texel_views[std::make_tuple(view_format, offset, size)];
    if (made) return made;
    VkBufferViewCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO};
    info.buffer = buffer, info.format = view_format, info.offset = offset, info.range = size;
    VkResult result = vkCreateBufferView(device->vulkan, &info, nullptr, &made);
    if (result) failed(result, "vkCreateBufferView");
    return made;
}

// -- Descriptions -------------------------------------------------------------

HRESULT complete_desc(const D3D12_RESOURCE_DESC &from, D3D12_RESOURCE_DESC *to)
{
    *to = from;
    if (!from.Width || !from.Height || !from.DepthOrArraySize || !from.SampleDesc.Count) return invalid("a resource with a size or sample count of zero");
    if (from.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER) {
        if (from.Height != 1 || from.DepthOrArraySize != 1 || from.MipLevels != 1 || from.Format != DXGI_FORMAT_UNKNOWN || from.SampleDesc.Count != 1 ||
            from.Layout != D3D12_TEXTURE_LAYOUT_ROW_MAJOR)
            return invalid("a buffer whose description is not one of a buffer");
        if (!to->Alignment) to->Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
        return S_OK;
    }
    if (from.Dimension < D3D12_RESOURCE_DIMENSION_TEXTURE1D || from.Dimension > D3D12_RESOURCE_DIMENSION_TEXTURE3D)
        return invalid("a resource of dimension %d", (int)from.Dimension);
    if (from.Layout != D3D12_TEXTURE_LAYOUT_UNKNOWN) return unsupported("a texture with a layout of the program's choice");
    const Format *format = format_of(from.Format);
    if (!format || from.Format == DXGI_FORMAT_UNKNOWN) return invalid("a texture with format %d", (int)from.Format);
    bool deep = from.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    UINT64 largest = std::max<UINT64>({from.Width, from.Height, deep ? from.DepthOrArraySize : 1u});
    UINT16 most = 1;
    while (largest >>= 1) ++most;
    if (!to->MipLevels) to->MipLevels = from.SampleDesc.Count > 1 ? 1 : most;
    if (to->MipLevels > most) return invalid("a texture with %u mip levels, more than its %u", to->MipLevels, most);
    if (!to->Alignment) to->Alignment = from.SampleDesc.Count > 1 ? D3D12_DEFAULT_MSAA_RESOURCE_PLACEMENT_ALIGNMENT : D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    if ((from.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) && (!format->depth || (from.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)))
        return invalid("a depth texture with format %d and flags %x", (int)from.Format, (unsigned)from.Flags);
    return S_OK;
}

VkFormat image_format_of(const D3D12_RESOURCE_DESC &desc)
{
    const Format *format = format_of(desc.Format);
    if (!format) return VK_FORMAT_UNDEFINED;
    return (desc.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) || !format->vulkan ? format->depth : format->vulkan;
}

static VkImageCreateInfo image_info(const D3D12_RESOURCE_DESC &desc)
{
    const Format *format = format_of(desc.Format);
    bool deep = desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D, is_target = desc.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    VkImageCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = deep ? VK_IMAGE_TYPE_3D : desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D ? VK_IMAGE_TYPE_2D : VK_IMAGE_TYPE_1D;
    info.format = image_format_of(desc);
    info.extent = {(uint32_t)desc.Width, desc.Height, deep ? desc.DepthOrArraySize : 1u};
    info.mipLevels = desc.MipLevels, info.arrayLayers = deep ? 1 : desc.DepthOrArraySize;
    info.samples = (VkSampleCountFlagBits)desc.SampleDesc.Count;
    info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (!(desc.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)) info.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (is_target) info.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (desc.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) info.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (desc.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS) info.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    if (format && format->kind == 't' && info.format == format->vulkan) info.flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    if (info.imageType == VK_IMAGE_TYPE_2D && desc.Width == desc.Height && info.arrayLayers >= 6 && desc.SampleDesc.Count == 1)
        info.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    if (deep && is_target) info.flags |= VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT;
    return info;
}

// -- Resources ----------------------------------------------------------------

HRESULT Resource::make_buffer(bool shared)
{
    VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = (backing->desc.Width + 15) & ~15ull;
    info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    VkResult result = vkCreateBuffer(device->vulkan, &info, nullptr, &backing->buffer);
    if (!result) result = device->give_memory(backing->buffer, VK_NULL_HANDLE, shared, &backing->memory, shared ? &backing->mapped : nullptr);
    if (result) return failed(result, "a buffer");
    backing->address = device->take_address(backing, backing->desc.Width);
    if (heap_flags & D3D12_HEAP_FLAG_CREATE_NOT_ZEROED) return S_OK;
    VkBuffer buffer = backing->buffer;
    if (shared) memset(backing->mapped, 0, (size_t)backing->desc.Width);
    else device->before_next(buffer, [buffer](VkCommandBuffer commands) { vkCmdFillBuffer(commands, buffer, 0, VK_WHOLE_SIZE, 0); });
    return S_OK;
}

HRESULT Resource::make_image()
{
    VkImageCreateInfo info = image_info(backing->desc);
    VkImageFormatProperties can;
    VkResult result = vkGetPhysicalDeviceImageFormatProperties(device->physical, info.format, info.imageType, info.tiling, info.usage, info.flags, &can);
    if (result || info.extent.width > can.maxExtent.width || info.extent.height > can.maxExtent.height || info.extent.depth > can.maxExtent.depth ||
        info.arrayLayers > can.maxArrayLayers || info.mipLevels > can.maxMipLevels || !(can.sampleCounts & info.samples))
        return invalid("this GPU has no texture of format %d, %ux%ux%u, with %u samples and flags %x", (int)backing->desc.Format, info.extent.width,
            info.extent.height, backing->desc.DepthOrArraySize, backing->desc.SampleDesc.Count, (unsigned)backing->desc.Flags);
    result = vkCreateImage(device->vulkan, &info, nullptr, &backing->image);
    if (!result) result = device->give_memory(VK_NULL_HANDLE, backing->image, false, &backing->memory, nullptr);
    if (result) return failed(result, "a texture");
    backing->image_format = info.format;
    backing->aspect = info.format == VK_FORMAT_D32_SFLOAT_S8_UINT ? VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT
        : info.format == VK_FORMAT_D32_SFLOAT || info.format == VK_FORMAT_D16_UNORM ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    prepare_image(device, backing->image, backing->aspect);
    if (!(heap_flags & D3D12_HEAP_FLAG_CREATE_NOT_ZEROED))
        zero_image(device, backing->image, info.format, backing->aspect, backing->format, info.extent, info.mipLevels, info.arrayLayers);
    return S_OK;
}

HRESULT Resource::create(Device *device, const D3D12_HEAP_PROPERTIES &heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC &from, Resource **out)
{
    D3D12_RESOURCE_DESC desc;
    HRESULT hr = complete_desc(from, &desc);
    if (FAILED(hr)) return hr;
    if (flags & (D3D12_HEAP_FLAG_SHARED | D3D12_HEAP_FLAG_SHARED_CROSS_ADAPTER)) return unsupported("a shared resource");
    bool shared;
    switch (heap.Type) {
    case D3D12_HEAP_TYPE_DEFAULT: shared = false; break;
    case D3D12_HEAP_TYPE_UPLOAD:
    case D3D12_HEAP_TYPE_READBACK: shared = true; break;
    case D3D12_HEAP_TYPE_CUSTOM:
        if (heap.CPUPageProperty == D3D12_CPU_PAGE_PROPERTY_UNKNOWN) return invalid("a custom heap without a CPU page property");
        shared = heap.CPUPageProperty != D3D12_CPU_PAGE_PROPERTY_NOT_AVAILABLE;
        break;
    default: return unsupported("a heap of a type other than default, upload, readback and custom");
    }
    bool is_buffer = desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER;
    if (shared && !is_buffer) return heap.Type == D3D12_HEAP_TYPE_CUSTOM ? unsupported("a texture that the CPU can map") : invalid("a texture in an upload or readback heap");
    Backing *backing = take_backing();
    backing->desc = desc, backing->format = format_of(desc.Format), backing->alive = true;
    Resource *made = new Resource(device, backing);
    made->heap = heap, made->heap_flags = flags;
    if (!made->heap.CreationNodeMask) made->heap.CreationNodeMask = made->heap.VisibleNodeMask = 1;
    hr = is_buffer ? made->make_buffer(shared) : made->make_image();
    if (FAILED(hr)) return made->Release(), hr;
    *out = made;
    return S_OK;
}

Resource::~Resource()
{
    Backing *gone = backing;
    ++gone->serial; // descriptors of it are empty from now on
    gone->alive = false;
    device->forget(gone->buffer ? (void *)gone->buffer : (void *)gone->image);
    if (gone->address) device->give_address(gone->address);
    device->retire([gone, on = device] {
        for (auto &view : gone->views) vkDestroyImageView(on->vulkan, view.second, nullptr);
        for (auto &view : gone->texel_views) vkDestroyBufferView(on->vulkan, view.second, nullptr);
        vkDestroyBuffer(on->vulkan, gone->buffer, nullptr);
        vkDestroyImage(on->vulkan, gone->image, nullptr);
        if (gone->memory) free_memory(on, gone->memory);
        gone->views.clear(), gone->texel_views.clear();
        gone->buffer = VK_NULL_HANDLE, gone->image = VK_NULL_HANDLE, gone->memory = VK_NULL_HANDLE;
        gone->image_format = VK_FORMAT_UNDEFINED, gone->aspect = 0, gone->address = 0, gone->mapped = nullptr;
        give_backing(gone);
    });
}

HRESULT Resource::Map(UINT subresource, const D3D12_RANGE *, void **data)
{
    if (data) *data = nullptr;
    if (subresource || !backing->mapped) return invalid("Map of a resource that the CPU cannot reach, or of subresource %u", subresource);
    if (data) *data = backing->mapped; // the memory is always mapped, and always the same for the CPU and the GPU
    return S_OK;
}
void Resource::Unmap(UINT, const D3D12_RANGE *) {}

HRESULT Resource::WriteToSubresource(UINT, const D3D12_BOX *, const void *, UINT, UINT) { return unsupported("ID3D12Resource::WriteToSubresource"); }
HRESULT Resource::ReadFromSubresource(void *, UINT, UINT, UINT, const D3D12_BOX *) { return unsupported("ID3D12Resource::ReadFromSubresource"); }

HRESULT Resource::GetHeapProperties(D3D12_HEAP_PROPERTIES *properties, D3D12_HEAP_FLAGS *flags)
{
    if (properties) *properties = heap;
    if (flags) *flags = heap_flags;
    return S_OK;
}

// -- What the program calls ---------------------------------------------------

HRESULT Device::placed(const D3D12_HEAP_PROPERTIES &heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES,
    const D3D12_CLEAR_VALUE *, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (!desc) return E_INVALIDARG;
    Resource *made = nullptr;
    HRESULT hr = Resource::create(this, heap, flags, *desc, &made);
    return FAILED(hr) ? hr : hand_over(made, iid, out);
}

HRESULT Device::CreateCommittedResource(const D3D12_HEAP_PROPERTIES *heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state,
    const D3D12_CLEAR_VALUE *clear, REFIID iid, void **out)
{
    return heap ? placed(*heap, flags, desc, state, clear, iid, out) : E_INVALIDARG;
}

HRESULT Device::CreateHeap(const D3D12_HEAP_DESC *desc, REFIID iid, void **out)
{
    if (!desc || !desc->SizeInBytes) return E_INVALIDARG;
    if (desc->Flags & (D3D12_HEAP_FLAG_SHARED | D3D12_HEAP_FLAG_SHARED_CROSS_ADAPTER)) return unsupported("a shared heap");
    D3D12_HEAP_DESC full = *desc;
    if (!full.Alignment) full.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    return hand_over(new Heap(this, full), iid, out);
}

// Each placed resource has memory of its own. A program cannot tell, as long as it follows the rule that a resource which
// becomes the active one of several in the same place is written before it is read. It only takes more memory.
HRESULT Device::CreatePlacedResource(ID3D12Heap *heap, UINT64 offset, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state,
    const D3D12_CLEAR_VALUE *clear, REFIID iid, void **out)
{
    if (!heap || !desc) return E_INVALIDARG;
    const D3D12_HEAP_DESC &in = static_cast<Heap *>(heap)->desc;
    D3D12_RESOURCE_ALLOCATION_INFO needs = GetResourceAllocationInfo(0, 1, desc);
    if (needs.SizeInBytes == UINT64_MAX) return E_INVALIDARG;
    if (offset % needs.Alignment || offset > in.SizeInBytes || needs.SizeInBytes > in.SizeInBytes - offset) return invalid("a placed resource that does not fit in its heap");
    return placed(in.Properties, in.Flags, desc, state, clear, iid, out);
}

HRESULT Device::CreateReservedResource(const D3D12_RESOURCE_DESC *, D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE *, REFIID, void **out)
{
    if (out) *out = nullptr;
    return unsupported("ID3D12Device::CreateReservedResource");
}

D3D12_RESOURCE_ALLOCATION_INFO Device::GetResourceAllocationInfo1(UINT, UINT count, const D3D12_RESOURCE_DESC *descs, D3D12_RESOURCE_ALLOCATION_INFO1 *each)
{
    D3D12_RESOURCE_ALLOCATION_INFO all = {0, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT};
    for (UINT i = 0; i < count; ++i) {
        D3D12_RESOURCE_DESC desc;
        if (FAILED(complete_desc(descs[i], &desc))) return {UINT64_MAX, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT}; // what Windows answers to a mistake
        UINT64 size = desc.Width, align = std::max<UINT64>(desc.Alignment, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT);
        if (desc.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER) {
            VkImageCreateInfo info = image_info(desc);
            VkDeviceImageMemoryRequirements question = {VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS};
            question.pCreateInfo = &info, question.planeAspect = VK_IMAGE_ASPECT_COLOR_BIT;
            VkMemoryRequirements2 needs = {VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2};
            vkGetDeviceImageMemoryRequirements(vulkan, &question, &needs);
            size = needs.memoryRequirements.size;
        }
        all.Alignment = std::max(all.Alignment, align);
        const UINT64 offset = (all.SizeInBytes + align - 1) / align * align;
        if (each) each[i] = {offset, align, (size + align - 1) / align * align};
        all.SizeInBytes = offset + size;
    }
    all.SizeInBytes = (all.SizeInBytes + all.Alignment - 1) / all.Alignment * all.Alignment;
    return all;
}

D3D12_HEAP_PROPERTIES Device::GetCustomHeapProperties(UINT, D3D12_HEAP_TYPE type)
{
    // The CPU and the GPU share all memory here, which Windows calls a cache coherent unified memory architecture.
    D3D12_CPU_PAGE_PROPERTY page = type == D3D12_HEAP_TYPE_DEFAULT ? D3D12_CPU_PAGE_PROPERTY_NOT_AVAILABLE : D3D12_CPU_PAGE_PROPERTY_WRITE_BACK;
    return {D3D12_HEAP_TYPE_CUSTOM, page, D3D12_MEMORY_POOL_L0, 1, 1};
}

void Device::GetCopyableFootprints(const D3D12_RESOURCE_DESC *from, UINT first, UINT count, UINT64 base, D3D12_PLACED_SUBRESOURCE_FOOTPRINT *layouts,
    UINT *rows, UINT64 *row_sizes, UINT64 *total)
{
    D3D12_RESOURCE_DESC desc;
    bool good = from && SUCCEEDED(complete_desc(*from, &desc));
    UINT64 at = base, end = base;
    for (UINT i = 0; i < count; ++i) {
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout = {UINT64_MAX, {DXGI_FORMAT_UNKNOWN, UINT_MAX, UINT_MAX, UINT_MAX, UINT_MAX}};
        UINT down = UINT_MAX;
        UINT64 across = UINT64_MAX;
        if (good) {
            bool is_buffer = desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER, deep = desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D;
            const Format *format = format_of(desc.Format);
            UINT layers = is_buffer || deep ? 1 : desc.DepthOrArraySize, mip = (first + i) % desc.MipLevels, plane = (first + i) / (desc.MipLevels * layers);
            if (format->depth == VK_FORMAT_D32_SFLOAT_S8_UINT) format = format_of(plane ? DXGI_FORMAT_R8_TYPELESS : DXGI_FORMAT_R32_TYPELESS);
            UINT block = format->block, width = is_buffer ? (UINT)desc.Width : mip_size(desc.Width, mip), height = mip_size(desc.Height, mip);
            width = (width + block - 1) / block * block, height = (height + block - 1) / block * block;
            across = (UINT64)(width / block) * format->bytes, down = height / block;
            UINT depth = deep ? mip_size(desc.DepthOrArraySize, mip) : 1;
            UINT pitch = (UINT)((across + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~(UINT64)(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1));
            at = (at - base + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1) / D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT * D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT + base;
            layout = {at, {format->name, width, height, depth, pitch}};
            at = end = at + (UINT64)pitch * (down * (UINT64)depth - 1) + across; // the last row has no padding
        }
        if (layouts) layouts[i] = layout;
        if (rows) rows[i] = down;
        if (row_sizes) row_sizes[i] = across;
    }
    if (total) *total = good ? end - base : UINT64_MAX;
}

void Device::GetResourceTiling(ID3D12Resource *, UINT *tiles, D3D12_PACKED_MIP_INFO *packed, D3D12_TILE_SHAPE *shape, UINT *count, UINT, D3D12_SUBRESOURCE_TILING *)
{
    unsupported("ID3D12Device::GetResourceTiling"); // there are no reserved resources to ask about
    if (tiles) *tiles = 0;
    if (packed) *packed = {};
    if (shape) *shape = {};
    if (count) *count = 0;
}

} // namespace kit12
