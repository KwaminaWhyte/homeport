// The kit's Direct3D 12: command lists, and how a queue replays them as Vulkan commands.
#ifndef KIT_D3D12_REPLAY_H
#define KIT_D3D12_REPLAY_H

#include "d3d12_queue.h"

namespace kit12 {

constexpr UINT MOST_TARGETS = D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT;
constexpr UINT MOST_VIEWPORTS = D3D12_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
constexpr UINT MOST_VERTEX_BUFFERS = D3D12_IA_VERTEX_INPUT_RESOURCE_SLOT_COUNT;
constexpr UINT MOST_ROOT_WORDS = D3D12_MAX_ROOT_COST;

// A resource in a recorded command.
struct Ref {
    Backing *backing;
    uint32_t serial;
    Backing *live() const { return backing && backing->serial == serial ? backing : nullptr; }
};
Ref ref_of(ID3D12Resource *resource);

// One side of a texture copy: a subresource, or a picture laid out in a buffer.
struct CopyPlace {
    Ref resource;
    bool is_buffer;
    UINT subresource;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
};

struct RootArguments { // what is set for graphics or for compute
    RootSignature *root = nullptr;
    UINT64 values[MOST_ROOT_WORDS] = {}; // a table's handle or a buffer's address, by parameter
    uint32_t constants[MOST_ROOT_WORDS] = {};
    bool dirty[SET_COUNT] = {true, true, true};
    bool constants_dirty = true;
};

class Replay {
public:
    Replay(Device *on, Submission *with) : device(on), submission(with), commands(with->commands) {}
    void finish();

    // State
    void clear_state(Pipeline *to);
    void set_pipeline(Pipeline *to);
    void set_root(bool compute, RootSignature *to);
    void set_root_value(bool compute, UINT parameter, UINT64 value, bool is_table);
    void set_constants(bool compute, UINT parameter, UINT first, UINT count, const uint32_t *from);
    void set_topology(D3D12_PRIMITIVE_TOPOLOGY to) { topology = to, state_dirty = true; }
    void set_viewports(UINT count, const D3D12_VIEWPORT *from);
    void set_scissors(UINT count, const D3D12_RECT *from);
    void set_blend_factor(const float *to) { memcpy(blend_factor, to, sizeof blend_factor), state_dirty = true; }
    void set_stencil(UINT to) { stencil = to, state_dirty = true; }
    void set_index_buffer(const D3D12_INDEX_BUFFER_VIEW &to) { indices = to, indices_dirty = true; }
    void set_vertex_buffers(UINT first, UINT count, const D3D12_VERTEX_BUFFER_VIEW *from);
    void set_targets(UINT count, const Descriptor *colours, const Descriptor *depth);

    // Work
    void draw(UINT vertices, UINT instances, UINT first_vertex, UINT first_instance);
    void draw_indexed(UINT count, UINT instances, UINT first_index, INT base_vertex, UINT first_instance);
    void dispatch(UINT x, UINT y, UINT z);
    void indirect(D3D12_INDIRECT_ARGUMENT_TYPE kind, Ref arguments, UINT64 offset, UINT most, UINT stride, Ref count, UINT64 count_offset);
    void begin_query(QueryHeap *heap, UINT index, bool any); // any: whether there are samples, not how many
    void end_query(QueryHeap *heap, UINT index);
    void take_time(QueryHeap *heap, UINT index);
    void resolve_queries(QueryHeap *heap, UINT first, UINT count, Ref to, UINT64 offset);
    void barrier();
    void clear(const Descriptor &view, VkImageAspectFlags aspect, const VkClearValue &value, UINT rect_count, const D3D12_RECT *rects);
    void clear_written(const Descriptor &view, const uint32_t *values, bool is_float);
    void copy_buffer(const Ref &to, UINT64 to_offset, const Ref &from, UINT64 from_offset, UINT64 size);
    void copy_texture(const CopyPlace &to, UINT x, UINT y, UINT z, const CopyPlace &from, const D3D12_BOX *box);
    void copy_resource(const Ref &to, const Ref &from);
    void resolve(const Ref &to, UINT to_subresource, const Ref &from, UINT from_subresource);

private:
    struct Clear { Descriptor view; VkImageAspectFlags aspect; VkClearValue value; };
    bool ready_to_draw();
    bool ready_with_indices();
    bool ready_to_compute();
    bool begin_pass();
    void end_pass();
    void flush_clears();
    void before_copy();
    void after_copy();
    void render(const Descriptor &view, const Clear *cleared, UINT rect_count, const VkClearRect *rects, const VkClearAttachment *attachment);
    void set_dynamic_state();
    void bind_vertex_buffers();
    void bind_sets(RootArguments *arguments, VkPipelineBindPoint point);
    void write_set(const RootArguments &arguments, uint32_t set, VkPipelineBindPoint point);
    void begin_part();
    void end_part();
    void flush_queries();
    void resolve_times(QueryHeap *heap, UINT first, UINT count, Backing *to, UINT64 offset);
    bool help(Helpers::Which which, const VkDescriptorBufferInfo (&buffers)[3], const uint32_t (&numbers)[Helpers::NUMBERS]);
    bool cut_commands(Ref from, UINT64 offset, UINT words, UINT most, UINT stride, Ref count, UINT64 count_offset, Scratch *out);

    Device *const device;
    Submission *const submission;
    VkCommandBuffer commands;       // of the submission, until it is split

    Pipeline *pipeline = nullptr;
    VkPipeline bound[2] = {};       // for graphics and for compute
    RootArguments arguments[2];     // the same
    TargetKey targets;
    Descriptor colours[MOST_TARGETS] = {}, depth = {};
    bool in_pass = false;
    bool same_targets = false; // as in the pass before, which something ended
    struct Query { QueryHeap *heap; UINT index; uint32_t first, parts; bool any; };
    std::vector<Query> active;      // begun and not ended
    std::map<std::pair<QueryHeap *, UINT>, Query> over; // ended, and not yet in the buffers of their heaps
    uint32_t part = UINT32_MAX;     // the query of the submission that counts now
    std::vector<Clear> clears;      // that no pass has done yet
    D3D12_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    VkViewport viewports[MOST_VIEWPORTS] = {};
    VkRect2D scissors[MOST_VIEWPORTS] = {};
    UINT viewport_count = 0;
    float blend_factor[4] = {1, 1, 1, 1};
    UINT stencil = 0;
    D3D12_INDEX_BUFFER_VIEW indices = {};
    D3D12_VERTEX_BUFFER_VIEW vertices[MOST_VERTEX_BUFFERS] = {};
    bool state_dirty = true, indices_dirty = true, vertices_dirty = true, indices_good = false;
};

class CommandList final : public Child<ID3D12GraphicsCommandList> {
public:
    CommandList(Device *owner, D3D12_COMMAND_LIST_TYPE of) : Child(owner), type(of) {}
    ~CommandList() override;
    HRESULT start(ID3D12CommandAllocator *from, ID3D12PipelineState *state);
    bool can_run() const { return !open && SUCCEEDED(problem); }
    void run(Replay &replay) const;
    const D3D12_COMMAND_LIST_TYPE type;

    D3D12_COMMAND_LIST_TYPE STDMETHODCALLTYPE GetType() override { return type; }
    HRESULT STDMETHODCALLTYPE Close() override;
    HRESULT STDMETHODCALLTYPE Reset(ID3D12CommandAllocator *from, ID3D12PipelineState *state) override;
    void STDMETHODCALLTYPE ClearState(ID3D12PipelineState *state) override;
    void STDMETHODCALLTYPE DrawInstanced(UINT vertices, UINT instances, UINT first_vertex, UINT first_instance) override;
    void STDMETHODCALLTYPE DrawIndexedInstanced(UINT count, UINT instances, UINT first, INT base, UINT first_instance) override;
    void STDMETHODCALLTYPE Dispatch(UINT x, UINT y, UINT z) override;
    void STDMETHODCALLTYPE CopyBufferRegion(ID3D12Resource *to, UINT64 to_offset, ID3D12Resource *from, UINT64 from_offset, UINT64 size) override;
    void STDMETHODCALLTYPE CopyTextureRegion(const D3D12_TEXTURE_COPY_LOCATION *to, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION *from,
        const D3D12_BOX *box) override;
    void STDMETHODCALLTYPE CopyResource(ID3D12Resource *to, ID3D12Resource *from) override;
    void STDMETHODCALLTYPE CopyTiles(ID3D12Resource *, const D3D12_TILED_RESOURCE_COORDINATE *, const D3D12_TILE_REGION_SIZE *, ID3D12Resource *, UINT64,
        D3D12_TILE_COPY_FLAGS) override;
    void STDMETHODCALLTYPE ResolveSubresource(ID3D12Resource *to, UINT to_subresource, ID3D12Resource *from, UINT from_subresource, DXGI_FORMAT format) override;
    void STDMETHODCALLTYPE IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY topology) override;
    void STDMETHODCALLTYPE RSSetViewports(UINT count, const D3D12_VIEWPORT *viewports) override;
    void STDMETHODCALLTYPE RSSetScissorRects(UINT count, const D3D12_RECT *rects) override;
    void STDMETHODCALLTYPE OMSetBlendFactor(const FLOAT factor[4]) override;
    void STDMETHODCALLTYPE OMSetStencilRef(UINT reference) override;
    void STDMETHODCALLTYPE SetPipelineState(ID3D12PipelineState *state) override;
    void STDMETHODCALLTYPE ResourceBarrier(UINT count, const D3D12_RESOURCE_BARRIER *barriers) override;
    void STDMETHODCALLTYPE ExecuteBundle(ID3D12GraphicsCommandList *bundle) override;
    void STDMETHODCALLTYPE SetDescriptorHeaps(UINT count, ID3D12DescriptorHeap *const *heaps) override;
    void STDMETHODCALLTYPE SetComputeRootSignature(ID3D12RootSignature *root) override { set_root(true, root); }
    void STDMETHODCALLTYPE SetGraphicsRootSignature(ID3D12RootSignature *root) override { set_root(false, root); }
    void STDMETHODCALLTYPE SetComputeRootDescriptorTable(UINT parameter, D3D12_GPU_DESCRIPTOR_HANDLE base) override { set_value(true, parameter, base.ptr, true); }
    void STDMETHODCALLTYPE SetGraphicsRootDescriptorTable(UINT parameter, D3D12_GPU_DESCRIPTOR_HANDLE base) override { set_value(false, parameter, base.ptr, true); }
    void STDMETHODCALLTYPE SetComputeRoot32BitConstant(UINT parameter, UINT value, UINT at) override { set_constants(true, parameter, 1, &value, at); }
    void STDMETHODCALLTYPE SetGraphicsRoot32BitConstant(UINT parameter, UINT value, UINT at) override { set_constants(false, parameter, 1, &value, at); }
    void STDMETHODCALLTYPE SetComputeRoot32BitConstants(UINT parameter, UINT count, const void *from, UINT at) override { set_constants(true, parameter, count, from, at); }
    void STDMETHODCALLTYPE SetGraphicsRoot32BitConstants(UINT parameter, UINT count, const void *from, UINT at) override { set_constants(false, parameter, count, from, at); }
    void STDMETHODCALLTYPE SetComputeRootConstantBufferView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(true, parameter, at, false); }
    void STDMETHODCALLTYPE SetGraphicsRootConstantBufferView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(false, parameter, at, false); }
    void STDMETHODCALLTYPE SetComputeRootShaderResourceView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(true, parameter, at, false); }
    void STDMETHODCALLTYPE SetGraphicsRootShaderResourceView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(false, parameter, at, false); }
    void STDMETHODCALLTYPE SetComputeRootUnorderedAccessView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(true, parameter, at, false); }
    void STDMETHODCALLTYPE SetGraphicsRootUnorderedAccessView(UINT parameter, D3D12_GPU_VIRTUAL_ADDRESS at) override { set_value(false, parameter, at, false); }
    void STDMETHODCALLTYPE IASetIndexBuffer(const D3D12_INDEX_BUFFER_VIEW *view) override;
    void STDMETHODCALLTYPE IASetVertexBuffers(UINT first, UINT count, const D3D12_VERTEX_BUFFER_VIEW *views) override;
    void STDMETHODCALLTYPE SOSetTargets(UINT first, UINT count, const D3D12_STREAM_OUTPUT_BUFFER_VIEW *views) override;
    void STDMETHODCALLTYPE OMSetRenderTargets(UINT count, const D3D12_CPU_DESCRIPTOR_HANDLE *targets, BOOL is_range, const D3D12_CPU_DESCRIPTOR_HANDLE *depth) override;
    void STDMETHODCALLTYPE ClearDepthStencilView(D3D12_CPU_DESCRIPTOR_HANDLE view, D3D12_CLEAR_FLAGS flags, FLOAT depth, UINT8 stencil, UINT count,
        const D3D12_RECT *rects) override;
    void STDMETHODCALLTYPE ClearRenderTargetView(D3D12_CPU_DESCRIPTOR_HANDLE view, const FLOAT colour[4], UINT count, const D3D12_RECT *rects) override;
    void STDMETHODCALLTYPE ClearUnorderedAccessViewUint(D3D12_GPU_DESCRIPTOR_HANDLE, D3D12_CPU_DESCRIPTOR_HANDLE view, ID3D12Resource *resource,
        const UINT values[4], UINT count, const D3D12_RECT *rects) override;
    void STDMETHODCALLTYPE ClearUnorderedAccessViewFloat(D3D12_GPU_DESCRIPTOR_HANDLE, D3D12_CPU_DESCRIPTOR_HANDLE view, ID3D12Resource *resource,
        const FLOAT values[4], UINT count, const D3D12_RECT *rects) override;
    void STDMETHODCALLTYPE DiscardResource(ID3D12Resource *, const D3D12_DISCARD_REGION *) override {} // the old contents may also stay
    void STDMETHODCALLTYPE BeginQuery(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT index) override;
    void STDMETHODCALLTYPE EndQuery(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT index) override;
    void STDMETHODCALLTYPE ResolveQueryData(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT first, UINT count, ID3D12Resource *to, UINT64 offset) override;
    void STDMETHODCALLTYPE SetPredication(ID3D12Resource *buffer, UINT64, D3D12_PREDICATION_OP) override
    {
        if (buffer) refuse(unsupported("ID3D12GraphicsCommandList::SetPredication"));
    }
    void STDMETHODCALLTYPE SetMarker(UINT, const void *, UINT) override {} // only debuggers show these three
    void STDMETHODCALLTYPE BeginEvent(UINT, const void *, UINT) override {}
    void STDMETHODCALLTYPE EndEvent() override {}
    void STDMETHODCALLTYPE ExecuteIndirect(ID3D12CommandSignature *signature, UINT most, ID3D12Resource *arguments, UINT64 offset, ID3D12Resource *count, UINT64 count_offset) override;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12CommandList || Child::answers(iid); }

private:
    enum : UINT { DRAWS = 1, COMPUTES = 2, COPIES = 4, BUNDLES = 8 }; // the kinds of list that have a call
    bool can(UINT kinds, const char *call); // false, with the list spoiled, when this list may not make the call
    void refuse(HRESULT why); // Close will return it, and the queue takes no list that failed to close
    void keep(IUnknown *object); // until the next Reset
    template <class F> void record(F what)
    {
        static_assert(std::is_trivially_copyable_v<F>);
        Command *command = static_cast<Command *>(arena.take(HEAD + sizeof(F)));
        command->run = [](Replay &replay, const void *data) { (*static_cast<const F *>(data))(replay); };
        command->next = nullptr;
        new (reinterpret_cast<uint8_t *>(command) + HEAD) F(what);
        *(last ? &last->next : &first) = command;
        last = command;
    }
    void set_root(bool compute, ID3D12RootSignature *root);
    void set_value(bool compute, UINT parameter, UINT64 value, bool is_table);
    void set_constants(bool compute, UINT parameter, UINT count, const void *from, UINT at);
    void clear_written(D3D12_CPU_DESCRIPTOR_HANDLE view, const void *values, bool is_float, UINT rect_count);
    QueryHeap *queries(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT first, UINT count, const char *call); // null after an error
    bool place_of(const D3D12_TEXTURE_COPY_LOCATION &from, CopyPlace *to);

    static constexpr size_t HEAD = 16;
    static_assert(sizeof(Command) <= HEAD);
    Arena arena;
    Command *first = nullptr, *last = nullptr;
    CommandAllocator *allocator = nullptr; // while recording
    std::vector<IUnknown *> kept;
    bool open = false;
    HRESULT problem = S_OK;
};

inline CommandList *command_list(ID3D12CommandList *list) { return static_cast<CommandList *>(static_cast<ID3D12GraphicsCommandList *>(list)); }

// d3d12_swap.cpp: what DXGI asks a queue for when it makes a swap chain.
IUnknown *make_swap_chain_factory(Queue *queue);
void delete_swap_chain_factory(IUnknown *factory);
bool is_swap_chain_factory(REFIID iid);

} // namespace kit12
#endif
