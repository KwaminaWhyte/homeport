// Command allocators and command lists: what the program asks for is checked, copied and kept until a queue replays it.
// A call that this layer does not have spoils the list, and Close returns the error: nothing is left out in silence.
#include "d3d12_replay.h"

#include <algorithm>

namespace kit12 {

void *Arena::take(size_t size)
{
    size = (size + 15) & ~(size_t)15;
    while (block < blocks.size() && used + size > blocks[block].second) ++block, used = 0;
    if (block == blocks.size()) {
        size_t room = std::max(size, BLOCK);
        blocks.emplace_back(new uint8_t[room], room);
        used = 0;
    }
    void *at = blocks[block].first.get() + used;
    used += size;
    return at;
}

HRESULT CommandAllocator::Reset()
{
    // Lists keep their own commands, so that this only has to notice a mistake.
    if (recording) return report("a command allocator was reset while one of its lists was open"), E_FAIL;
    return S_OK;
}

HRESULT Device::CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE type, REFIID iid, void **out)
{
    if (type < D3D12_COMMAND_LIST_TYPE_DIRECT || type > D3D12_COMMAND_LIST_TYPE_COPY) return invalid("a command allocator of type %d", (int)type);
    return hand_over(new CommandAllocator(this, type), iid, out);
}

HRESULT Device::CreateCommandList(UINT, D3D12_COMMAND_LIST_TYPE type, ID3D12CommandAllocator *allocator, ID3D12PipelineState *state, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (type < D3D12_COMMAND_LIST_TYPE_DIRECT || type > D3D12_COMMAND_LIST_TYPE_COPY || !allocator) return invalid("a command list of type %d", (int)type);
    CommandList *list = new CommandList(this, type);
    HRESULT hr = list->start(allocator, state);
    if (FAILED(hr)) return list->Release(), hr;
    return hand_over(list, iid, out);
}

ID3D12GraphicsCommandList *new_closed_list(Device *device, D3D12_COMMAND_LIST_TYPE type) { return new CommandList(device, type); }

// -- Recording ----------------------------------------------------------------

CommandList::~CommandList()
{
    if (allocator) allocator->recording = false, allocator->Release();
    for (IUnknown *object : kept) object->Release();
}

HRESULT CommandList::start(ID3D12CommandAllocator *from, ID3D12PipelineState *state)
{
    CommandAllocator *wanted = static_cast<CommandAllocator *>(from);
    if (!wanted || wanted->type != type) return invalid("a command list got an allocator of another type");
    if (open) return report("a command list was reset while open"), E_FAIL;
    if (wanted->recording) return report("a command allocator was given to two open lists"), E_FAIL;
    for (IUnknown *object : kept) object->Release();
    kept.clear();
    arena.clear();
    first = last = nullptr;
    wanted->AddRef();
    allocator = wanted, allocator->recording = true;
    open = true, problem = S_OK;
    if (state) SetPipelineState(state);
    return S_OK;
}

HRESULT CommandList::Reset(ID3D12CommandAllocator *from, ID3D12PipelineState *state) { return start(from, state); }

HRESULT CommandList::Close()
{
    if (!open) return report("a command list was closed twice"), E_FAIL;
    open = false;
    allocator->recording = false;
    allocator->Release();
    allocator = nullptr;
    return problem;
}

void CommandList::run(Replay &replay) const
{
    for (const Command *command = first; command; command = command->next) command->run(replay, reinterpret_cast<const uint8_t *>(command) + HEAD);
}

void CommandList::refuse(HRESULT why)
{
    if (SUCCEEDED(problem)) problem = why;
}

void CommandList::keep(IUnknown *object)
{
    if (std::find(kept.rbegin(), kept.rend(), object) != kept.rend()) return;
    object->AddRef();
    kept.push_back(object);
}

bool CommandList::can(UINT kinds, const char *call)
{
    if (!open) return report("%s was called on a closed command list", call), false;
    UINT own = type == D3D12_COMMAND_LIST_TYPE_DIRECT ? DRAWS : type == D3D12_COMMAND_LIST_TYPE_COMPUTE ? COMPUTES : type == D3D12_COMMAND_LIST_TYPE_COPY ? COPIES : BUNDLES;
    if (kinds & own) return true;
    refuse(invalid("%s does not belong in a command list of type %d", call, (int)type));
    return false;
}

Ref ref_of(ID3D12Resource *resource)
{
    if (!resource) return {};
    Backing *backing = static_cast<Resource *>(resource)->backing;
    return {backing, backing->serial};
}

// -- State --------------------------------------------------------------------

void CommandList::ClearState(ID3D12PipelineState *state)
{
    if (!can(DRAWS | COMPUTES, "ClearState")) return;
    if (state) keep(state);
    record([to = static_cast<Pipeline *>(state)](Replay &replay) { replay.clear_state(to); });
}

void CommandList::SetPipelineState(ID3D12PipelineState *state)
{
    if (!can(DRAWS | COMPUTES | BUNDLES, "SetPipelineState")) return;
    if (!state) return refuse(invalid("SetPipelineState without one"));
    keep(state);
    record([to = static_cast<Pipeline *>(state)](Replay &replay) { replay.set_pipeline(to); });
}

void CommandList::set_root(bool compute, ID3D12RootSignature *root)
{
    if (!can(compute ? DRAWS | COMPUTES | BUNDLES : DRAWS | BUNDLES, compute ? "SetComputeRootSignature" : "SetGraphicsRootSignature")) return;
    if (root) keep(root);
    record([compute, to = static_cast<RootSignature *>(root)](Replay &replay) { replay.set_root(compute, to); });
}

void CommandList::set_value(bool compute, UINT parameter, UINT64 value, bool is_table)
{
    if (!can(compute ? DRAWS | COMPUTES | BUNDLES : DRAWS | BUNDLES, compute ? "setting a compute root argument" : "setting a graphics root argument")) return;
    if (parameter >= MOST_ROOT_WORDS) return refuse(invalid("root parameter %u", parameter));
    record([=](Replay &replay) { replay.set_root_value(compute, parameter, value, is_table); });
}

void CommandList::set_constants(bool compute, UINT parameter, UINT count, const void *from, UINT at)
{
    if (!can(compute ? DRAWS | COMPUTES | BUNDLES : DRAWS | BUNDLES, compute ? "setting compute root constants" : "setting graphics root constants")) return;
    if (!count) return;
    if (!from || count > MOST_ROOT_WORDS || at > MOST_ROOT_WORDS) return refuse(invalid("%u root constants at %u", count, at));
    const uint32_t *values = arena.copy(static_cast<const uint32_t *>(from), count);
    record([=](Replay &replay) { replay.set_constants(compute, parameter, at, count, values); });
}

void CommandList::SetDescriptorHeaps(UINT count, ID3D12DescriptorHeap *const *heaps)
{
    // Descriptor handles name their heap here, so there is nothing to switch.
    if (!can(DRAWS | COMPUTES | BUNDLES, "SetDescriptorHeaps")) return;
    for (UINT i = 0; i < count; ++i)
        if (!heaps[i] || !(static_cast<DescriptorHeap *>(heaps[i])->desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE))
            return refuse(invalid("SetDescriptorHeaps got a heap that shaders cannot see"));
}

void CommandList::IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY topology)
{
    if (!can(DRAWS | BUNDLES, "IASetPrimitiveTopology")) return;
    const bool patches = topology >= D3D_PRIMITIVE_TOPOLOGY_1_CONTROL_POINT_PATCHLIST && topology <= D3D_PRIMITIVE_TOPOLOGY_32_CONTROL_POINT_PATCHLIST;
    if (topology > D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP && !patches) return refuse(unsupported("a primitive topology with adjacency"));
    record([=](Replay &replay) { replay.set_topology(topology); });
}

void CommandList::RSSetViewports(UINT count, const D3D12_VIEWPORT *viewports)
{
    if (!can(DRAWS, "RSSetViewports")) return;
    if (count > MOST_VIEWPORTS || (count && !viewports)) return refuse(invalid("%u viewports", count));
    const D3D12_VIEWPORT *kept_viewports = arena.copy(viewports, count);
    record([=](Replay &replay) { replay.set_viewports(count, kept_viewports); });
}

void CommandList::RSSetScissorRects(UINT count, const D3D12_RECT *rects)
{
    if (!can(DRAWS, "RSSetScissorRects")) return;
    if (count > MOST_VIEWPORTS || (count && !rects)) return refuse(invalid("%u scissor rectangles", count));
    const D3D12_RECT *kept_rects = arena.copy(rects, count);
    record([=](Replay &replay) { replay.set_scissors(count, kept_rects); });
}

void CommandList::OMSetBlendFactor(const FLOAT factor[4])
{
    if (!can(DRAWS | BUNDLES, "OMSetBlendFactor")) return;
    static const float ones[4] = {1, 1, 1, 1};
    const float *values = arena.copy(factor ? factor : ones, 4);
    record([=](Replay &replay) { replay.set_blend_factor(values); });
}

void CommandList::OMSetStencilRef(UINT reference)
{
    if (!can(DRAWS | BUNDLES, "OMSetStencilRef")) return;
    record([=](Replay &replay) { replay.set_stencil(reference); });
}

void CommandList::IASetIndexBuffer(const D3D12_INDEX_BUFFER_VIEW *view)
{
    if (!can(DRAWS | BUNDLES, "IASetIndexBuffer")) return;
    D3D12_INDEX_BUFFER_VIEW to = view ? *view : D3D12_INDEX_BUFFER_VIEW{};
    if (to.BufferLocation && to.Format != DXGI_FORMAT_R16_UINT && to.Format != DXGI_FORMAT_R32_UINT) return refuse(invalid("an index buffer with format %d", (int)to.Format));
    record([=](Replay &replay) { replay.set_index_buffer(to); });
}

void CommandList::IASetVertexBuffers(UINT first_slot, UINT count, const D3D12_VERTEX_BUFFER_VIEW *views)
{
    if (!can(DRAWS | BUNDLES, "IASetVertexBuffers")) return;
    if (first_slot > MOST_VERTEX_BUFFERS || count > MOST_VERTEX_BUFFERS - first_slot) return refuse(invalid("%u vertex buffers from slot %u", count, first_slot));
    const D3D12_VERTEX_BUFFER_VIEW *kept_views = views ? arena.copy(views, count) : nullptr;
    record([=](Replay &replay) { replay.set_vertex_buffers(first_slot, count, kept_views); });
}

void CommandList::SOSetTargets(UINT, UINT count, const D3D12_STREAM_OUTPUT_BUFFER_VIEW *views)
{
    for (UINT i = 0; views && i < count; ++i)
        if (views[i].BufferLocation) return refuse(unsupported("ID3D12GraphicsCommandList::SOSetTargets"));
}

void CommandList::OMSetRenderTargets(UINT count, const D3D12_CPU_DESCRIPTOR_HANDLE *handles, BOOL is_range, const D3D12_CPU_DESCRIPTOR_HANDLE *depth_handle)
{
    if (!can(DRAWS, "OMSetRenderTargets")) return;
    if (count > MOST_TARGETS || (count && !handles)) return refuse(invalid("%u render targets", count));
    // The descriptors are read now: the program may write over them as soon as this returns.
    Descriptor colours[MOST_TARGETS] = {}, depth = {};
    for (UINT i = 0; i < count; ++i) {
        const Descriptor *from = device->descriptor(is_range ? handles[0].ptr + (UINT64)i * DESCRIPTOR_STEP : handles[i].ptr);
        if (from) colours[i] = *from;
        else if (is_range || handles[i].ptr) return refuse(invalid("render target %u is not a descriptor", i));
    }
    if (depth_handle && depth_handle->ptr) {
        const Descriptor *from = device->descriptor(depth_handle->ptr);
        if (!from) return refuse(invalid("the depth stencil view is not a descriptor"));
        depth = *from;
    }
    const Descriptor *kept_colours = arena.copy(colours, count);
    record([=](Replay &replay) { replay.set_targets(count, kept_colours, &depth); });
}

// -- Work ---------------------------------------------------------------------

void CommandList::DrawInstanced(UINT count, UINT instances, UINT first_vertex, UINT first_instance)
{
    if (!can(DRAWS | BUNDLES, "DrawInstanced")) return;
    record([=](Replay &replay) { replay.draw(count, instances, first_vertex, first_instance); });
}

void CommandList::DrawIndexedInstanced(UINT count, UINT instances, UINT first_index, INT base, UINT first_instance)
{
    if (!can(DRAWS | BUNDLES, "DrawIndexedInstanced")) return;
    record([=](Replay &replay) { replay.draw_indexed(count, instances, first_index, base, first_instance); });
}

void CommandList::Dispatch(UINT x, UINT y, UINT z)
{
    if (!can(DRAWS | COMPUTES | BUNDLES, "Dispatch")) return;
    const UINT most = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;
    if (x > most || y > most || z > most) return refuse(invalid("a dispatch of %u, %u, %u groups", x, y, z));
    record([=](Replay &replay) { replay.dispatch(x, y, z); });
}

void CommandList::ExecuteIndirect(ID3D12CommandSignature *with, UINT most, ID3D12Resource *arguments, UINT64 offset, ID3D12Resource *count, UINT64 count_offset)
{
    const CommandSignature *signature = static_cast<CommandSignature *>(with);
    const Ref from = ref_of(arguments);
    if (!signature || !from.backing || !from.backing->is_buffer()) return refuse(invalid("ExecuteIndirect needs a command signature and a buffer"));
    if (!can(signature->kind == D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH ? DRAWS | COMPUTES | BUNDLES : DRAWS | BUNDLES, "ExecuteIndirect")) return;
    const Ref number = ref_of(count);
    if (count && (!number.backing->is_buffer() || count_offset % 4 || count_offset > number.backing->desc.Width || number.backing->desc.Width - count_offset < 4))
        return refuse(invalid("ExecuteIndirect reads the number of commands behind the end of a buffer"));
    const UINT64 size = from.backing->desc.Width, last = most ? UINT64(most - 1) * signature->stride + CommandSignature::size_of(signature->kind) : 0;
    if (offset % 4 || offset > size || last > size - offset) return refuse(invalid("ExecuteIndirect reads behind the end of a buffer"));
    if (most) record([=, kind = signature->kind, stride = signature->stride](Replay &replay) { replay.indirect(kind, from, offset, most, stride, number, count_offset); });
}

void CommandList::ExecuteBundle(ID3D12GraphicsCommandList *bundle)
{
    if (!can(DRAWS, "ExecuteBundle")) return;
    CommandList *list = static_cast<CommandList *>(bundle);
    if (!list || list->type != D3D12_COMMAND_LIST_TYPE_BUNDLE || !list->can_run()) return refuse(invalid("ExecuteBundle got a list that is no closed bundle"));
    keep(list);
    record([=](Replay &replay) { list->run(replay); }); // what a bundle sets stays set behind it
}

void CommandList::ResourceBarrier(UINT count, const D3D12_RESOURCE_BARRIER *barriers)
{
    if (!can(DRAWS | COMPUTES | COPIES, "ResourceBarrier")) return;
    if (!count) return;
    if (!barriers) return refuse(E_INVALIDARG);
    for (UINT i = 0; i < count; ++i) {
        const D3D12_RESOURCE_BARRIER &one = barriers[i];
        if (one.Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION && !one.Transition.pResource) return refuse(invalid("a transition barrier without a resource"));
        if (one.Type > D3D12_RESOURCE_BARRIER_TYPE_UAV) return refuse(invalid("a barrier of type %d", (int)one.Type));
    }
    record([](Replay &replay) { replay.barrier(); });
}

// -- Copies -------------------------------------------------------------------

void CommandList::CopyBufferRegion(ID3D12Resource *to, UINT64 to_offset, ID3D12Resource *from, UINT64 from_offset, UINT64 size)
{
    if (!can(DRAWS | COMPUTES | COPIES, "CopyBufferRegion")) return;
    Ref target = ref_of(to), source = ref_of(from);
    if (!target.backing || !source.backing || !target.backing->is_buffer() || !source.backing->is_buffer()) return refuse(invalid("CopyBufferRegion needs two buffers"));
    UINT64 to_size = target.backing->desc.Width, from_size = source.backing->desc.Width;
    if (to_offset > to_size || size > to_size - to_offset || from_offset > from_size || size > from_size - from_offset)
        return refuse(invalid("CopyBufferRegion was asked to copy behind the end of a buffer"));
    if (size) record([=](Replay &replay) { replay.copy_buffer(target, to_offset, source, from_offset, size); });
}

// 24-bit depth is kept as 32-bit floats here, which a program cannot read or write through a buffer.
static bool is_24_bit_depth(const Backing &image, UINT subresource)
{
    return image.aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) && image.format->bytes == 4 && subresource < image.mips() * image.layers();
}

static UINT subresources_of(const Backing &image)
{
    return image.mips() * image.layers() * (image.aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) ? 2 : 1);
}

bool CommandList::place_of(const D3D12_TEXTURE_COPY_LOCATION &from, CopyPlace *to)
{
    *to = {};
    to->resource = ref_of(from.pResource);
    const Backing *backing = to->resource.backing;
    if (!backing) return refuse(invalid("CopyTextureRegion without a resource")), false;
    to->is_buffer = from.Type == D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    if (to->is_buffer != backing->is_buffer()) return refuse(invalid("CopyTextureRegion got a footprint of a texture, or a subresource of a buffer")), false;
    if (!to->is_buffer) {
        to->subresource = from.SubresourceIndex;
        return to->subresource < subresources_of(*backing) || (refuse(invalid("CopyTextureRegion got subresource %u", to->subresource)), false);
    }
    to->footprint = from.PlacedFootprint;
    const Format *format = format_of(to->footprint.Footprint.Format);
    if (!format || !to->footprint.Footprint.Format || !to->footprint.Footprint.RowPitch || to->footprint.Footprint.RowPitch % format->bytes)
        return refuse(invalid("CopyTextureRegion got a footprint with format %d and rows of %u bytes", (int)to->footprint.Footprint.Format, to->footprint.Footprint.RowPitch)), false;
    return true;
}

void CommandList::CopyTextureRegion(const D3D12_TEXTURE_COPY_LOCATION *to, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION *from, const D3D12_BOX *box)
{
    if (!can(DRAWS | COMPUTES | COPIES, "CopyTextureRegion")) return;
    CopyPlace target, source;
    if (!to || !from) return refuse(E_INVALIDARG);
    if (!place_of(*to, &target) || !place_of(*from, &source)) return;
    const Backing &a = *source.resource.backing, &b = *target.resource.backing;
    if (source.is_buffer && target.is_buffer) return refuse(invalid("CopyTextureRegion between two buffers"));
    if (source.is_buffer != target.is_buffer) {
        const Backing &image = source.is_buffer ? b : a;
        if (is_24_bit_depth(image, source.is_buffer ? target.subresource : source.subresource)) return refuse(unsupported("a copy between a buffer and a texture with 24-bit depth"));
        if (image.desc.SampleDesc.Count > 1) return refuse(invalid("CopyTextureRegion between a buffer and a multisampled texture"));
    } else {
        if ((a.aspect | b.aspect) != a.aspect || a.aspect != b.aspect) return refuse(unsupported("a copy between a depth texture and a colour texture"));
        if (a.desc.SampleDesc.Count != b.desc.SampleDesc.Count) return refuse(invalid("CopyTextureRegion between textures with other sample counts"));
        if (a.format->bytes != b.format->bytes) return refuse(invalid("CopyTextureRegion between formats %d and %d", (int)a.desc.Format, (int)b.desc.Format));
    }
    bool has_box = box;
    D3D12_BOX area = box ? *box : D3D12_BOX{};
    record([=](Replay &replay) { replay.copy_texture(target, x, y, z, source, has_box ? &area : nullptr); });
}

void CommandList::CopyResource(ID3D12Resource *to, ID3D12Resource *from)
{
    if (!can(DRAWS | COMPUTES | COPIES, "CopyResource")) return;
    Ref target = ref_of(to), source = ref_of(from);
    if (!target.backing || !source.backing || target.backing == source.backing) return refuse(invalid("CopyResource needs two resources"));
    const D3D12_RESOURCE_DESC &a = source.backing->desc, &b = target.backing->desc;
    if (a.Dimension != b.Dimension || a.Width != b.Width || a.Height != b.Height || a.DepthOrArraySize != b.DepthOrArraySize || a.MipLevels != b.MipLevels ||
        a.SampleDesc.Count != b.SampleDesc.Count || (!source.backing->is_buffer() && source.backing->format->bytes != target.backing->format->bytes))
        return refuse(invalid("CopyResource needs two resources of the same size and kind"));
    if (source.backing->aspect != target.backing->aspect) return refuse(unsupported("a copy between a depth texture and a colour texture"));
    record([=](Replay &replay) { replay.copy_resource(target, source); });
}

void CommandList::CopyTiles(ID3D12Resource *, const D3D12_TILED_RESOURCE_COORDINATE *, const D3D12_TILE_REGION_SIZE *, ID3D12Resource *, UINT64, D3D12_TILE_COPY_FLAGS)
{
    refuse(unsupported("ID3D12GraphicsCommandList::CopyTiles"));
}

void CommandList::ResolveSubresource(ID3D12Resource *to, UINT to_subresource, ID3D12Resource *from, UINT from_subresource, DXGI_FORMAT)
{
    if (!can(DRAWS, "ResolveSubresource")) return;
    Ref target = ref_of(to), source = ref_of(from);
    if (!target.backing || !source.backing || target.backing->is_buffer() || source.backing->is_buffer() || source.backing->desc.SampleDesc.Count < 2 ||
        target.backing->desc.SampleDesc.Count != 1 || to_subresource >= subresources_of(*target.backing) || from_subresource >= subresources_of(*source.backing))
        return refuse(invalid("ResolveSubresource needs a multisampled texture and one that is not"));
    if (source.backing->aspect != VK_IMAGE_ASPECT_COLOR_BIT) return refuse(unsupported("ResolveSubresource of a depth texture"));
    if (source.backing->image_format != target.backing->image_format) return refuse(unsupported("ResolveSubresource between two formats"));
    record([=](Replay &replay) { replay.resolve(target, to_subresource, source, from_subresource); });
}

// -- Clears -------------------------------------------------------------------

void CommandList::ClearRenderTargetView(D3D12_CPU_DESCRIPTOR_HANDLE handle, const FLOAT colour[4], UINT count, const D3D12_RECT *rects)
{
    if (!can(DRAWS, "ClearRenderTargetView")) return;
    const Descriptor *from = device->descriptor(handle.ptr);
    if (!from || !colour || (count && !rects)) return refuse(invalid("ClearRenderTargetView got no descriptor or no colour"));
    if (from->seen != Seen::target) return; // a view of nothing
    VkClearValue value = {};
    for (int i = 0; i < 4; ++i) {
        if (from->kind == 'u') value.color.uint32[i] = colour[i] > 0 ? (uint32_t)std::min((double)colour[i], 4294967295.0) : 0;
        else if (from->kind == 'i') value.color.int32[i] = (int32_t)std::clamp((double)colour[i], -2147483648.0, 2147483647.0);
        else value.color.float32[i] = colour[i];
    }
    const D3D12_RECT *kept_rects = arena.copy(rects, count);
    record([=, view = *from](Replay &replay) { replay.clear(view, VK_IMAGE_ASPECT_COLOR_BIT, value, count, kept_rects); });
}

void CommandList::ClearDepthStencilView(D3D12_CPU_DESCRIPTOR_HANDLE handle, D3D12_CLEAR_FLAGS flags, FLOAT depth, UINT8 stencil, UINT count, const D3D12_RECT *rects)
{
    if (!can(DRAWS, "ClearDepthStencilView")) return;
    const Descriptor *from = device->descriptor(handle.ptr);
    if (!from || (count && !rects)) return refuse(invalid("ClearDepthStencilView got no descriptor"));
    if (from->seen != Seen::depth) return;
    VkClearValue value = {};
    value.depthStencil = {std::clamp(depth, 0.f, 1.f), stencil};
    VkImageAspectFlags aspect = (flags & D3D12_CLEAR_FLAG_DEPTH ? VK_IMAGE_ASPECT_DEPTH_BIT : 0) | (flags & D3D12_CLEAR_FLAG_STENCIL ? VK_IMAGE_ASPECT_STENCIL_BIT : 0);
    const D3D12_RECT *kept_rects = arena.copy(rects, count);
    record([=, view = *from](Replay &replay) { replay.clear(view, aspect, value, count, kept_rects); });
}

void CommandList::clear_written(D3D12_CPU_DESCRIPTOR_HANDLE handle, const void *from_values, bool is_float, UINT rect_count)
{
    if (!can(DRAWS | COMPUTES, is_float ? "ClearUnorderedAccessViewFloat" : "ClearUnorderedAccessViewUint")) return;
    const Descriptor *from = device->descriptor(handle.ptr);
    if (!from || !from_values) return refuse(invalid("clearing an unordered access view got no descriptor or no values"));
    if (rect_count) return refuse(unsupported("clearing rectangles of an unordered access view"));
    if (!from->written || !from->live()) return;
    uint32_t values[4];
    memcpy(values, from_values, sizeof values);
    bool zero = !(values[0] | values[1] | values[2] | values[3]);
    // Values that would have to be packed into the view's format are refused, but for zeros, which are the same in all.
    if (from->backing->is_buffer()) {
        bool words = from->seen == Seen::raw_buffer || (is_float ? from->format == VK_FORMAT_R32_SFLOAT : from->format == VK_FORMAT_R32_UINT || from->format == VK_FORMAT_R32_SINT);
        if (!words && !zero) return refuse(unsupported("clearing a typed buffer whose elements are not of 32 bits"));
        if ((from->buffer.offset | from->buffer.size) & 3) return refuse(unsupported("clearing a part of a buffer that is not made of whole words"));
    } else if (!zero) {
        bool whole = from->kind == 'u' || from->kind == 'i';
        if (from->format != from->backing->image_format || whole == is_float) return refuse(unsupported("clearing an unordered access view with values of another kind than its texture's format"));
    }
    record([=, view = *from, a = values[0], b = values[1], c = values[2], d = values[3]](Replay &replay) {
        const uint32_t all[4] = {a, b, c, d};
        replay.clear_written(view, all, is_float);
    });
}

void CommandList::ClearUnorderedAccessViewUint(D3D12_GPU_DESCRIPTOR_HANDLE, D3D12_CPU_DESCRIPTOR_HANDLE view, ID3D12Resource *, const UINT values[4], UINT count, const D3D12_RECT *)
{
    clear_written(view, values, false, count);
}

void CommandList::ClearUnorderedAccessViewFloat(D3D12_GPU_DESCRIPTOR_HANDLE, D3D12_CPU_DESCRIPTOR_HANDLE view, ID3D12Resource *, const FLOAT values[4], UINT count, const D3D12_RECT *)
{
    clear_written(view, values, true, count);
}

} // namespace kit12
