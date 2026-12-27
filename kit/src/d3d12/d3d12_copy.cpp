// Replaying command lists: copies, resolves and clears of what shaders write.
#include "d3d12_replay.h"

#include <algorithm>

namespace kit12 {

static bool gone() { return report("a command list was run after one of its resources was released"), true; }

static void transfer_barrier(VkCommandBuffer commands)
{
    VkMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    barrier.srcStageMask = barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
    VkDependencyInfo info = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    info.memoryBarrierCount = 1, info.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &info);
}

void Replay::before_copy()
{
    end_pass();
    flush_clears();
}

// Copies run in order in Direct3D, also without a barrier between them.
void Replay::after_copy() { transfer_barrier(commands); }

void Replay::copy_buffer(const Ref &to, UINT64 to_offset, const Ref &from, UINT64 from_offset, UINT64 size)
{
    Backing *target = to.live(), *source = from.live();
    if ((!target || !source) && gone()) return;
    before_copy();
    VkBufferCopy region = {from_offset, to_offset, size};
    vkCmdCopyBuffer(commands, source->buffer, target->buffer, 1, &region);
    after_copy();
}

namespace {
struct Subresource { UINT mip, layer; VkImageAspectFlags aspect; };
struct Extent { UINT width, height, depth; };
} // namespace

static Subresource part_of(const Backing &image, UINT index)
{
    UINT plane = index / (image.mips() * image.layers()), rest = index % (image.mips() * image.layers());
    VkImageAspectFlags aspect = image.aspect;
    if (aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)) aspect = plane ? VK_IMAGE_ASPECT_STENCIL_BIT : VK_IMAGE_ASPECT_DEPTH_BIT;
    return {rest % image.mips(), rest / image.mips(), aspect};
}

static Extent extent_of(const Backing &image, UINT mip)
{
    const D3D12_RESOURCE_DESC &desc = image.desc;
    return {mip_size(desc.Width, mip), mip_size(desc.Height, mip), desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D ? mip_size(desc.DepthOrArraySize, mip) : 1};
}

void Replay::copy_texture(const CopyPlace &to, UINT x, UINT y, UINT z, const CopyPlace &from, const D3D12_BOX *box)
{
    Backing *target = to.resource.live(), *source = from.resource.live();
    if ((!target || !source) && gone()) return;
    Extent all;
    if (from.is_buffer) all = {from.footprint.Footprint.Width, from.footprint.Footprint.Height, from.footprint.Footprint.Depth};
    else all = extent_of(*source, part_of(*source, from.subresource).mip);
    D3D12_BOX area = box ? *box : D3D12_BOX{0, 0, 0, all.width, all.height, all.depth};
    area.right = std::min(area.right, all.width), area.bottom = std::min(area.bottom, all.height), area.back = std::min(area.back, all.depth);
    if (area.left >= area.right || area.top >= area.bottom || area.front >= area.back) return; // an empty box copies nothing
    VkExtent3D extent = {area.right - area.left, area.bottom - area.top, area.back - area.front};

    // The last blocks of a small mip level reach over its edge, which Vulkan wants cut off.
    auto cut = [&](const Backing &image, UINT mip, UINT left, UINT top, UINT front) {
        Extent has = extent_of(image, mip);
        if (left >= has.width || top >= has.height || front >= has.depth) return false;
        extent = {std::min(extent.width, has.width - left), std::min(extent.height, has.height - top), std::min(extent.depth, has.depth - front)};
        return true;
    };
    auto outside = [] { report("CopyTextureRegion was asked to copy outside a texture"); };
    if (from.is_buffer != to.is_buffer) {
        const CopyPlace &buffer = from.is_buffer ? from : to, &picture = from.is_buffer ? to : from;
        Backing *bytes = from.is_buffer ? source : target, *image = from.is_buffer ? target : source;
        UINT bx = from.is_buffer ? area.left : x, by = from.is_buffer ? area.top : y, bz = from.is_buffer ? area.front : z;
        UINT ix = from.is_buffer ? x : area.left, iy = from.is_buffer ? y : area.top, iz = from.is_buffer ? z : area.front;
        Subresource part = part_of(*image, picture.subresource);
        if (!cut(*image, part.mip, ix, iy, iz)) return outside();
        const D3D12_SUBRESOURCE_FOOTPRINT &layout = buffer.footprint.Footprint;
        const Format *format = format_of(layout.Format);
        UINT rows = (layout.Height + format->block - 1) / format->block;
        VkBufferImageCopy region = {};
        region.bufferOffset = buffer.footprint.Offset + (UINT64)bz * rows * layout.RowPitch + (UINT64)(by / format->block) * layout.RowPitch + (UINT64)(bx / format->block) * format->bytes;
        region.bufferRowLength = layout.RowPitch / format->bytes * format->block, region.bufferImageHeight = rows * format->block;
        region.imageSubresource = {part.aspect, part.mip, part.layer, 1};
        region.imageOffset = {(int32_t)ix, (int32_t)iy, (int32_t)iz}, region.imageExtent = extent;
        UINT across = (extent.width + format->block - 1) / format->block, down = (extent.height + format->block - 1) / format->block;
        UINT64 end = region.bufferOffset + ((UINT64)(extent.depth - 1) * rows + down - 1) * layout.RowPitch + (UINT64)across * format->bytes;
        if (end > bytes->desc.Width) return report("CopyTextureRegion was asked to copy behind the end of a buffer");
        before_copy();
        if (from.is_buffer) vkCmdCopyBufferToImage(commands, bytes->buffer, image->image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
        else vkCmdCopyImageToBuffer(commands, image->image, VK_IMAGE_LAYOUT_GENERAL, bytes->buffer, 1, &region);
        return after_copy();
    }
    Subresource a = part_of(*source, from.subresource), b = part_of(*target, to.subresource);
    if (!cut(*source, a.mip, area.left, area.top, area.front)) return outside();
    if (source->format->block == target->format->block && !cut(*target, b.mip, x, y, z)) return outside();
    VkImageCopy region = {};
    region.srcSubresource = {a.aspect, a.mip, a.layer, 1}, region.dstSubresource = {b.aspect, b.mip, b.layer, 1};
    region.srcOffset = {(int32_t)area.left, (int32_t)area.top, (int32_t)area.front}, region.dstOffset = {(int32_t)x, (int32_t)y, (int32_t)z};
    region.extent = extent;
    before_copy();
    vkCmdCopyImage(commands, source->image, VK_IMAGE_LAYOUT_GENERAL, target->image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
    after_copy();
}

void Replay::copy_resource(const Ref &to, const Ref &from)
{
    Backing *target = to.live(), *source = from.live();
    if ((!target || !source) && gone()) return;
    if (source->is_buffer()) return copy_buffer(to, 0, from, 0, std::min(source->desc.Width, target->desc.Width));
    before_copy();
    std::vector<VkImageCopy> regions;
    for (UINT mip = 0; mip < source->mips(); ++mip) {
        Extent size = extent_of(*source, mip);
        VkImageCopy region = {};
        region.srcSubresource = region.dstSubresource = {source->aspect, mip, 0, source->layers()};
        region.extent = {size.width, size.height, size.depth};
        regions.push_back(region);
    }
    vkCmdCopyImage(commands, source->image, VK_IMAGE_LAYOUT_GENERAL, target->image, VK_IMAGE_LAYOUT_GENERAL, (uint32_t)regions.size(), regions.data());
    after_copy();
}

void Replay::resolve(const Ref &to, UINT to_subresource, const Ref &from, UINT from_subresource)
{
    Backing *target = to.live(), *source = from.live();
    if ((!target || !source) && gone()) return;
    before_copy();
    Subresource a = part_of(*source, from_subresource), b = part_of(*target, to_subresource);
    Extent size = extent_of(*source, a.mip);
    VkImageResolve region = {};
    region.srcSubresource = {a.aspect, a.mip, a.layer, 1}, region.dstSubresource = {b.aspect, b.mip, b.layer, 1};
    region.extent = {size.width, size.height, 1};
    vkCmdResolveImage(commands, source->image, VK_IMAGE_LAYOUT_GENERAL, target->image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
    after_copy();
}

void Replay::clear_written(const Descriptor &view, const uint32_t *values, bool is_float)
{
    if (!view.live() && gone()) return;
    before_copy();
    // CommandList has refused the values that would have to be packed first.
    if (view.backing->is_buffer()) {
        vkCmdFillBuffer(commands, view.backing->buffer, view.buffer.offset, view.buffer.size & ~3ull, values[0]);
    } else {
        VkClearColorValue colour;
        if (is_float) memcpy(colour.float32, values, sizeof colour.float32);
        else memcpy(colour.uint32, values, sizeof colour.uint32);
        VkImageSubresourceRange range = {view.image.aspect, view.image.mip, 1, view.image.layer, view.image.layers};
        vkCmdClearColorImage(commands, view.backing->image, VK_IMAGE_LAYOUT_GENERAL, &colour, 1, &range);
    }
    // Shaders may write the same resource next with only a barrier for unordered access between, which covers this too.
    after_copy();
}

} // namespace kit12
