// The kit's Direct3D 12: Microsoft's interfaces on Vulkan (MoltenVK). NOTES.md in kit/third_party/d3d12 says why.
// This header has what every part shares: errors, the device and its Vulkan objects, and the base of all COM objects.
#ifndef KIT_D3D12_PRIVATE_H
#define KIT_D3D12_PRIVATE_H

#include <windows.h>
#include "d3d12.h"
#include "dxgi.h"
#include "kit_d3d12_host.h"

#define VK_USE_PLATFORM_METAL_EXT
#include <vulkan/vulkan.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace kit12 {

// -- Errors -------------------------------------------------------------------

void report(const char *format, ...) __attribute__((format(printf, 1, 2)));
// Says once what the program asked for and this layer does not have. Returns E_NOTIMPL.
HRESULT unsupported(const char *what);
// Says what is wrong with an argument. Returns E_INVALIDARG.
HRESULT invalid(const char *format, ...) __attribute__((format(printf, 1, 2)));
// The HRESULT for a Vulkan error, which it also reports.
HRESULT failed(VkResult result, const char *what);

// -- COM objects --------------------------------------------------------------

class PrivateData {
public:
    ~PrivateData();
    HRESULT get(REFGUID name, UINT *size, void *data);
    HRESULT set(REFGUID name, UINT size, const void *data);
    HRESULT set_interface(REFGUID name, const IUnknown *object);

private:
    struct Entry { GUID name; std::vector<uint8_t> bytes; IUnknown *object; };
    std::mutex mutex;
    std::vector<Entry> entries;
    Entry *find(REFGUID name);
};

// IUnknown and ID3D12Object for an object with the interfaces that answers() says yes to.
template <class Interface> class Object : public Interface {
public:
    virtual ~Object() = default;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!(iid == IID_IUnknown) && !(iid == IID_ID3D12Object) && !answers(iid)) return E_NOINTERFACE;
        AddRef();
        *out = static_cast<Interface *>(this);
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID name, UINT *size, void *data) override { return private_data.get(name, size, data); }
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID name, UINT size, const void *data) override { return private_data.set(name, size, data); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID name, const IUnknown *object) override { return private_data.set_interface(name, object); }
    HRESULT STDMETHODCALLTYPE SetName(LPCWSTR) override { return S_OK; } // only debuggers show it
    ULONG reference_count() const { return references; }

protected:
    virtual bool answers(REFIID iid) const = 0;
    std::atomic<ULONG> references{1};

private:
    PrivateData private_data;
};

class Device;

// An object made by a device, which it keeps alive.
template <class Interface> class Child : public Object<Interface> {
public:
    explicit Child(Device *owner);
    ~Child() override;
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID iid, void **out) override;
    Device *const device;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12DeviceChild || iid == __uuidof(Interface); }
};

// Gives a new object to the program: as the interface it asked for, or not at all.
template <class T> HRESULT hand_over(T *object, REFIID iid, void **out)
{
    HRESULT hr = out ? object->QueryInterface(iid, out) : S_FALSE;
    object->Release();
    return hr;
}

// -- Formats ------------------------------------------------------------------

struct Format {
    DXGI_FORMAT name;
    VkFormat vulkan;      // as a colour or data format
    VkFormat depth;       // for resources and views with depth, or VK_FORMAT_UNDEFINED
    uint8_t bytes;        // of one block
    uint8_t block;        // texels across and down one block
    char kind;            // 'n' normalised, 'f' float, 'u' uint, 'i' int, 's' sRGB, 't' typeless, 'd' depth
    VkImageAspectFlags aspect; // the part of a depth resource that a view with this format sees; 0 for colour
    VkComponentMapping swizzle;
};
const Format *format_of(DXGI_FORMAT name); // null when there is no such format here
inline UINT mip_size(UINT64 size, UINT mip) { UINT64 s = size >> mip; return s ? (UINT)s : 1; }

// -- Vulkan and the device ----------------------------------------------------

constexpr UINT DESCRIPTOR_STEP = 32;      // between the handles of neighbours
constexpr UINT DESCRIPTORS_PER_CHUNK = 1024;

struct Submission; // what one ExecuteCommandLists needs until the GPU has done it
struct Descriptor;
class DescriptorHeap;
class Queue;
struct Backing;

struct Samplers {
    std::mutex mutex;
    std::map<std::vector<uint32_t>, VkSampler> made;
};

constexpr UINT EMPTY_BUFFER = 0x10000; // bytes of zeros
// Stand-ins for descriptors the program left empty: Vulkan has no null descriptors here.
struct Nothing {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory buffer_memory = VK_NULL_HANDLE;
    VkBufferView texels = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    struct Picture { VkImage image; VkDeviceMemory memory; VkImageView view; };
    std::map<std::pair<VkImageViewType, bool>, Picture> pictures; // by kind, and whether multisampled
};

class Kept;

// The compute shaders that the layer has for itself (helpers/). All read two buffers and write a third.
struct Helpers {
    enum Which { SUM, COUNTED, HELPERS };
    static constexpr uint32_t NUMBERS = 6;
    ~Helpers();
    VkPipeline pipeline(Device *device, Which which); // null after an error
    VkDescriptorSetLayout set = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;

private:
    std::mutex mutex;
    VkDevice vulkan = VK_NULL_HANDLE;
    VkPipeline pipelines[HELPERS] = {};
};

class Device final : public Object<ID3D12Device4> {
public:
    static HRESULT create(IUnknown *adapter, Device **out);
    ~Device() override;
    ULONG STDMETHODCALLTYPE Release() override;

    UINT STDMETHODCALLTYPE GetNodeCount() override { return 1; }
    HRESULT STDMETHODCALLTYPE CreateCommandQueue(const D3D12_COMMAND_QUEUE_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE type, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateGraphicsPipelineState(const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateComputePipelineState(const D3D12_COMPUTE_PIPELINE_STATE_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateCommandList(UINT node, D3D12_COMMAND_LIST_TYPE type, ID3D12CommandAllocator *allocator,
        ID3D12PipelineState *state, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CheckFeatureSupport(D3D12_FEATURE feature, void *data, UINT size) override;
    HRESULT STDMETHODCALLTYPE CreateDescriptorHeap(const D3D12_DESCRIPTOR_HEAP_DESC *desc, REFIID iid, void **out) override;
    UINT STDMETHODCALLTYPE GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE type) override;
    HRESULT STDMETHODCALLTYPE CreateRootSignature(UINT node, const void *blob, SIZE_T size, REFIID iid, void **out) override;
    void STDMETHODCALLTYPE CreateConstantBufferView(const D3D12_CONSTANT_BUFFER_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CreateShaderResourceView(ID3D12Resource *resource, const D3D12_SHADER_RESOURCE_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CreateUnorderedAccessView(ID3D12Resource *resource, ID3D12Resource *counter,
        const D3D12_UNORDERED_ACCESS_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CreateRenderTargetView(ID3D12Resource *resource, const D3D12_RENDER_TARGET_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CreateDepthStencilView(ID3D12Resource *resource, const D3D12_DEPTH_STENCIL_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CreateSampler(const D3D12_SAMPLER_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE to) override;
    void STDMETHODCALLTYPE CopyDescriptors(UINT to_ranges, const D3D12_CPU_DESCRIPTOR_HANDLE *to, const UINT *to_sizes, UINT from_ranges,
        const D3D12_CPU_DESCRIPTOR_HANDLE *from, const UINT *from_sizes, D3D12_DESCRIPTOR_HEAP_TYPE type) override;
    void STDMETHODCALLTYPE CopyDescriptorsSimple(UINT count, D3D12_CPU_DESCRIPTOR_HANDLE to, D3D12_CPU_DESCRIPTOR_HANDLE from, D3D12_DESCRIPTOR_HEAP_TYPE type) override;
    D3D12_RESOURCE_ALLOCATION_INFO STDMETHODCALLTYPE GetResourceAllocationInfo(UINT visible, UINT count, const D3D12_RESOURCE_DESC *descs) override;
    D3D12_HEAP_PROPERTIES STDMETHODCALLTYPE GetCustomHeapProperties(UINT node, D3D12_HEAP_TYPE type) override;
    HRESULT STDMETHODCALLTYPE CreateCommittedResource(const D3D12_HEAP_PROPERTIES *heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc,
        D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE *clear, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateHeap(const D3D12_HEAP_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreatePlacedResource(ID3D12Heap *heap, UINT64 offset, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state,
        const D3D12_CLEAR_VALUE *clear, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateReservedResource(const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE *clear,
        REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateSharedHandle(ID3D12DeviceChild *object, const SECURITY_ATTRIBUTES *security, DWORD access, LPCWSTR name, HANDLE *out) override;
    HRESULT STDMETHODCALLTYPE OpenSharedHandle(HANDLE handle, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE OpenSharedHandleByName(LPCWSTR name, DWORD access, HANDLE *out) override;
    HRESULT STDMETHODCALLTYPE MakeResident(UINT, ID3D12Pageable *const *) override { return S_OK; } // everything always is
    HRESULT STDMETHODCALLTYPE Evict(UINT, ID3D12Pageable *const *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateFence(UINT64 value, D3D12_FENCE_FLAGS flags, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE GetDeviceRemovedReason() override { return removed; }
    void STDMETHODCALLTYPE GetCopyableFootprints(const D3D12_RESOURCE_DESC *desc, UINT first, UINT count, UINT64 base,
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT *layouts, UINT *rows, UINT64 *row_sizes, UINT64 *total) override;
    HRESULT STDMETHODCALLTYPE CreateQueryHeap(const D3D12_QUERY_HEAP_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE SetStablePowerState(BOOL) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateCommandSignature(const D3D12_COMMAND_SIGNATURE_DESC *desc, ID3D12RootSignature *root, REFIID iid, void **out) override;
    void STDMETHODCALLTYPE GetResourceTiling(ID3D12Resource *resource, UINT *tiles, D3D12_PACKED_MIP_INFO *packed, D3D12_TILE_SHAPE *shape,
        UINT *count, UINT first, D3D12_SUBRESOURCE_TILING *tilings) override;
    LUID STDMETHODCALLTYPE GetAdapterLuid() override { return luid; }
    // ID3D12Device1 to 4, in d3d12_newer.cpp.
    HRESULT STDMETHODCALLTYPE CreatePipelineLibrary(const void *blob, SIZE_T size, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE SetEventOnMultipleFenceCompletion(ID3D12Fence *const *fences, const UINT64 *values, UINT count, D3D12_MULTIPLE_FENCE_WAIT_FLAGS flags, HANDLE event) override;
    HRESULT STDMETHODCALLTYPE SetResidencyPriority(UINT count, ID3D12Pageable *const *objects, const D3D12_RESIDENCY_PRIORITY *priorities) override;
    HRESULT STDMETHODCALLTYPE CreatePipelineState(const D3D12_PIPELINE_STATE_STREAM_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE OpenExistingHeapFromAddress(const void *address, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE OpenExistingHeapFromFileMapping(HANDLE mapping, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE EnqueueMakeResident(D3D12_RESIDENCY_FLAGS flags, UINT count, ID3D12Pageable *const *objects, ID3D12Fence *fence, UINT64 value) override;
    HRESULT STDMETHODCALLTYPE CreateCommandList1(UINT node, D3D12_COMMAND_LIST_TYPE type, D3D12_COMMAND_LIST_FLAGS flags, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateProtectedResourceSession(const D3D12_PROTECTED_RESOURCE_SESSION_DESC *desc, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateCommittedResource1(const D3D12_HEAP_PROPERTIES *heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc,
        D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE *clear, ID3D12ProtectedResourceSession *session, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateHeap1(const D3D12_HEAP_DESC *desc, ID3D12ProtectedResourceSession *session, REFIID iid, void **out) override;
    HRESULT STDMETHODCALLTYPE CreateReservedResource1(const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE *clear,
        ID3D12ProtectedResourceSession *session, REFIID iid, void **out) override;
    D3D12_RESOURCE_ALLOCATION_INFO STDMETHODCALLTYPE GetResourceAllocationInfo1(UINT visible, UINT count, const D3D12_RESOURCE_DESC *descs,
        D3D12_RESOURCE_ALLOCATION_INFO1 *each) override;

    // Memory for a buffer or image, bound to it. mapped is null for memory only the GPU sees.
    // for_program: the program will see it, and one of 32 bits can only reach its own memory.
    VkResult give_memory(VkBuffer buffer, VkImage image, bool shared, VkDeviceMemory *memory, void **mapped, bool for_program = true);
    VkSampler sampler(const VkSamplerCreateInfo &info);
    HRESULT adapter_interface(REFIID iid, void **out);

    // Buffers by the addresses that the program sees.
    UINT64 take_address(Backing *backing, UINT64 size);
    void give_address(UINT64 address);
    Backing *at_address(UINT64 address, UINT64 *offset);

    // Descriptor handles are numbers of 32 bits, also for the CPU, so that converted programs can hold them.
    UINT64 take_slots(DescriptorHeap *heap, UINT count);
    void give_slots(UINT64 first, UINT count);
    Descriptor *descriptor(UINT64 handle);

    // Destroys something once the GPU has done all that was handed in before.
    void retire(std::function<void()> destroy);
    void collect(bool all = false);
    // Work that must go before the next command lists: new images and buffers are made ready there.
    // about is the Vulkan object it is for, so that forget() can take it back when that object goes first.
    void before_next(void *about, std::function<void(VkCommandBuffer)> work);
    void forget(void *about);
    void do_first_work(); // hands it to Vulkan at once, before what any queue still holds back

    Submission *take_submission();
    void give_submission(Submission *submission);

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice vulkan = VK_NULL_HANDLE;
    VkQueue vulkan_queue = VK_NULL_HANDLE; // all queues of the program share it
    std::mutex vulkan_queue_mutex;
    uint32_t family = 0;
    VkPhysicalDeviceLimits limits = {};
    VkPhysicalDeviceMemoryProperties memory = {};
    PFN_vkGetMemoryHostPointerPropertiesEXT host_pointer_properties = nullptr;
    PFN_vkGetCalibratedTimestampsEXT calibrated_timestamps = nullptr;
    VkPipelineCache pipeline_cache = VK_NULL_HANDLE;
    std::unique_ptr<Kept> kept; // the cache on disk
    Nothing nothing;
    std::unique_ptr<Helpers> helpers_made{new Helpers};
    Helpers &helpers = *helpers_made;
    Samplers samplers;
    std::atomic<HRESULT> removed{S_OK};
    // What the pictures so far were made of, for KIT_TRACE. A pass and a command buffer cost time however little they draw.
    struct Counts { std::atomic<UINT64> submits, passes, again, clears, barriers, dispatches, draws, pipelines; } counts{};
    std::mutex queues_mutex;
    std::vector<Queue *> queues;

protected:
    bool answers(REFIID iid) const override;

private:
    HRESULT open(IUnknown *adapter);
    HRESULT make_nothing();
    HRESULT placed(const D3D12_HEAP_PROPERTIES &heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state,
        const D3D12_CLEAR_VALUE *clear, REFIID iid, void **out);

    IUnknown *adapter = nullptr;
    LUID luid = {};
    std::mutex address_mutex;
    std::map<UINT64, std::pair<UINT64, Backing *>> addresses; // start: size, buffer
    UINT64 next_address = 0x100000000ull;
    std::mutex slot_mutex;
    std::unique_ptr<std::atomic<DescriptorHeap *>[]> chunks;
    struct Retired { std::vector<std::pair<Queue *, UINT64>> after; UINT64 after_first; std::function<void()> destroy; };
    std::mutex retired_mutex;
    std::vector<Retired> retired;
    std::mutex first_mutex;
    std::vector<std::pair<void *, std::function<void(VkCommandBuffer)>>> first_work;
    UINT64 first_done();
    std::atomic<UINT64> first_given{0};
    struct Sent { Submission *submission; VkFence fence; };
    std::deque<Sent> first_sent;
    std::mutex submission_mutex;
    std::vector<Submission *> submissions;
};

template <class Interface> Child<Interface>::Child(Device *owner) : device(owner) { device->AddRef(); }
template <class Interface> Child<Interface>::~Child() { device->Release(); }
template <class Interface> HRESULT Child<Interface>::GetDevice(REFIID iid, void **out) { return device->QueryInterface(iid, out); }

// Everything written before is seen by everything after.
void full_barrier(VkCommandBuffer commands);

constexpr uint32_t QUERIES_IN_POOL = 256;
class QueryHeap;
// A time that the GPU has taken, for its heap; or, with a count, times of a heap for a place in memory.
struct TimeWork { QueryHeap *heap; UINT first, count; uint32_t query; uint8_t *to; };

struct Submission {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    std::vector<VkDescriptorPool> descriptor_pools;
    size_t pools_used = 0;
    // What has to be done before commands: the GPU does these, and when it has, the CPU does then.
    struct Step { VkCommandBuffer commands; std::function<void()> then; };
    std::vector<Step> steps;
    struct Queries { std::vector<VkQueryPool> pools; uint32_t used = 0; } queries[2]; // of samples, and of times
    std::vector<TimeWork> times; // for when the GPU has done all, in order
    struct Block { VkBuffer buffer; VkDeviceMemory memory; uint8_t *mapped; VkDeviceSize size, used; };
    std::vector<Block> scratch;

    void start_over(VkDevice vulkan); // the GPU has done all of it
    void destroy(VkDevice vulkan);
    void split(VkDevice vulkan, std::function<void()> then); // what is recorded from here on waits for that
    void settle_times(VkDevice vulkan);
};
// A piece of memory that lives as long as the submission, for the layer's own work.
struct Scratch { VkBuffer buffer; VkDeviceSize offset; uint8_t *mapped; };
bool take_scratch(Device *device, Submission *submission, VkDeviceSize size, Scratch *out);
// A descriptor set that lives as long as the submission.
VkDescriptorSet take_set(Device *device, Submission *submission, VkDescriptorSetLayout layout);

void free_memory(Device *device, VkDeviceMemory memory);
// Gets a new image ready for use before the next command lists.
void prepare_image(Device *device, VkImage image, VkImageAspectFlags aspect);
// And fills it with zeros, as Windows does. format gives the size of its blocks.
void zero_image(Device *device, VkImage image, VkFormat name, VkImageAspectFlags aspect, const Format *format, VkExtent3D size, uint32_t mips, uint32_t layers);

HRESULT make_blob(const void *data, size_t size, ID3DBlob **out);

} // namespace kit12
#endif
