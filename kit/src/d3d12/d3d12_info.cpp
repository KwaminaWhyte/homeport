// What the device can do, what it refuses to make, and the calls that d3d12.dll exports.
#include "d3d12_objects.h"

#include <algorithm>
#include <d3d12sdklayers.h>

namespace kit12 {

template <class Data> static Data *data_of(void *data, UINT size) { return size == sizeof(Data) ? static_cast<Data *>(data) : nullptr; }

template <class Data> static HRESULT none_of(void *data, UINT size)
{
    Data *to = data_of<Data>(data, size);
    if (!to) return E_INVALIDARG;
    *to = {};
    return S_OK;
}

// Loads from a view for writing, through a shader that does not say the format.
static bool loads_typed(VkPhysicalDevice physical, VkFormat name, bool texture)
{
    VkFormatProperties3 more = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
    VkFormatProperties2 properties = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, &more};
    if (name) vkGetPhysicalDeviceFormatProperties2(physical, name, &properties);
    return (texture ? more.optimalTilingFeatures : more.bufferFeatures) & VK_FORMAT_FEATURE_2_STORAGE_READ_WITHOUT_FORMAT_BIT;
}

// The formats that Direct3D promises all together, beside those with one channel of 32 bits.
static bool loads_all_typed(VkPhysicalDevice physical)
{
    static const VkFormat all[] = {VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32G32B32A32_UINT, VK_FORMAT_R32G32B32A32_SINT, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R16G16B16A16_UINT,
        VK_FORMAT_R16G16B16A16_SINT, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UINT, VK_FORMAT_R8G8B8A8_SINT, VK_FORMAT_R16_SFLOAT, VK_FORMAT_R16_UINT, VK_FORMAT_R16_SINT,
        VK_FORMAT_R8_UNORM, VK_FORMAT_R8_UINT, VK_FORMAT_R8_SINT};
    return std::all_of(std::begin(all), std::end(all), [&](VkFormat name) { return loads_typed(physical, name, true) && loads_typed(physical, name, false); });
}

static HRESULT format_support(VkPhysicalDevice physical, D3D12_FEATURE_DATA_FORMAT_SUPPORT *data)
{
    const Format *format = format_of(data->Format);
    data->Support1 = D3D12_FORMAT_SUPPORT1_NONE, data->Support2 = D3D12_FORMAT_SUPPORT2_NONE;
    if (!format) return E_FAIL; // Windows says this of a format that the GPU does not know
    UINT can = 0, more = 0;
    auto properties_of = [&](VkFormat name) {
        VkFormatProperties properties = {};
        if (name) vkGetPhysicalDeviceFormatProperties(physical, name, &properties);
        return properties;
    };
    VkFormatProperties colour = properties_of(format->vulkan), depth = properties_of(format->depth);
    VkFormatFeatureFlags image = colour.optimalTilingFeatures, buffer = colour.bufferFeatures;
    if (format->name == DXGI_FORMAT_UNKNOWN) can |= D3D12_FORMAT_SUPPORT1_BUFFER;
    if (buffer & VK_FORMAT_FEATURE_UNIFORM_TEXEL_BUFFER_BIT) can |= D3D12_FORMAT_SUPPORT1_BUFFER;
    if (buffer & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) can |= D3D12_FORMAT_SUPPORT1_IA_VERTEX_BUFFER;
    if (format->name == DXGI_FORMAT_R16_UINT || format->name == DXGI_FORMAT_R32_UINT) can |= D3D12_FORMAT_SUPPORT1_IA_INDEX_BUFFER;
    VkFormatFeatureFlags seen = format->kind == 'd' ? 0 : image | (format->aspect ? depth.optimalTilingFeatures : 0);
    if (format->kind == 't') {
        if (image || depth.optimalTilingFeatures)
            can |= D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_TEXTURECUBE | D3D12_FORMAT_SUPPORT1_MIP | D3D12_FORMAT_SUPPORT1_CAST_WITHIN_BIT_LAYOUT |
                (image ? D3D12_FORMAT_SUPPORT1_TEXTURE3D : 0);
        seen = image = 0;
    }
    if (seen & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) {
        can |= D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_TEXTURECUBE | D3D12_FORMAT_SUPPORT1_SHADER_LOAD | D3D12_FORMAT_SUPPORT1_MIP | D3D12_FORMAT_SUPPORT1_SHADER_GATHER;
        if (format->block == 1 && !format->aspect) can |= D3D12_FORMAT_SUPPORT1_TEXTURE1D;
        if (!format->aspect || format->vulkan) can |= D3D12_FORMAT_SUPPORT1_TEXTURE3D;
        if (seen & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) can |= D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE;
        if (format->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) can |= D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE_COMPARISON | D3D12_FORMAT_SUPPORT1_SHADER_GATHER_COMPARISON;
    }
    if ((image & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT) && format->name != DXGI_FORMAT_A8_UNORM) {
        can |= D3D12_FORMAT_SUPPORT1_RENDER_TARGET | D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RENDERTARGET | D3D12_FORMAT_SUPPORT1_MULTISAMPLE_LOAD;
        if (image & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT) can |= D3D12_FORMAT_SUPPORT1_BLENDABLE;
        if (format->kind != 'u' && format->kind != 'i') can |= D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RESOLVE;
        switch (format->name) {
        case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
        case DXGI_FORMAT_R10G10B10A2_UNORM: case DXGI_FORMAT_R16G16B16A16_FLOAT: can |= D3D12_FORMAT_SUPPORT1_DISPLAY; break;
        default: break;
        }
    }
    if (format->kind == 'd' && (depth.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
        can |= D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL | D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_TEXTURECUBE | D3D12_FORMAT_SUPPORT1_MIP | D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RENDERTARGET;
    if (image & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) {
        bool words = format->name == DXGI_FORMAT_R32_UINT || format->name == DXGI_FORMAT_R32_SINT;
        can |= D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW;
        more |= D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE;
        if (words || format->name == DXGI_FORMAT_R32_FLOAT || loads_typed(physical, format->vulkan, true)) more |= D3D12_FORMAT_SUPPORT2_UAV_TYPED_LOAD;
        if (words && (image & VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT))
            more |= D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_ADD | D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_BITWISE_OPS | D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_COMPARE_STORE_OR_COMPARE_EXCHANGE |
                D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_EXCHANGE |
                (format->kind == 'i' ? D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_SIGNED_MIN_OR_MAX : D3D12_FORMAT_SUPPORT2_UAV_ATOMIC_UNSIGNED_MIN_OR_MAX);
    }
    data->Support1 = (D3D12_FORMAT_SUPPORT1)can, data->Support2 = (D3D12_FORMAT_SUPPORT2)more;
    return can ? S_OK : E_FAIL;
}

HRESULT Device::CheckFeatureSupport(D3D12_FEATURE feature, void *data, UINT size)
{
    if (!data) return E_INVALIDARG;
    switch (feature) {
    case D3D12_FEATURE_D3D12_OPTIONS: {
        auto *to = data_of<D3D12_FEATURE_DATA_D3D12_OPTIONS>(data, size);
        if (!to) return E_INVALIDARG;
        *to = {}; // what is not named here is not there
        to->TypedUAVLoadAdditionalFormats = loads_all_typed(physical);
        to->ResourceBindingTier = D3D12_RESOURCE_BINDING_TIER_1;
        to->MaxGPUVirtualAddressBitsPerResource = 32;
        to->ResourceHeapTier = D3D12_RESOURCE_HEAP_TIER_2;
        return S_OK;
    }
    case D3D12_FEATURE_ARCHITECTURE: {
        auto *to = data_of<D3D12_FEATURE_DATA_ARCHITECTURE>(data, size);
        if (!to || to->NodeIndex) return E_INVALIDARG;
        to->TileBasedRenderer = to->UMA = to->CacheCoherentUMA = TRUE;
        return S_OK;
    }
    case D3D12_FEATURE_ARCHITECTURE1: {
        auto *to = data_of<D3D12_FEATURE_DATA_ARCHITECTURE1>(data, size);
        if (!to || to->NodeIndex) return E_INVALIDARG;
        to->TileBasedRenderer = to->UMA = to->CacheCoherentUMA = TRUE, to->IsolatedMMU = FALSE;
        return S_OK;
    }
    case D3D12_FEATURE_FEATURE_LEVELS: {
        auto *to = data_of<D3D12_FEATURE_DATA_FEATURE_LEVELS>(data, size);
        if (!to || !to->NumFeatureLevels || !to->pFeatureLevelsRequested) return E_INVALIDARG;
        for (UINT i = 0; i < to->NumFeatureLevels; ++i)
            if (to->pFeatureLevelsRequested[i] == D3D_FEATURE_LEVEL_11_0) return to->MaxSupportedFeatureLevel = D3D_FEATURE_LEVEL_11_0, S_OK;
        return DXGI_ERROR_UNSUPPORTED;
    }
    case D3D12_FEATURE_FORMAT_SUPPORT: {
        auto *to = data_of<D3D12_FEATURE_DATA_FORMAT_SUPPORT>(data, size);
        return to ? format_support(physical, to) : E_INVALIDARG;
    }
    case D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS: {
        auto *to = data_of<D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS>(data, size);
        if (!to) return E_INVALIDARG;
        const Format *format = format_of(to->Format);
        VkFormat name = !format ? VK_FORMAT_UNDEFINED : format->kind == 'd' ? format->depth : format->vulkan;
        to->NumQualityLevels = 0;
        if (!name || !to->SampleCount) return E_FAIL;
        VkImageFormatProperties can = {};
        VkImageUsageFlags usage = format->kind == 'd' ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        VkResult result = vkGetPhysicalDeviceImageFormatProperties(physical, name, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, usage, 0, &can);
        bool power = !(to->SampleCount & (to->SampleCount - 1));
        if (!result && power && ((can.sampleCounts & to->SampleCount) || to->SampleCount == 1)) to->NumQualityLevels = 1;
        return S_OK;
    }
    case D3D12_FEATURE_FORMAT_INFO: {
        auto *to = data_of<D3D12_FEATURE_DATA_FORMAT_INFO>(data, size);
        const Format *format = to ? format_of(to->Format) : nullptr;
        if (!format) return E_INVALIDARG;
        to->PlaneCount = format->depth == VK_FORMAT_D32_SFLOAT_S8_UINT ? 2 : 1;
        return S_OK;
    }
    case D3D12_FEATURE_GPU_VIRTUAL_ADDRESS_SUPPORT: {
        auto *to = data_of<D3D12_FEATURE_DATA_GPU_VIRTUAL_ADDRESS_SUPPORT>(data, size);
        if (!to) return E_INVALIDARG;
        to->MaxGPUVirtualAddressBitsPerResource = 32, to->MaxGPUVirtualAddressBitsPerProcess = 40;
        return S_OK;
    }
    case D3D12_FEATURE_SHADER_MODEL: {
        auto *to = data_of<D3D12_FEATURE_DATA_SHADER_MODEL>(data, size);
        if (!to || to->HighestShaderModel < D3D_SHADER_MODEL_5_1) return E_INVALIDARG;
        to->HighestShaderModel = std::min(to->HighestShaderModel, D3D_SHADER_MODEL_6_0);
        return S_OK;
    }
    case D3D12_FEATURE_ROOT_SIGNATURE: {
        auto *to = data_of<D3D12_FEATURE_DATA_ROOT_SIGNATURE>(data, size);
        if (!to || to->HighestVersion < D3D_ROOT_SIGNATURE_VERSION_1_0) return E_INVALIDARG;
        to->HighestVersion = std::min(to->HighestVersion, D3D_ROOT_SIGNATURE_VERSION_1_1);
        return S_OK;
    }
    case D3D12_FEATURE_D3D12_OPTIONS1: {
        auto *to = data_of<D3D12_FEATURE_DATA_D3D12_OPTIONS1>(data, size);
        if (!to) return E_INVALIDARG;
        *to = {};
        return S_OK;
    }
    // What came with the interfaces up to ID3D12Device4. None of it is here.
    case D3D12_FEATURE_D3D12_OPTIONS2: return none_of<D3D12_FEATURE_DATA_D3D12_OPTIONS2>(data, size);
    case D3D12_FEATURE_D3D12_OPTIONS3: return none_of<D3D12_FEATURE_DATA_D3D12_OPTIONS3>(data, size);
    case D3D12_FEATURE_D3D12_OPTIONS4: return none_of<D3D12_FEATURE_DATA_D3D12_OPTIONS4>(data, size);
    case D3D12_FEATURE_EXISTING_HEAPS: return none_of<D3D12_FEATURE_DATA_EXISTING_HEAPS>(data, size);
    case D3D12_FEATURE_SHADER_CACHE: return none_of<D3D12_FEATURE_DATA_SHADER_CACHE>(data, size);
    default:
        return E_INVALIDARG; // as a Windows that is older than the question answers
    }
}

// -- What is refused ----------------------------------------------------------

static HRESULT refuse(const char *what, void **out)
{
    if (out) *out = nullptr;
    return unsupported(what);
}

HRESULT Device::CreateCommandSignature(const D3D12_COMMAND_SIGNATURE_DESC *desc, ID3D12RootSignature *root, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (!desc || !desc->NumArgumentDescs || !desc->pArgumentDescs) return invalid("CreateCommandSignature without arguments");
    const UINT size = desc->NumArgumentDescs == 1 ? CommandSignature::size_of(desc->pArgumentDescs[0].Type) : 0;
    if (!size) return refuse("ID3D12Device::CreateCommandSignature for more than a draw or a dispatch", out);
    if (root) return invalid("CreateCommandSignature takes a root signature only when the commands change its arguments");
    if (desc->ByteStride < size || desc->ByteStride % 4) return invalid("CreateCommandSignature got a stride of %u bytes, and the command has %u", desc->ByteStride, size);
    return hand_over(new CommandSignature(this, desc->pArgumentDescs[0].Type, desc->ByteStride), iid, out);
}
HRESULT Device::CreateSharedHandle(ID3D12DeviceChild *, const SECURITY_ATTRIBUTES *, DWORD, LPCWSTR, HANDLE *out)
{
    if (out) *out = nullptr;
    return unsupported("ID3D12Device::CreateSharedHandle");
}
HRESULT Device::OpenSharedHandle(HANDLE, REFIID, void **out) { return refuse("ID3D12Device::OpenSharedHandle", out); }
HRESULT Device::OpenSharedHandleByName(LPCWSTR, DWORD, HANDLE *out)
{
    if (out) *out = nullptr;
    return unsupported("ID3D12Device::OpenSharedHandleByName");
}

// -- Exports ------------------------------------------------------------------

namespace {
// This layer always prints what a program does wrong, as far as it notices, so there is nothing more to turn on.
class Debug final : public ID3D12Debug {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        bool known = iid == IID_IUnknown || iid == IID_ID3D12Debug;
        *out = known ? this : nullptr;
        if (known) AddRef();
        return known ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    void STDMETHODCALLTYPE EnableDebugLayer() override {}

private:
    std::atomic<ULONG> references{1};
};
} // namespace

} // namespace kit12

using namespace kit12;

// A setting of the game's (kit_add_game's HIGHER_LEVEL_DEVICE): it gets a device although it asks for a higher feature level than
// this one keeps. That is for programs that ask for the level without using what is new in it. CheckFeatureSupport goes on
// telling the truth, and what is lacking fails where it is used.
extern "C" const int kit_higher_level_device __attribute__((weak));

// https://learn.microsoft.com/en-us/windows/win32/direct3d12/hardware-feature-levels
static const char *lacking(D3D_FEATURE_LEVEL level)
{
    if (level <= D3D_FEATURE_LEVEL_11_1) return "logic operations on render targets";
    if (level <= D3D_FEATURE_LEVEL_12_0) return "logic operations on render targets, tiled resources, and resource binding tier 2";
    if (level <= D3D_FEATURE_LEVEL_12_1) return "logic operations on render targets, tiled resources, resource binding tier 2, rasterizer ordered views, and conservative rasterization";
    return "mesh shaders, ray tracing, and much else";
}

extern "C" HRESULT WINAPI D3D12CreateDevice(IUnknown *adapter, D3D_FEATURE_LEVEL level, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (level > D3D_FEATURE_LEVEL_11_0) {
        const bool all_the_same = &kit_higher_level_device && kit_higher_level_device && level <= D3D_FEATURE_LEVEL_12_1;
        report("a device of feature level %u_%u was asked for, and this one has 11_0. %s It lacks %s", (unsigned)level >> 12, (unsigned)level >> 8 & 15,
            all_the_same ? "The program gets it all the same, as its settings say." : "The program gets none.", lacking(level));
        if (!all_the_same) return DXGI_ERROR_UNSUPPORTED;
    }
    if (level < D3D_FEATURE_LEVEL_11_0) return E_INVALIDARG;
    Device *device = nullptr;
    HRESULT hr = Device::create(adapter, &device);
    return FAILED(hr) ? hr : hand_over(device, iid, out); // S_FALSE without out: the program only asks whether it could
}

extern "C" HRESULT WINAPI D3D12GetDebugInterface(REFIID iid, void **out)
{
    Debug *debug = new Debug;
    HRESULT hr = debug->QueryInterface(iid, out);
    debug->Release();
    return hr;
}

extern "C" HRESULT WINAPI D3D12EnableExperimentalFeatures(UINT, const IID *, void *, UINT *) { return unsupported("D3D12EnableExperimentalFeatures"); }

extern "C" HRESULT WINAPI D3D12GetInterface(REFCLSID, REFIID, void **out) { return refuse("D3D12GetInterface", out); }

// The same for callers that have no Direct3D headers.
extern "C" int32_t kit_d3d12_create_device(void *adapter, uint32_t level, const void *iid, void **device)
{
    return D3D12CreateDevice(static_cast<IUnknown *>(adapter), (D3D_FEATURE_LEVEL)level, *static_cast<const IID *>(iid), device);
}
extern "C" int32_t kit_d3d12_get_debug_interface(const void *iid, void **debug) { return D3D12GetDebugInterface(*static_cast<const IID *>(iid), debug); }
extern "C" int32_t kit_d3d12_serialize_root_signature(const void *desc, uint32_t version, void **blob, void **error)
{
    return D3D12SerializeRootSignature(static_cast<const D3D12_ROOT_SIGNATURE_DESC *>(desc), (D3D_ROOT_SIGNATURE_VERSION)version, reinterpret_cast<ID3DBlob **>(blob),
        reinterpret_cast<ID3DBlob **>(error));
}
extern "C" int32_t kit_d3d12_serialize_versioned_root_signature(const void *desc, void **blob, void **error)
{
    return D3D12SerializeVersionedRootSignature(static_cast<const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *>(desc), reinterpret_cast<ID3DBlob **>(blob),
        reinterpret_cast<ID3DBlob **>(error));
}
extern "C" int32_t kit_d3d12_create_root_signature_deserializer(const void *data, size_t size, const void *iid, void **out)
{
    return D3D12CreateRootSignatureDeserializer(data, size, *static_cast<const IID *>(iid), out);
}
