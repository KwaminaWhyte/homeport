// Messages, private data, blobs and formats.
#include "d3d12_private.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <set>

extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

namespace kit12 {

static void print(const char *format, va_list arguments)
{
    char text[1024];
    vsnprintf(text, sizeof text, format, arguments);
    // A mistake in every frame would fill the log with one line.
    // Never destroyed: the queue's thread may still report something while the program exits.
    static std::mutex &mutex = *new std::mutex;
    static std::map<std::string, int> &said = *new std::map<std::string, int>;
    {
        std::lock_guard<std::mutex> lock(mutex);
        int &times = said.size() < 1000 ? said[text] : said["the rest"];
        if (++times > 5) return;
        fprintf(stderr, "d3d12: %s%s\n", text, times == 5 ? " (said 5 times, and no more)" : "");
    }
    kit_trace("d3d12", "%s", text);
}

void report(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    print(format, arguments);
    va_end(arguments);
}

HRESULT unsupported(const char *what)
{
    static std::mutex &mutex = *new std::mutex;
    static std::set<std::string> &said = *new std::set<std::string>;
    std::lock_guard<std::mutex> lock(mutex);
    if (said.insert(what).second) report("%s is not implemented", what);
    return E_NOTIMPL;
}

HRESULT invalid(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    print(format, arguments);
    va_end(arguments);
    return E_INVALIDARG;
}

HRESULT failed(VkResult result, const char *what)
{
    report("%s failed with Vulkan error %d", what, (int)result);
    if (result == VK_ERROR_DEVICE_LOST) return DXGI_ERROR_DEVICE_REMOVED;
    if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) return E_OUTOFMEMORY;
    return E_FAIL;
}

PrivateData::~PrivateData()
{
    for (Entry &entry : entries)
        if (entry.object) entry.object->Release();
}

PrivateData::Entry *PrivateData::find(REFGUID name)
{
    for (Entry &entry : entries)
        if (entry.name == name) return &entry;
    return nullptr;
}

HRESULT PrivateData::get(REFGUID name, UINT *size, void *data)
{
    if (!size) return E_INVALIDARG;
    std::lock_guard<std::mutex> lock(mutex);
    const Entry *entry = find(name);
    if (!entry) return *size = 0, DXGI_ERROR_NOT_FOUND;
    UINT has = entry->object ? (UINT)sizeof entry->object : (UINT)entry->bytes.size();
    UINT room = *size;
    *size = has;
    if (!data) return S_OK;
    if (room < has) return DXGI_ERROR_MORE_DATA;
    if (entry->object) entry->object->AddRef(), memcpy(data, &entry->object, sizeof entry->object);
    else if (has) memcpy(data, entry->bytes.data(), has);
    return S_OK;
}

HRESULT PrivateData::set(REFGUID name, UINT size, const void *data)
{
    IUnknown *old = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex);
        Entry *entry = find(name);
        if (entry) old = entry->object, entry->object = nullptr;
        if (!data) {
            if (entry) entries.erase(entries.begin() + (entry - entries.data()));
        } else {
            if (!entry) entries.push_back({name, {}, nullptr}), entry = &entries.back();
            const uint8_t *bytes = static_cast<const uint8_t *>(data);
            entry->bytes.assign(bytes, bytes + size);
        }
    }
    if (old) old->Release();
    return S_OK;
}

HRESULT PrivateData::set_interface(REFGUID name, const IUnknown *object)
{
    if (!object) return set(name, 0, nullptr);
    IUnknown *kept = const_cast<IUnknown *>(object), *old = nullptr;
    kept->AddRef();
    {
        std::lock_guard<std::mutex> lock(mutex);
        Entry *entry = find(name);
        if (!entry) entries.push_back({name, {}, nullptr}), entry = &entries.back();
        old = entry->object;
        entry->object = kept, entry->bytes.clear();
    }
    if (old) old->Release();
    return S_OK;
}

namespace {
class Blob final : public ID3DBlob {
public:
    Blob(const void *data, size_t size) : bytes(static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        bool known = iid == IID_IUnknown || iid == IID_ID3DBlob;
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
    LPVOID STDMETHODCALLTYPE GetBufferPointer() override { return bytes.data(); }
    SIZE_T STDMETHODCALLTYPE GetBufferSize() override { return bytes.size(); }

private:
    std::atomic<ULONG> references{1};
    std::vector<uint8_t> bytes;
};
} // namespace

HRESULT make_blob(const void *data, size_t size, ID3DBlob **out)
{
    if (!out) return E_INVALIDARG;
    *out = new Blob(data, size);
    return S_OK;
}

// -- Formats ------------------------------------------------------------------

#define SAME {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY}
#define NO_ALPHA {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_ONE}
#define IN_ALPHA {VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_R}
#define IN_GREEN {VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO}
#define COLOUR(name, vulkan, bytes, kind) {DXGI_FORMAT_##name, VK_FORMAT_##vulkan, VK_FORMAT_UNDEFINED, bytes, 1, kind, 0, SAME}
#define BLOCKS(name, vulkan, bytes, kind) {DXGI_FORMAT_##name, VK_FORMAT_##vulkan, VK_FORMAT_UNDEFINED, bytes, 4, kind, 0, SAME}
#define DEPTH(name, vulkan, depth, bytes, kind, aspect, swizzle) \
    {DXGI_FORMAT_##name, VK_FORMAT_##vulkan, VK_FORMAT_##depth, bytes, 1, kind, aspect, swizzle}
constexpr VkImageAspectFlags D = VK_IMAGE_ASPECT_DEPTH_BIT, ST = VK_IMAGE_ASPECT_STENCIL_BIT;

// Apple's GPUs have no depth of 24 bits, so those formats have 32-bit float depth.
static const Format formats[] = {
    {DXGI_FORMAT_UNKNOWN, VK_FORMAT_UNDEFINED, VK_FORMAT_UNDEFINED, 1, 1, 't', 0, SAME},
    COLOUR(R32G32B32A32_TYPELESS, R32G32B32A32_SFLOAT, 16, 't'), COLOUR(R32G32B32A32_FLOAT, R32G32B32A32_SFLOAT, 16, 'f'),
    COLOUR(R32G32B32A32_UINT, R32G32B32A32_UINT, 16, 'u'), COLOUR(R32G32B32A32_SINT, R32G32B32A32_SINT, 16, 'i'),
    COLOUR(R32G32B32_TYPELESS, R32G32B32_SFLOAT, 12, 't'), COLOUR(R32G32B32_FLOAT, R32G32B32_SFLOAT, 12, 'f'),
    COLOUR(R32G32B32_UINT, R32G32B32_UINT, 12, 'u'), COLOUR(R32G32B32_SINT, R32G32B32_SINT, 12, 'i'),
    COLOUR(R16G16B16A16_TYPELESS, R16G16B16A16_SFLOAT, 8, 't'), COLOUR(R16G16B16A16_FLOAT, R16G16B16A16_SFLOAT, 8, 'f'),
    COLOUR(R16G16B16A16_UNORM, R16G16B16A16_UNORM, 8, 'n'), COLOUR(R16G16B16A16_UINT, R16G16B16A16_UINT, 8, 'u'),
    COLOUR(R16G16B16A16_SNORM, R16G16B16A16_SNORM, 8, 'n'), COLOUR(R16G16B16A16_SINT, R16G16B16A16_SINT, 8, 'i'),
    COLOUR(R32G32_TYPELESS, R32G32_SFLOAT, 8, 't'), COLOUR(R32G32_FLOAT, R32G32_SFLOAT, 8, 'f'),
    COLOUR(R32G32_UINT, R32G32_UINT, 8, 'u'), COLOUR(R32G32_SINT, R32G32_SINT, 8, 'i'),
    DEPTH(R32G8X24_TYPELESS, UNDEFINED, D32_SFLOAT_S8_UINT, 8, 't', D | ST, SAME), DEPTH(D32_FLOAT_S8X24_UINT, UNDEFINED, D32_SFLOAT_S8_UINT, 8, 'd', D | ST, SAME),
    DEPTH(R32_FLOAT_X8X24_TYPELESS, UNDEFINED, D32_SFLOAT_S8_UINT, 8, 'f', D, SAME),
    DEPTH(X32_TYPELESS_G8X24_UINT, UNDEFINED, D32_SFLOAT_S8_UINT, 8, 'u', ST, IN_GREEN),
    COLOUR(R10G10B10A2_TYPELESS, A2B10G10R10_UNORM_PACK32, 4, 't'), COLOUR(R10G10B10A2_UNORM, A2B10G10R10_UNORM_PACK32, 4, 'n'),
    COLOUR(R10G10B10A2_UINT, A2B10G10R10_UINT_PACK32, 4, 'u'), COLOUR(R11G11B10_FLOAT, B10G11R11_UFLOAT_PACK32, 4, 'f'),
    COLOUR(R8G8B8A8_TYPELESS, R8G8B8A8_UNORM, 4, 't'), COLOUR(R8G8B8A8_UNORM, R8G8B8A8_UNORM, 4, 'n'),
    COLOUR(R8G8B8A8_UNORM_SRGB, R8G8B8A8_SRGB, 4, 's'), COLOUR(R8G8B8A8_UINT, R8G8B8A8_UINT, 4, 'u'),
    COLOUR(R8G8B8A8_SNORM, R8G8B8A8_SNORM, 4, 'n'), COLOUR(R8G8B8A8_SINT, R8G8B8A8_SINT, 4, 'i'),
    COLOUR(R16G16_TYPELESS, R16G16_SFLOAT, 4, 't'), COLOUR(R16G16_FLOAT, R16G16_SFLOAT, 4, 'f'), COLOUR(R16G16_UNORM, R16G16_UNORM, 4, 'n'),
    COLOUR(R16G16_UINT, R16G16_UINT, 4, 'u'), COLOUR(R16G16_SNORM, R16G16_SNORM, 4, 'n'), COLOUR(R16G16_SINT, R16G16_SINT, 4, 'i'),
    DEPTH(R32_TYPELESS, R32_SFLOAT, D32_SFLOAT, 4, 't', D, SAME), DEPTH(D32_FLOAT, UNDEFINED, D32_SFLOAT, 4, 'd', D, SAME),
    DEPTH(R32_FLOAT, R32_SFLOAT, D32_SFLOAT, 4, 'f', D, SAME), COLOUR(R32_UINT, R32_UINT, 4, 'u'), COLOUR(R32_SINT, R32_SINT, 4, 'i'),
    DEPTH(R24G8_TYPELESS, UNDEFINED, D32_SFLOAT_S8_UINT, 4, 't', D | ST, SAME), DEPTH(D24_UNORM_S8_UINT, UNDEFINED, D32_SFLOAT_S8_UINT, 4, 'd', D | ST, SAME),
    DEPTH(R24_UNORM_X8_TYPELESS, UNDEFINED, D32_SFLOAT_S8_UINT, 4, 'n', D, SAME), DEPTH(X24_TYPELESS_G8_UINT, UNDEFINED, D32_SFLOAT_S8_UINT, 4, 'u', ST, IN_GREEN),
    COLOUR(R8G8_TYPELESS, R8G8_UNORM, 2, 't'), COLOUR(R8G8_UNORM, R8G8_UNORM, 2, 'n'), COLOUR(R8G8_UINT, R8G8_UINT, 2, 'u'),
    COLOUR(R8G8_SNORM, R8G8_SNORM, 2, 'n'), COLOUR(R8G8_SINT, R8G8_SINT, 2, 'i'),
    DEPTH(R16_TYPELESS, R16_UNORM, D16_UNORM, 2, 't', D, SAME), COLOUR(R16_FLOAT, R16_SFLOAT, 2, 'f'), DEPTH(D16_UNORM, UNDEFINED, D16_UNORM, 2, 'd', D, SAME),
    DEPTH(R16_UNORM, R16_UNORM, D16_UNORM, 2, 'n', D, SAME), COLOUR(R16_UINT, R16_UINT, 2, 'u'), COLOUR(R16_SNORM, R16_SNORM, 2, 'n'),
    COLOUR(R16_SINT, R16_SINT, 2, 'i'), COLOUR(R8_TYPELESS, R8_UNORM, 1, 't'), COLOUR(R8_UNORM, R8_UNORM, 1, 'n'), COLOUR(R8_UINT, R8_UINT, 1, 'u'),
    COLOUR(R8_SNORM, R8_SNORM, 1, 'n'), COLOUR(R8_SINT, R8_SINT, 1, 'i'),
    {DXGI_FORMAT_A8_UNORM, VK_FORMAT_R8_UNORM, VK_FORMAT_UNDEFINED, 1, 1, 'n', 0, IN_ALPHA},
    COLOUR(R9G9B9E5_SHAREDEXP, E5B9G9R9_UFLOAT_PACK32, 4, 'f'),
    BLOCKS(BC1_TYPELESS, BC1_RGBA_UNORM_BLOCK, 8, 't'), BLOCKS(BC1_UNORM, BC1_RGBA_UNORM_BLOCK, 8, 'n'), BLOCKS(BC1_UNORM_SRGB, BC1_RGBA_SRGB_BLOCK, 8, 's'),
    BLOCKS(BC2_TYPELESS, BC2_UNORM_BLOCK, 16, 't'), BLOCKS(BC2_UNORM, BC2_UNORM_BLOCK, 16, 'n'), BLOCKS(BC2_UNORM_SRGB, BC2_SRGB_BLOCK, 16, 's'),
    BLOCKS(BC3_TYPELESS, BC3_UNORM_BLOCK, 16, 't'), BLOCKS(BC3_UNORM, BC3_UNORM_BLOCK, 16, 'n'), BLOCKS(BC3_UNORM_SRGB, BC3_SRGB_BLOCK, 16, 's'),
    BLOCKS(BC4_TYPELESS, BC4_UNORM_BLOCK, 8, 't'), BLOCKS(BC4_UNORM, BC4_UNORM_BLOCK, 8, 'n'), BLOCKS(BC4_SNORM, BC4_SNORM_BLOCK, 8, 'n'),
    BLOCKS(BC5_TYPELESS, BC5_UNORM_BLOCK, 16, 't'), BLOCKS(BC5_UNORM, BC5_UNORM_BLOCK, 16, 'n'), BLOCKS(BC5_SNORM, BC5_SNORM_BLOCK, 16, 'n'),
    COLOUR(B5G6R5_UNORM, R5G6B5_UNORM_PACK16, 2, 'n'), COLOUR(B5G5R5A1_UNORM, A1R5G5B5_UNORM_PACK16, 2, 'n'),
    COLOUR(B8G8R8A8_UNORM, B8G8R8A8_UNORM, 4, 'n'), {DXGI_FORMAT_B8G8R8X8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_UNDEFINED, 4, 1, 'n', 0, NO_ALPHA},
    COLOUR(B8G8R8A8_TYPELESS, B8G8R8A8_UNORM, 4, 't'), COLOUR(B8G8R8A8_UNORM_SRGB, B8G8R8A8_SRGB, 4, 's'),
    {DXGI_FORMAT_B8G8R8X8_TYPELESS, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_UNDEFINED, 4, 1, 't', 0, NO_ALPHA},
    {DXGI_FORMAT_B8G8R8X8_UNORM_SRGB, VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_UNDEFINED, 4, 1, 's', 0, NO_ALPHA},
    BLOCKS(BC6H_TYPELESS, BC6H_UFLOAT_BLOCK, 16, 't'), BLOCKS(BC6H_UF16, BC6H_UFLOAT_BLOCK, 16, 'f'), BLOCKS(BC6H_SF16, BC6H_SFLOAT_BLOCK, 16, 'f'),
    BLOCKS(BC7_TYPELESS, BC7_UNORM_BLOCK, 16, 't'), BLOCKS(BC7_UNORM, BC7_UNORM_BLOCK, 16, 'n'), BLOCKS(BC7_UNORM_SRGB, BC7_SRGB_BLOCK, 16, 's'),
    COLOUR(B4G4R4A4_UNORM, A4R4G4B4_UNORM_PACK16, 2, 'n'),
};

const Format *format_of(DXGI_FORMAT name)
{
    static const std::vector<const Format *> table = [] {
        std::vector<const Format *> made(256);
        for (const Format &format : formats) made[format.name] = &format;
        return made;
    }();
    return (size_t)name < table.size() ? table[name] : nullptr;
}

} // namespace kit12
