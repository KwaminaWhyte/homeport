// The kit's Direct3D 12: resources, heaps, descriptors, root signatures and pipelines.
#ifndef KIT_D3D12_OBJECTS_H
#define KIT_D3D12_OBJECTS_H

#include "d3d12_private.h"

namespace kit12 {

// -- Resources ----------------------------------------------------------------

struct ViewKey {
    VkFormat format;
    VkImageViewType type;
    VkImageAspectFlags aspect;
    uint32_t mip, mips, layer, layers;
    VkComponentMapping swizzle;
};

// The Vulkan side of a resource. Descriptors and command lists point at it, and it is never freed, only used again with
// another serial number: a heap may hold descriptors of resources that are gone, as long as no shader uses them.
struct Backing {
    std::atomic<uint32_t> serial{1};
    bool alive = false;
    D3D12_RESOURCE_DESC desc = {};
    const Format *format = nullptr;
    VkBuffer buffer = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkFormat image_format = VK_FORMAT_UNDEFINED;
    VkImageAspectFlags aspect = 0;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    UINT64 address = 0;
    void *mapped = nullptr;
    std::mutex mutex;
    std::vector<std::pair<ViewKey, VkImageView>> views;
    std::map<std::tuple<VkFormat, UINT64, UINT64>, VkBufferView> texel_views;

    bool is_buffer() const { return desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER; }
    UINT mips() const { return desc.MipLevels; }
    UINT layers() const { return desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D ? 1 : desc.DepthOrArraySize; }
    VkImageView view(Device *device, const ViewKey &key);
    VkBufferView texels(Device *device, VkFormat format, UINT64 offset, UINT64 size);
};

// A resource's desc with what Windows fills in for zeros, or an error.
HRESULT complete_desc(const D3D12_RESOURCE_DESC &from, D3D12_RESOURCE_DESC *to);
VkFormat image_format_of(const D3D12_RESOURCE_DESC &desc);

class Resource final : public Child<ID3D12Resource> {
public:
    static HRESULT create(Device *device, const D3D12_HEAP_PROPERTIES &heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC &desc, Resource **out);
    ~Resource() override;
    HRESULT STDMETHODCALLTYPE Map(UINT subresource, const D3D12_RANGE *read, void **data) override;
    void STDMETHODCALLTYPE Unmap(UINT subresource, const D3D12_RANGE *written) override;
    D3D12_RESOURCE_DESC STDMETHODCALLTYPE GetDesc() override { return backing->desc; }
    D3D12_GPU_VIRTUAL_ADDRESS STDMETHODCALLTYPE GetGPUVirtualAddress() override { return backing->address; }
    HRESULT STDMETHODCALLTYPE WriteToSubresource(UINT subresource, const D3D12_BOX *box, const void *data, UINT row_pitch, UINT slice_pitch) override;
    HRESULT STDMETHODCALLTYPE ReadFromSubresource(void *data, UINT row_pitch, UINT slice_pitch, UINT subresource, const D3D12_BOX *box) override;
    HRESULT STDMETHODCALLTYPE GetHeapProperties(D3D12_HEAP_PROPERTIES *properties, D3D12_HEAP_FLAGS *flags) override;

    Backing *const backing;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }

private:
    Resource(Device *owner, Backing *from) : Child(owner), backing(from) {}
    HRESULT make_buffer(bool shared);
    HRESULT make_image();
    D3D12_HEAP_PROPERTIES heap = {};
    D3D12_HEAP_FLAGS heap_flags = D3D12_HEAP_FLAG_NONE;
};

class Heap final : public Child<ID3D12Heap> {
public:
    Heap(Device *owner, const D3D12_HEAP_DESC &from) : Child(owner), desc(from) {}
    D3D12_HEAP_DESC STDMETHODCALLTYPE GetDesc() override { return desc; }
    const D3D12_HEAP_DESC desc;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }
};

// -- Descriptors --------------------------------------------------------------

enum class Seen : uint8_t { nothing, constants, raw_buffer, typed_buffer, image, sampler, target, depth };

struct Descriptor {
    Seen seen;
    bool written;       // it is for writing: an unordered access view
    bool multisampled;
    char kind;          // what a target's format holds, as in Format
    uint8_t depth_flags; // D3D12_DSV_FLAGS
    VkImageViewType type;
    uint32_t serial, counter_serial;
    Backing *backing, *counter; // the backing of both is checked with the serial number before use
    union {
        struct { UINT64 offset, size; UINT64 counter_offset; } buffer;
        struct { uint32_t mip, layer, layers; VkImageAspectFlags aspect; } image;
    };
    union {
        VkImageView view;
        VkBufferView texels;
        VkSampler sampler;
    };
    VkFormat format;

    Backing *live() const { return backing && backing->serial == serial ? backing : nullptr; }
    Backing *live_counter() const { return counter && counter->serial == counter_serial ? counter : nullptr; }
};

class DescriptorHeap final : public Child<ID3D12DescriptorHeap> {
public:
    DescriptorHeap(Device *owner, const D3D12_DESCRIPTOR_HEAP_DESC &from) : Child(owner), desc(from), slots(from.NumDescriptors) {}
    ~DescriptorHeap() override { if (first) device->give_slots(first, desc.NumDescriptors); }
    D3D12_DESCRIPTOR_HEAP_DESC STDMETHODCALLTYPE GetDesc() override { return desc; }
    D3D12_CPU_DESCRIPTOR_HANDLE STDMETHODCALLTYPE GetCPUDescriptorHandleForHeapStart() override { return {(SIZE_T)first}; }
    D3D12_GPU_DESCRIPTOR_HANDLE STDMETHODCALLTYPE GetGPUDescriptorHandleForHeapStart() override
    {
        return {desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE ? first : 0};
    }
    const D3D12_DESCRIPTOR_HEAP_DESC desc;
    std::vector<Descriptor> slots;
    UINT64 first = 0; // the handle of the first slot

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }
};

VkSamplerCreateInfo sampler_info(const D3D12_SAMPLER_DESC &desc);

// -- Root signatures ----------------------------------------------------------

struct RootRange {
    D3D12_DESCRIPTOR_RANGE_TYPE type;
    UINT count, base, space; // count is UINT_MAX without a bound
    UINT offset;             // from the start of the table
};
struct RootParameter {
    D3D12_ROOT_PARAMETER_TYPE type;
    D3D12_SHADER_VISIBILITY visibility;
    UINT base = 0, space = 0;  // of root constants and root descriptors
    UINT words = 0, first_word = 0; // of root constants, among all of them
    std::vector<RootRange> ranges;
};
struct RootLayout {
    D3D12_ROOT_SIGNATURE_FLAGS flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;
    std::vector<RootParameter> parameters;
    std::vector<D3D12_STATIC_SAMPLER_DESC> samplers;
    UINT words = 0; // of all root constants
};
// Reads a root signature that D3D12SerializeRootSignature or a shader compiler made. The blob may be a whole shader.
HRESULT read_root_signature(const void *blob, size_t size, D3D_ROOT_SIGNATURE_VERSION *version, RootLayout *out);

class RootSignature final : public Child<ID3D12RootSignature> {
public:
    RootSignature(Device *owner, RootLayout from) : Child(owner), layout(std::move(from)) {}
    const RootLayout layout;
};

// Results of queries, 8 bytes for each, in d3d12_query.cpp.
class QueryHeap final : public Child<ID3D12QueryHeap> {
public:
    QueryHeap(Device *owner, const D3D12_QUERY_HEAP_DESC &from) : Child(owner), desc(from) {}
    ~QueryHeap() override;
    HRESULT open();
    bool of_times() const { return desc.Type != D3D12_QUERY_HEAP_TYPE_OCCLUSION; }
    const D3D12_QUERY_HEAP_DESC desc;
    VkBuffer buffer = VK_NULL_HANDLE; // counts of samples
    std::vector<UINT64> times;        // the CPU's: see TimeWork

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }

private:
    VkDeviceMemory memory = VK_NULL_HANDLE;
};

// What one command in a buffer holds. Those that also change the root arguments or the vertex buffers are refused when they are made.
class CommandSignature final : public Child<ID3D12CommandSignature> {
public:
    CommandSignature(Device *owner, D3D12_INDIRECT_ARGUMENT_TYPE of, UINT bytes) : Child(owner), kind(of), stride(bytes) {}
    static UINT size_of(D3D12_INDIRECT_ARGUMENT_TYPE kind) // 0 for what is not done
    {
        return kind == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW ? sizeof(D3D12_DRAW_ARGUMENTS) : kind == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED ? sizeof(D3D12_DRAW_INDEXED_ARGUMENTS)
            : kind == D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH ? sizeof(D3D12_DISPATCH_ARGUMENTS) : 0;
    }
    const D3D12_INDIRECT_ARGUMENT_TYPE kind;
    const UINT stride;
};

// -- Pipelines ----------------------------------------------------------------

// Where the program's data for one register comes from.
struct Source {
    enum What : uint8_t { missing, table, root, fixed } what = missing;
    UINT parameter = 0;
    UINT offset = 0;          // into the table
    VkSampler sampler = VK_NULL_HANDLE; // of a static sampler
};
enum : uint32_t { TABLE_SET, SAMPLER_SET, ROOT_SET, SET_COUNT };
struct Binding {
    uint32_t set, number;
    VkDescriptorType type;
    VkShaderStageFlags stages;
    VkImageViewType view;     // that the shader reads through
    bool multisampled, counter;
    std::vector<Source> sources; // one for each element
};
struct Stage {
    VkShaderStageFlagBits stage;
    std::vector<uint32_t> code;
    UINT patch_corners = 0, patch_offset = 0; // of a hull shader: the corners it reads, and where what it says of the whole patch begins
};
// Which vertex input goes to which location: found while the vertex shader is translated.
struct VertexInput { std::string name; UINT index, location; };

struct ShaderOptions { bool dual_source = false; UINT samples = 1; UINT patch_offset = 0; bool places = true; }; // places: what it writes as the position is drawn there
// Turns DXBC or DXIL into SPIR-V and adds what it reads to bindings.
HRESULT translate_shader(Device *device, const D3D12_SHADER_BYTECODE &code, VkShaderStageFlagBits stage, const RootLayout &root,
    const ShaderOptions &options, Stage *out, std::vector<Binding> *bindings, std::vector<VertexInput> *inputs);

struct TargetKey {
    VkFormat colours[D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    VkFormat depth = VK_FORMAT_UNDEFINED;
    uint32_t count = 0;
    bool operator<(const TargetKey &other) const
    {
        int c = memcmp(colours, other.colours, sizeof colours);
        return c ? c < 0 : std::tie(depth, count) < std::tie(other.depth, other.count);
    }
};

class Pipeline final : public Child<ID3D12PipelineState> {
public:
    static HRESULT create(Device *device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC &desc, Pipeline **out);
    static HRESULT create(Device *device, const D3D12_COMPUTE_PIPELINE_STATE_DESC &desc, Pipeline **out);
    ~Pipeline() override;
    HRESULT STDMETHODCALLTYPE GetCachedBlob(ID3DBlob **blob) override;
    // The pipeline for the targets that are really bound. Null after an error.
    VkPipeline for_targets(const TargetKey &targets);

    const bool compute;
    std::vector<Binding> bindings;
    VkDescriptorSetLayout sets[SET_COUNT] = {};
    bool set_used[SET_COUNT] = {};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    UINT root_words = 0;
    UINT target_count = 0;
    bool uses_depth = false;
    uint32_t vertex_slots = 0; // a bit for each input slot it reads
    D3D12_PRIMITIVE_TOPOLOGY_TYPE topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_UNDEFINED;
    UINT patch_corners = 0; // that its hull shader reads

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }

private:
    Pipeline(Device *owner, bool is_compute) : Child(owner), compute(is_compute) {}
    HRESULT root_from(ID3D12RootSignature *root, const D3D12_SHADER_BYTECODE &shader, RootLayout *out);
    HRESULT add_stage(const D3D12_SHADER_BYTECODE &code, VkShaderStageFlagBits stage, const RootLayout &root, const ShaderOptions &options,
        std::vector<VertexInput> *inputs = nullptr, Stage *out = nullptr);
    HRESULT make_layout(const RootLayout &root);
    HRESULT set_graphics_state(const D3D12_GRAPHICS_PIPELINE_STATE_DESC &desc, const std::vector<VertexInput> &inputs);

    struct Module { VkShaderStageFlagBits stage; VkShaderModule module; };
    std::vector<Module> modules;
    std::mutex mutex;
    std::map<TargetKey, VkPipeline> made;
    // The fixed state, as Vulkan wants it.
    std::vector<VkVertexInputBindingDescription> vertex_bindings;
    std::vector<VkVertexInputAttributeDescription> vertex_attributes;
    std::vector<VkVertexInputBindingDivisorDescription> vertex_divisors;
    VkPipelineRasterizationStateCreateInfo raster = {};
    VkPipelineDepthStencilStateCreateInfo depth_stencil = {};
    VkPipelineColorBlendAttachmentState blends[D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    uint32_t sample_mask = UINT32_MAX;
    bool alpha_to_coverage = false, restart = false;
};

} // namespace kit12
#endif
