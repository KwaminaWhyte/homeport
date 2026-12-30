// What ID3D12Device1 to ID3D12Device4 add to the device. What needs a part that this layer lacks is refused by its name.
#include "d3d12_queue.h"

#include <algorithm>
#include <climits>

namespace kit12 {

static HRESULT refuse(const char *what, void **out)
{
    if (out) *out = nullptr;
    return unsupported(what);
}

bool Device::answers(REFIID iid) const
{
    return iid == IID_ID3D12Device || iid == IID_ID3D12Device1 || iid == IID_ID3D12Device2 || iid == IID_ID3D12Device3 || iid == IID_ID3D12Device4;
}

// -- ID3D12Device1 ------------------------------------------------------------

HRESULT Device::CreatePipelineLibrary(const void *, SIZE_T, REFIID, void **out)
{
    refuse("ID3D12Device1::CreatePipelineLibrary", out);
    return DXGI_ERROR_UNSUPPORTED; // as a driver without them: a program then makes its pipelines from their shaders
}

HRESULT Device::SetEventOnMultipleFenceCompletion(ID3D12Fence *const *fences, const UINT64 *values, UINT count, D3D12_MULTIPLE_FENCE_WAIT_FLAGS flags, HANDLE event)
{
    if (!fences || !values || !count || (UINT)flags > D3D12_MULTIPLE_FENCE_WAIT_FLAG_ANY) return invalid("SetEventOnMultipleFenceCompletion of %u fences", count);
    for (UINT i = 0; i < count; ++i) if (!fences[i]) return invalid("SetEventOnMultipleFenceCompletion without fence %u", i);
    struct Waits {
        std::mutex mutex;
        std::condition_variable over;
        UINT left;
        HANDLE event;
        void one_less()
        {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (!left || --left) return; // the event is set once, also when more of the fences follow
            }
            over.notify_all();
            if (event) SetEvent(event);
        }
    };
    auto waits = std::make_shared<Waits>();
    waits->left = flags == D3D12_MULTIPLE_FENCE_WAIT_FLAG_ANY ? 1 : count, waits->event = event;
    for (UINT i = 0; i < count; ++i) static_cast<Fence *>(fences[i])->value->then(values[i], [waits] { waits->one_less(); });
    if (event) return S_OK;
    std::unique_lock<std::mutex> lock(waits->mutex);
    waits->over.wait(lock, [&] { return !waits->left; });
    return S_OK;
}

HRESULT Device::SetResidencyPriority(UINT count, ID3D12Pageable *const *objects, const D3D12_RESIDENCY_PRIORITY *priorities)
{
    return count && (!objects || !priorities) ? E_INVALIDARG : S_OK; // everything always is resident
}

// -- ID3D12Device2 ------------------------------------------------------------

namespace {
// The parts of a pipeline state, one after another: a type, and then what it is, both aligned as in a structure of their own.
class Stream {
public:
    explicit Stream(const D3D12_PIPELINE_STATE_STREAM_DESC &from) : at(static_cast<const uint8_t *>(from.pPipelineStateSubobjectStream)), left(from.SizeInBytes) {}
    bool more() const { return left > 0; }
    bool type(UINT *to) { return start = at, take(to); }
    template <class T> bool take(T *to)
    {
        const size_t gap = (size_t)(start - at) & (alignof(T) - 1);
        if (left < gap + sizeof(T)) return false;
        memcpy(to, at + gap, sizeof(T));
        at += gap + sizeof(T), left -= gap + sizeof(T);
        return true;
    }
    void end_part()
    {
        const size_t gap = std::min((size_t)(start - at) & (sizeof(void *) - 1), left);
        at += gap, left -= gap;
    }

private:
    const uint8_t *at, *start = nullptr;
    size_t left;
};

// What a part says that is not in the stream.
D3D12_GRAPHICS_PIPELINE_STATE_DESC defaults()
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
    for (D3D12_RENDER_TARGET_BLEND_DESC &one : desc.BlendState.RenderTarget)
        one = {FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL};
    desc.SampleMask = UINT_MAX, desc.SampleDesc.Count = 1;
    desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, desc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK, desc.RasterizerState.DepthClipEnable = TRUE;
    const D3D12_DEPTH_STENCILOP_DESC keep = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_ALWAYS};
    desc.DepthStencilState = {TRUE, D3D12_DEPTH_WRITE_MASK_ALL, D3D12_COMPARISON_FUNC_LESS, FALSE, D3D12_DEFAULT_STENCIL_READ_MASK, D3D12_DEFAULT_STENCIL_WRITE_MASK, keep, keep};
    return desc;
}
} // namespace

HRESULT Device::CreatePipelineState(const D3D12_PIPELINE_STATE_STREAM_DESC *from, REFIID iid, void **out)
{
    if (!from || !out || !from->pPipelineStateSubobjectStream || !from->SizeInBytes) return E_INVALIDARG;
    *out = nullptr;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = defaults();
    D3D12_COMPUTE_PIPELINE_STATE_DESC compute = {};
    UINT64 seen = 0;
    for (Stream stream(*from); stream.more(); stream.end_part()) {
        UINT type;
        if (!stream.type(&type) || type >= 64) return invalid("a pipeline state stream with a part that cannot be read");
        if (seen >> type & 1) return invalid("a pipeline state stream with two parts of type %u", type);
        seen |= 1ull << type;
        const char *lacking = nullptr;
        bool good = false;
        D3D12_SHADER_BYTECODE code = {};
        switch ((D3D12_PIPELINE_STATE_SUBOBJECT_TYPE)type) {
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE: good = stream.take(&desc.pRootSignature); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS: good = stream.take(&desc.VS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS: good = stream.take(&desc.PS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DS: good = stream.take(&desc.DS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_HS: good = stream.take(&desc.HS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_GS: good = stream.take(&desc.GS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_CS: good = stream.take(&compute.CS); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_STREAM_OUTPUT: good = stream.take(&desc.StreamOutput); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND: good = stream.take(&desc.BlendState); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK: good = stream.take(&desc.SampleMask); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER: good = stream.take(&desc.RasterizerState); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL: good = stream.take(&desc.DepthStencilState); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT: good = stream.take(&desc.InputLayout); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_IB_STRIP_CUT_VALUE: good = stream.take(&desc.IBStripCutValue); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY: good = stream.take(&desc.PrimitiveTopologyType); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS: {
            D3D12_RT_FORMAT_ARRAY formats = {};
            good = stream.take(&formats);
            std::copy(std::begin(formats.RTFormats), std::end(formats.RTFormats), desc.RTVFormats);
            desc.NumRenderTargets = formats.NumRenderTargets;
            break;
        }
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT: good = stream.take(&desc.DSVFormat); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC: good = stream.take(&desc.SampleDesc); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_NODE_MASK: good = stream.take(&desc.NodeMask); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_CACHED_PSO: good = stream.take(&desc.CachedPSO); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_FLAGS: good = stream.take(&desc.Flags); break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL1: {
            D3D12_DEPTH_STENCIL_DESC1 newer = {};
            good = stream.take(&newer);
            static_assert(offsetof(D3D12_DEPTH_STENCIL_DESC1, DepthBoundsTestEnable) == sizeof desc.DepthStencilState);
            memcpy(&desc.DepthStencilState, &newer, sizeof desc.DepthStencilState);
            if (newer.DepthBoundsTestEnable) lacking = "a depth bounds test";
            break;
        }
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VIEW_INSTANCING: {
            D3D12_VIEW_INSTANCING_DESC views = {};
            good = stream.take(&views);
            if (views.ViewInstanceCount) lacking = "view instancing";
            break;
        }
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_AS:
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_MS:
            good = stream.take(&code);
            if (code.pShaderBytecode) lacking = "a mesh shader in Direct3D 12";
            break;
        default: return invalid("a pipeline state stream with a part of type %u, which this device does not know", type);
        }
        if (!good) return invalid("a pipeline state stream that ends in its part of type %u", type);
        if (lacking) return unsupported(lacking);
    }
    if (compute.CS.pShaderBytecode) {
        if (desc.VS.pShaderBytecode) return invalid("a pipeline state stream with a vertex and a compute shader");
        compute.pRootSignature = desc.pRootSignature, compute.NodeMask = desc.NodeMask, compute.CachedPSO = desc.CachedPSO, compute.Flags = desc.Flags;
        return CreateComputePipelineState(&compute, iid, out);
    }
    if (desc.NumRenderTargets > D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT) return invalid("a pipeline state with %u render targets", desc.NumRenderTargets);
    return CreateGraphicsPipelineState(&desc, iid, out);
}

// -- ID3D12Device3 ------------------------------------------------------------

HRESULT Device::OpenExistingHeapFromAddress(const void *, REFIID, void **out) { return refuse("ID3D12Device3::OpenExistingHeapFromAddress", out); }
HRESULT Device::OpenExistingHeapFromFileMapping(HANDLE, REFIID, void **out) { return refuse("ID3D12Device3::OpenExistingHeapFromFileMapping", out); }

HRESULT Device::EnqueueMakeResident(D3D12_RESIDENCY_FLAGS, UINT count, ID3D12Pageable *const *objects, ID3D12Fence *fence, UINT64 value)
{
    if ((count && !objects) || !fence) return E_INVALIDARG;
    return fence->Signal(value); // everything already is resident
}

// -- ID3D12Device4 ------------------------------------------------------------

HRESULT Device::CreateCommandList1(UINT, D3D12_COMMAND_LIST_TYPE type, D3D12_COMMAND_LIST_FLAGS flags, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (type < D3D12_COMMAND_LIST_TYPE_DIRECT || type > D3D12_COMMAND_LIST_TYPE_COPY || flags) return invalid("a command list of type %d with flags %x", (int)type, (unsigned)flags);
    return hand_over(new_closed_list(this, type), iid, out);
}

HRESULT Device::CreateProtectedResourceSession(const D3D12_PROTECTED_RESOURCE_SESSION_DESC *, REFIID, void **out)
{
    return refuse("ID3D12Device4::CreateProtectedResourceSession", out);
}

HRESULT Device::CreateCommittedResource1(const D3D12_HEAP_PROPERTIES *heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state,
    const D3D12_CLEAR_VALUE *clear, ID3D12ProtectedResourceSession *session, REFIID iid, void **out)
{
    return session ? refuse("a protected resource", out) : CreateCommittedResource(heap, flags, desc, state, clear, iid, out);
}

HRESULT Device::CreateHeap1(const D3D12_HEAP_DESC *desc, ID3D12ProtectedResourceSession *session, REFIID iid, void **out)
{
    return session ? refuse("a protected heap", out) : CreateHeap(desc, iid, out);
}

HRESULT Device::CreateReservedResource1(const D3D12_RESOURCE_DESC *, D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE *, ID3D12ProtectedResourceSession *, REFIID, void **out)
{
    return refuse("ID3D12Device4::CreateReservedResource1", out);
}

D3D12_RESOURCE_ALLOCATION_INFO Device::GetResourceAllocationInfo(UINT visible, UINT count, const D3D12_RESOURCE_DESC *descs)
{
    return GetResourceAllocationInfo1(visible, count, descs, nullptr);
}

} // namespace kit12
