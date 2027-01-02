// Replaying command lists: state, render passes, descriptor sets, draws and dispatches.
//
// All images stay in the general layout, and a program's resource barriers become barriers for all memory. Apple's GPUs
// gain nothing from layouts, and Direct3D's rules say where barriers have to be.
#include "d3d12_replay.h"

#include <algorithm>

namespace kit12 {

void Replay::finish()
{
    end_pass();
    flush_clears();
    if (!active.empty()) report("a command list ended with a query that had begun");
    flush_queries();
}

// -- State --------------------------------------------------------------------

void Replay::clear_state(Pipeline *to)
{
    end_pass();
    pipeline = nullptr;
    arguments[0] = arguments[1] = {};
    targets = {};
    for (Descriptor &colour : colours) colour = {};
    depth = {};
    topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    viewport_count = 0;
    for (VkViewport &viewport : viewports) viewport = {};
    for (VkRect2D &scissor : scissors) scissor = {};
    std::fill(blend_factor, blend_factor + 4, 1.f);
    stencil = 0, indices = {};
    for (D3D12_VERTEX_BUFFER_VIEW &view : vertices) view = {};
    state_dirty = indices_dirty = vertices_dirty = true;
    set_pipeline(to);
}

void Replay::set_pipeline(Pipeline *to)
{
    if (to == pipeline) return;
    pipeline = to;
    if (!to) return;
    RootArguments &a = arguments[to->compute];
    for (bool &dirty : a.dirty) dirty = true;
    a.constants_dirty = true;
    if (!to->compute) vertices_dirty = true;
}

void Replay::set_root(bool compute, RootSignature *to)
{
    if (arguments[compute].root == to) return; // what is set stays then
    arguments[compute] = {};
    arguments[compute].root = to;
}

void Replay::set_root_value(bool compute, UINT parameter, UINT64 value, bool is_table)
{
    RootArguments &a = arguments[compute];
    a.values[parameter] = value;
    if (is_table) a.dirty[TABLE_SET] = a.dirty[SAMPLER_SET] = true;
    else a.dirty[ROOT_SET] = true;
}

void Replay::set_constants(bool compute, UINT parameter, UINT first, UINT count, const uint32_t *from)
{
    RootArguments &a = arguments[compute];
    if (!a.root || parameter >= a.root->layout.parameters.size()) return report("root constants were set without a root signature that has them");
    const RootParameter &p = a.root->layout.parameters[parameter];
    if (p.type != D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS || first > p.words || count > p.words - first || p.first_word + p.words > MOST_ROOT_WORDS)
        return report("root constants %u to %u do not fit root parameter %u", first, first + count, parameter);
    memcpy(a.constants + p.first_word + first, from, count * sizeof *from);
    a.constants_dirty = true;
}

void Replay::set_viewports(UINT count, const D3D12_VIEWPORT *from)
{
    // Direct3D's y goes up in clip space, and Vulkan's goes down: a negative height turns it over.
    for (UINT i = 0; i < MOST_VIEWPORTS; ++i)
        viewports[i] = i < count ? VkViewport{from[i].TopLeftX, from[i].TopLeftY + from[i].Height, from[i].Width, -from[i].Height, from[i].MinDepth, from[i].MaxDepth}
                                 : VkViewport{};
    viewport_count = count, state_dirty = true;
}

void Replay::set_scissors(UINT count, const D3D12_RECT *from)
{
    for (UINT i = 0; i < MOST_VIEWPORTS; ++i) {
        scissors[i] = {};
        if (i >= count) continue;
        LONG left = std::max<LONG>(from[i].left, 0), top = std::max<LONG>(from[i].top, 0);
        if (from[i].right > left && from[i].bottom > top)
            scissors[i] = {{(int32_t)left, (int32_t)top}, {(uint32_t)(from[i].right - left), (uint32_t)(from[i].bottom - top)}};
    }
    state_dirty = true;
}

void Replay::set_vertex_buffers(UINT first, UINT count, const D3D12_VERTEX_BUFFER_VIEW *from)
{
    for (UINT i = 0; i < count; ++i) vertices[first + i] = from ? from[i] : D3D12_VERTEX_BUFFER_VIEW{};
    vertices_dirty = true;
}

void Replay::set_targets(UINT count, const Descriptor *new_colours, const Descriptor *new_depth)
{
    auto same = [](const Descriptor &a, const Descriptor &b) { return a.backing == b.backing && a.serial == b.serial && a.view == b.view; };
    bool changed = count != targets.count || !same(depth, new_depth ? *new_depth : Descriptor{});
    for (UINT i = 0; i < count && !changed; ++i) changed = !same(colours[i], new_colours[i]);
    if (!changed) return;
    end_pass();
    same_targets = false;
    targets = {};
    targets.count = count;
    for (UINT i = 0; i < MOST_TARGETS; ++i) {
        colours[i] = i < count && new_colours[i].seen == Seen::target && new_colours[i].live() ? new_colours[i] : Descriptor{};
        targets.colours[i] = colours[i].format;
    }
    depth = new_depth && new_depth->seen == Seen::depth && new_depth->live() ? *new_depth : Descriptor{};
    targets.depth = depth.format;
}

// -- Passes -------------------------------------------------------------------

static VkExtent2D size_of(const Descriptor &view)
{
    const D3D12_RESOURCE_DESC &desc = view.backing->desc;
    return {mip_size(desc.Width, view.image.mip), mip_size(desc.Height, view.image.mip)};
}

static VkRenderingAttachmentInfo attachment_of(const Descriptor &view)
{
    VkRenderingAttachmentInfo info = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    info.imageView = view.view, info.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    info.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, info.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    return info;
}

static void attachment_barrier(VkCommandBuffer commands)
{
    VkMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    barrier.srcStageMask = barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
        VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = barrier.srcAccessMask | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
    VkDependencyInfo info = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    info.memoryBarrierCount = 1, info.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &info);
}

// A pass on one view alone: to clear all of it, or rectangles of it.
void Replay::render(const Descriptor &view, const Clear *cleared, UINT rect_count, const VkClearRect *rects, const VkClearAttachment *attachment)
{
    attachment_barrier(commands);
    VkRenderingAttachmentInfo colour = attachment_of(view), stencil_part = colour;
    if (cleared) {
        colour.clearValue = stencil_part.clearValue = cleared->value;
        if (cleared->aspect & (VK_IMAGE_ASPECT_COLOR_BIT | VK_IMAGE_ASPECT_DEPTH_BIT)) colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        if (cleared->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) stencil_part.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    }
    VkRenderingInfo info = {VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea.extent = size_of(view), info.layerCount = view.image.layers;
    if (view.seen == Seen::depth) {
        info.pDepthAttachment = &colour;
        if (view.image.aspect & VK_IMAGE_ASPECT_STENCIL_BIT) info.pStencilAttachment = &stencil_part;
    } else {
        info.colorAttachmentCount = 1, info.pColorAttachments = &colour;
    }
    ++device->counts.passes, ++device->counts.clears;
    vkCmdBeginRendering(commands, &info);
    if (rect_count) vkCmdClearAttachments(commands, 1, attachment, rect_count, rects);
    vkCmdEndRendering(commands);
}

void Replay::flush_clears()
{
    for (const Clear &one : clears) render(one.view, &one, 0, nullptr, nullptr);
    clears.clear();
}

void Replay::clear(const Descriptor &view, VkImageAspectFlags aspect, const VkClearValue &value, UINT rect_count, const D3D12_RECT *rects)
{
    if (!view.live()) return report("a view of a resource that is gone was cleared");
    aspect &= view.image.aspect;
    if (!aspect) return;
    end_pass();
    if (!rect_count) {
        // The next pass may do it at no cost. Until then only one view of an image can wait.
        auto other = [&](const Clear &one) { return one.view.backing == view.backing && one.view.view != view.view; };
        if (std::any_of(clears.begin(), clears.end(), other)) flush_clears();
        for (Clear &one : clears) {
            if (one.view.view != view.view) continue;
            if (aspect & VK_IMAGE_ASPECT_COLOR_BIT) one.value.color = value.color;
            if (aspect & VK_IMAGE_ASPECT_DEPTH_BIT) one.value.depthStencil.depth = value.depthStencil.depth;
            if (aspect & VK_IMAGE_ASPECT_STENCIL_BIT) one.value.depthStencil.stencil = value.depthStencil.stencil;
            one.aspect |= aspect;
            return;
        }
        clears.push_back({view, aspect, value});
        return;
    }
    flush_clears();
    VkExtent2D size = size_of(view);
    std::vector<VkClearRect> parts;
    for (UINT i = 0; i < rect_count; ++i) {
        LONG left = std::max<LONG>(rects[i].left, 0), top = std::max<LONG>(rects[i].top, 0);
        LONG right = std::min<LONG>(rects[i].right, (LONG)size.width), bottom = std::min<LONG>(rects[i].bottom, (LONG)size.height);
        if (right > left && bottom > top)
            parts.push_back({{{(int32_t)left, (int32_t)top}, {(uint32_t)(right - left), (uint32_t)(bottom - top)}}, 0, view.image.layers});
    }
    if (parts.empty()) return;
    VkClearAttachment attachment = {aspect, 0, value};
    render(view, nullptr, (UINT)parts.size(), parts.data(), &attachment);
}

bool Replay::begin_pass()
{
    if (in_pass) return true;
    ++device->counts.passes;
    if (same_targets && clears.empty()) ++device->counts.again;
    same_targets = true;
    // Clears of the views that are bound now are done by the pass itself, and the others before it.
    std::vector<Clear> now;
    auto is_bound = [&](const Clear &one) {
        if (depth.view && one.view.view == depth.view) return true;
        for (UINT i = 0; i < targets.count; ++i)
            if (colours[i].view && one.view.view == colours[i].view) return true;
        return false;
    };
    auto split = std::stable_partition(clears.begin(), clears.end(), [&](const Clear &one) { return !is_bound(one); });
    now.assign(split, clears.end());
    clears.erase(split, clears.end());
    flush_clears();
    auto cleared = [&](const Descriptor &view, VkImageAspectFlags aspect, VkRenderingAttachmentInfo *info) {
        for (const Clear &one : now)
            if (one.view.view == view.view && (one.aspect & aspect)) info->loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, info->clearValue = one.value;
    };

    VkRenderingInfo info = {VK_STRUCTURE_TYPE_RENDERING_INFO};
    VkRenderingAttachmentInfo colour_infos[MOST_TARGETS], depth_info, stencil_info;
    VkExtent2D area = {UINT32_MAX, UINT32_MAX};
    uint32_t layers = UINT32_MAX;
    auto fit = [&](const Descriptor &view) {
        VkExtent2D size = size_of(view);
        area = {std::min(area.width, size.width), std::min(area.height, size.height)};
        layers = std::min(layers, view.image.layers);
    };
    for (UINT i = 0; i < targets.count; ++i) {
        colour_infos[i] = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        if (!colours[i].view) continue;
        colour_infos[i] = attachment_of(colours[i]);
        cleared(colours[i], VK_IMAGE_ASPECT_COLOR_BIT, &colour_infos[i]);
        fit(colours[i]);
    }
    info.colorAttachmentCount = targets.count, info.pColorAttachments = colour_infos;
    if (depth.view) {
        depth_info = stencil_info = attachment_of(depth);
        cleared(depth, VK_IMAGE_ASPECT_DEPTH_BIT, &depth_info), cleared(depth, VK_IMAGE_ASPECT_STENCIL_BIT, &stencil_info);
        info.pDepthAttachment = &depth_info;
        if (depth.image.aspect & VK_IMAGE_ASPECT_STENCIL_BIT) info.pStencilAttachment = &stencil_info;
        fit(depth);
    }
    if (layers == UINT32_MAX) { // no targets: the pixel shader writes elsewhere
        area = {std::min(device->limits.maxFramebufferWidth, 16384u), std::min(device->limits.maxFramebufferHeight, 16384u)};
        layers = 1;
    }
    info.renderArea.extent = area, info.layerCount = layers;
    attachment_barrier(commands);
    vkCmdBeginRendering(commands, &info);
    return in_pass = true;
}

void Replay::end_pass()
{
    end_part();
    if (in_pass) vkCmdEndRendering(commands);
    in_pass = false;
}

void Replay::barrier()
{
    end_pass();
    flush_clears();
    ++device->counts.barriers;
    full_barrier(commands);
}

// -- Descriptor sets ----------------------------------------------------------

void Replay::write_set(const RootArguments &a, uint32_t number, VkPipelineBindPoint point)
{
    VkDescriptorSet set = take_set(device, submission, pipeline->sets[number]);
    if (!set) return;
    // The writes point into these, so they must not move while they grow.
    std::deque<std::vector<VkDescriptorBufferInfo>> buffers;
    std::deque<std::vector<VkDescriptorImageInfo>> images;
    std::deque<std::vector<VkBufferView>> texels;
    std::vector<VkWriteDescriptorSet> writes;
    const Nothing &nothing = device->nothing;
    for (const Binding &binding : pipeline->bindings) {
        if (binding.set != number) continue;
        VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = set, write.dstBinding = binding.number, write.descriptorType = binding.type, write.descriptorCount = (uint32_t)binding.sources.size();
        auto each = [&](auto fill) {
            for (const Source &source : binding.sources) {
                const Descriptor *d = nullptr;
                if (source.what == Source::table && a.values[source.parameter]) d = device->descriptor(a.values[source.parameter] + (UINT64)source.offset * DESCRIPTOR_STEP);
                if (d && d->seen != Seen::sampler && !d->live()) d = nullptr;
                fill(source, d);
            }
        };
        switch (binding.type) {
        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
        case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER: {
            bool constants = binding.type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            UINT64 most = constants ? 0x10000 : UINT64_MAX;
            std::vector<VkDescriptorBufferInfo> &all = buffers.emplace_back();
            each([&](const Source &source, const Descriptor *d) {
                VkDescriptorBufferInfo info = {nothing.buffer, 0, VK_WHOLE_SIZE};
                UINT64 offset = 0;
                if (source.what == Source::root) {
                    Backing *backing = a.values[source.parameter] ? device->at_address(a.values[source.parameter], &offset) : nullptr;
                    if (backing) info = {backing->buffer, offset, std::min(most, backing->desc.Width - offset)};
                } else if (binding.counter) {
                    Backing *counter = d ? d->live_counter() : nullptr;
                    if (counter) info = {counter->buffer, d->buffer.counter_offset, 4};
                } else if (d && d->seen == (constants ? Seen::constants : Seen::raw_buffer)) {
                    info = {d->backing->buffer, d->buffer.offset, std::min(most, d->buffer.size)};
                }
                all.push_back(info);
            });
            write.pBufferInfo = all.data();
            break;
        }
        case VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER:
        case VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER: {
            std::vector<VkBufferView> &all = texels.emplace_back();
            each([&](const Source &, const Descriptor *d) { all.push_back(d && d->seen == Seen::typed_buffer ? d->texels : nothing.texels); });
            write.pTexelBufferView = all.data();
            break;
        }
        case VK_DESCRIPTOR_TYPE_SAMPLER: {
            std::vector<VkDescriptorImageInfo> &all = images.emplace_back();
            bool all_fixed = true;
            each([&](const Source &source, const Descriptor *d) {
                all_fixed = all_fixed && source.what == Source::fixed;
                all.push_back({source.what == Source::fixed ? source.sampler : d && d->seen == Seen::sampler ? d->sampler : nothing.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED});
            });
            if (all_fixed) continue; // they are part of the layout
            write.pImageInfo = all.data();
            break;
        }
        default: {
            std::vector<VkDescriptorImageInfo> &all = images.emplace_back();
            auto stand_in = nothing.pictures.find({binding.view, binding.multisampled});
            each([&](const Source &, const Descriptor *d) {
                bool fits = d && d->seen == Seen::image && d->type == binding.view && d->multisampled == binding.multisampled;
                if (d && !fits) report("a shader reads a texture through a view of another kind (%d instead of %d)", (int)d->type, (int)binding.view);
                all.push_back({VK_NULL_HANDLE, fits ? d->view : stand_in->second.view, VK_IMAGE_LAYOUT_GENERAL});
            });
            write.pImageInfo = all.data();
        }
        }
        writes.push_back(write);
    }
    vkUpdateDescriptorSets(device->vulkan, (uint32_t)writes.size(), writes.data(), 0, nullptr);
    vkCmdBindDescriptorSets(commands, point, pipeline->layout, number, 1, &set, 0, nullptr);
}

void Replay::bind_sets(RootArguments *a, VkPipelineBindPoint point)
{
    for (uint32_t set = 0; set < SET_COUNT; ++set) {
        if (a->dirty[set] && pipeline->set_used[set]) write_set(*a, set, point);
        a->dirty[set] = false;
    }
    if (a->constants_dirty && pipeline->root_words) {
        vkCmdPushConstants(commands, pipeline->layout, VK_SHADER_STAGE_ALL, 0, std::min(pipeline->root_words, MOST_ROOT_WORDS) * 4, a->constants);
        arguments[a == &arguments[0]].constants_dirty = true; // graphics and compute share the place for them
    }
    a->constants_dirty = false;
}

// -- Draws and dispatches -----------------------------------------------------

static bool vulkan_topology(D3D12_PRIMITIVE_TOPOLOGY from, VkPrimitiveTopology *to, D3D12_PRIMITIVE_TOPOLOGY_TYPE *kind)
{
    switch (from) {
    case D3D_PRIMITIVE_TOPOLOGY_POINTLIST: *to = VK_PRIMITIVE_TOPOLOGY_POINT_LIST, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT; return true;
    case D3D_PRIMITIVE_TOPOLOGY_LINELIST: *to = VK_PRIMITIVE_TOPOLOGY_LINE_LIST, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; return true;
    case D3D_PRIMITIVE_TOPOLOGY_LINESTRIP: *to = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; return true;
    case D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST: *to = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; return true;
    case D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP: *to = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; return true;
    case D3D_PRIMITIVE_TOPOLOGY_UNDEFINED: return false;
    default: *to = VK_PRIMITIVE_TOPOLOGY_PATCH_LIST, *kind = D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH; return true; // CommandList::IASetPrimitiveTopology has refused the others
    }
}

void Replay::set_dynamic_state()
{
    if (!state_dirty) return;
    state_dirty = false;
    VkPrimitiveTopology wanted;
    D3D12_PRIMITIVE_TOPOLOGY_TYPE kind;
    if (vulkan_topology(topology, &wanted, &kind)) vkCmdSetPrimitiveTopology(commands, wanted);
    UINT count = std::max(viewport_count, 1u);
    VkViewport views[MOST_VIEWPORTS];
    VkRect2D rects[MOST_VIEWPORTS];
    for (UINT i = 0; i < count; ++i) {
        views[i] = viewports[i], rects[i] = scissors[i];
        if (views[i].width > 0 && views[i].height != 0) continue;
        views[i] = {0, 1, 1, -1, 0, 1}, rects[i] = {}; // nothing is drawn through an empty viewport
    }
    vkCmdSetViewportWithCount(commands, count, views);
    vkCmdSetScissorWithCount(commands, count, rects);
    vkCmdSetBlendConstants(commands, blend_factor);
    vkCmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, stencil & 0xff);
}

void Replay::bind_vertex_buffers()
{
    if (!vertices_dirty) return;
    vertices_dirty = false;
    for (UINT slot = 0; slot < MOST_VERTEX_BUFFERS; ++slot) {
        if (!(pipeline->vertex_slots >> slot & 1)) continue;
        const D3D12_VERTEX_BUFFER_VIEW &view = vertices[slot];
        UINT64 offset = 0;
        Backing *backing = view.BufferLocation && view.SizeInBytes ? device->at_address(view.BufferLocation, &offset) : nullptr;
        VkBuffer buffer = backing ? backing->buffer : device->nothing.buffer;
        VkDeviceSize start = backing ? offset : 0, stride = backing ? view.StrideInBytes : 0;
        VkDeviceSize size = backing ? std::min<UINT64>(view.SizeInBytes, backing->desc.Width - offset) : VK_WHOLE_SIZE;
        vkCmdBindVertexBuffers2(commands, slot, 1, &buffer, &start, &size, &stride);
    }
}

bool Replay::ready_to_draw()
{
    if (!pipeline || pipeline->compute) return report("a draw without a graphics pipeline state"), false;
    VkPrimitiveTopology wanted;
    D3D12_PRIMITIVE_TOPOLOGY_TYPE kind;
    if (!vulkan_topology(topology, &wanted, &kind)) return report("a draw without a primitive topology"), false;
    const UINT corners = kind == D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH ? topology - D3D_PRIMITIVE_TOPOLOGY_1_CONTROL_POINT_PATCHLIST + 1 : 0;
    if (kind != pipeline->topology || corners != pipeline->patch_corners) return report("a draw with primitive topology %d, for which its pipeline state is not made", (int)topology), false;
    VkPipeline wanted_pipeline = pipeline->for_targets(targets);
    if (!wanted_pipeline) return false;
    begin_pass();
    if (bound[0] != wanted_pipeline) vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, wanted_pipeline), bound[0] = wanted_pipeline;
    set_dynamic_state();
    bind_vertex_buffers();
    bind_sets(&arguments[0], VK_PIPELINE_BIND_POINT_GRAPHICS);
    begin_part();
    return true;
}

void Replay::draw(UINT count, UINT instances, UINT first_vertex, UINT first_instance)
{
    if (count && instances && ready_to_draw()) ++device->counts.draws, vkCmdDraw(commands, count, instances, first_vertex, first_instance);
}

void Replay::draw_indexed(UINT count, UINT instances, UINT first_index, INT base_vertex, UINT first_instance)
{
    if (!count || !instances || !ready_to_draw() || !ready_with_indices()) return;
    UINT has = indices.SizeInBytes / (indices.Format == DXGI_FORMAT_R32_UINT ? 4 : 2);
    if (first_index >= has) return;
    ++device->counts.draws;
    vkCmdDrawIndexed(commands, std::min(count, has - first_index), instances, first_index, base_vertex, first_instance); // what is behind the end reads as nothing
}

bool Replay::ready_with_indices()
{
    if (indices_dirty) {
        indices_dirty = false;
        UINT64 offset = 0;
        Backing *backing = indices.BufferLocation ? device->at_address(indices.BufferLocation, &offset) : nullptr;
        indices_good = backing;
        if (backing) vkCmdBindIndexBuffer(commands, backing->buffer, offset, indices.Format == DXGI_FORMAT_R32_UINT ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
    }
    if (!indices_good) report("an indexed draw without an index buffer");
    return indices_good;
}

void Replay::dispatch(UINT x, UINT y, UINT z)
{
    if (x && y && z && ready_to_compute()) ++device->counts.dispatches, vkCmdDispatch(commands, x, y, z);
}

bool Replay::ready_to_compute()
{
    if (!pipeline || !pipeline->compute) return report("a dispatch without a compute pipeline state"), false;
    VkPipeline wanted = pipeline->for_targets({});
    if (!wanted) return false;
    end_pass();
    flush_clears();
    if (bound[1] != wanted) vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, wanted), bound[1] = wanted;
    bind_sets(&arguments[1], VK_PIPELINE_BIND_POINT_COMPUTE);
    return true;
}

// The commands lie in the buffer as Vulkan has them too.
void Replay::indirect(D3D12_INDIRECT_ARGUMENT_TYPE kind, Ref from, UINT64 offset, UINT most, UINT stride, Ref count, UINT64 count_offset)
{
    const Backing *backing = from.live();
    if (!backing) return report("ExecuteIndirect from a buffer that is gone");
    VkBuffer buffer = backing->buffer;
    if (count.backing) {
        Scratch kept;
        const UINT size = CommandSignature::size_of(kind);
        if (!cut_commands(from, offset, size / 4, most, stride, count, count_offset, &kept)) return;
        buffer = kept.buffer, offset = kept.offset, stride = size;
    }
    if (kind == D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH) {
        if (!ready_to_compute()) return;
        for (UINT i = 0; i < most; ++i) vkCmdDispatchIndirect(commands, buffer, offset + UINT64(i) * stride);
    } else if (ready_to_draw() && (kind == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW || ready_with_indices())) {
        device->counts.draws += most;
        (kind == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW ? vkCmdDrawIndirect : vkCmdDrawIndexedIndirect)(commands, buffer, offset, most, stride);
    }
}

} // namespace kit12
