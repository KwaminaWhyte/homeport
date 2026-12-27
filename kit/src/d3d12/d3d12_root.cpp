// Root signatures: Microsoft's serialized form (the RTS0 part of a DXBC container), both ways.
#include "d3d12_objects.h"

#include <algorithm>

namespace kit12 {

// -- DXBC containers ----------------------------------------------------------

// The checksum of a container: MD5, with the length at both ends of the last block.
static void container_checksum(const uint8_t *data, size_t size, uint32_t out[4])
{
    static const uint8_t shifts[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    static const std::vector<uint32_t> table = [] {
        std::vector<uint32_t> made(64);
        for (int i = 0; i < 64; ++i) made[(size_t)i] = (uint32_t)(int64_t)(__builtin_fabs(__builtin_sin(i + 1)) * 4294967296.0);
        return made;
    }();
    std::vector<uint8_t> all(data, data + (size & ~(size_t)63));
    const uint8_t *tail = data + all.size();
    size_t left = size & 63;
    uint32_t bits = (uint32_t)size * 8, last = (uint32_t)size * 2 | 1;
    uint8_t block[128] = {};
    size_t used = left >= 56 ? 128 : 64;
    memcpy(block + (used == 64 ? 4 : 0), tail, left);
    block[(used == 64 ? 4 : 0) + left] = 0x80;
    memcpy(block + (used == 64 ? 0 : 64), &bits, 4);
    memcpy(block + used - 4, &last, 4);
    all.insert(all.end(), block, block + used);
    uint32_t state[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    for (size_t at = 0; at < all.size(); at += 64) {
        uint32_t words[16], a = state[0], b = state[1], c = state[2], d = state[3];
        memcpy(words, all.data() + at, 64);
        for (uint32_t i = 0; i < 64; ++i) {
            uint32_t f, g;
            if (i < 16) f = (b & c) | (~b & d), g = i;
            else if (i < 32) f = (d & b) | (~d & c), g = (5 * i + 1) % 16;
            else if (i < 48) f = b ^ c ^ d, g = (3 * i + 5) % 16;
            else f = c ^ (b | ~d), g = 7 * i % 16;
            f += a + table[i] + words[g];
            a = d, d = c, c = b;
            uint32_t shift = shifts[i / 16][i % 4];
            b += f << shift | f >> (32 - shift);
        }
        state[0] += a, state[1] += b, state[2] += c, state[3] += d;
    }
    memcpy(out, state, sizeof state);
}

namespace {
class Reader {
public:
    Reader(const uint8_t *start, size_t bytes) : data(start), size(bytes) {}
    uint32_t word(size_t at)
    {
        uint32_t value = 0;
        if (at > size || size - at < 4) good = false;
        else memcpy(&value, data + at, 4);
        return value;
    }
    float number(size_t at)
    {
        uint32_t value = word(at);
        float out;
        memcpy(&out, &value, 4);
        return out;
    }
    // Whether count items of step bytes fit from there.
    bool fits(uint32_t at, uint32_t count, uint32_t step) { return good = good && at <= size && count <= (size - at) / step; }
    const uint8_t *const data;
    const size_t size;
    bool good = true;
};
} // namespace

static bool find_chunk(const void *blob, size_t size, const char name[4], const uint8_t **data, size_t *length)
{
    Reader file(static_cast<const uint8_t *>(blob), size);
    if (size < 32 || memcmp(blob, "DXBC", 4)) return false;
    uint32_t count = file.word(28);
    if (!file.fits(32, count, 4)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t at = file.word(32 + i * 4), bytes = file.word((size_t)at + 4);
        if (!file.good || !file.fits(at + 8, bytes, 1)) return false;
        if (memcmp(file.data + at, name, 4)) continue;
        *data = file.data + at + 8, *length = bytes;
        return true;
    }
    return false;
}

HRESULT read_root_signature(const void *blob, size_t size, D3D_ROOT_SIGNATURE_VERSION *version, RootLayout *out)
{
    const uint8_t *data;
    size_t length;
    if (!blob || !find_chunk(blob, size, "RTS0", &data, &length)) return E_INVALIDARG;
    Reader in(data, length);
    uint32_t form = in.word(0), parameter_count = in.word(4), parameters = in.word(8), sampler_count = in.word(12), samplers = in.word(16);
    if (form != D3D_ROOT_SIGNATURE_VERSION_1_0 && form != D3D_ROOT_SIGNATURE_VERSION_1_1) return invalid("a root signature of version %u", form);
    if (version) *version = (D3D_ROOT_SIGNATURE_VERSION)form;
    bool newer = form == D3D_ROOT_SIGNATURE_VERSION_1_1;
    out->flags = (D3D12_ROOT_SIGNATURE_FLAGS)in.word(20);
    if (!in.fits(parameters, parameter_count, 12) || !in.fits(samplers, sampler_count, 52)) return E_INVALIDARG;
    for (uint32_t i = 0; i < parameter_count; ++i) {
        size_t at = parameters + (size_t)i * 12;
        uint32_t body = in.word(at + 8);
        RootParameter parameter;
        parameter.type = (D3D12_ROOT_PARAMETER_TYPE)in.word(at), parameter.visibility = (D3D12_SHADER_VISIBILITY)in.word(at + 4);
        if (parameter.type == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
            uint32_t count = in.word(body), ranges = in.word((size_t)body + 4), step = newer ? 24 : 20;
            if (!in.fits(ranges, count, step)) return E_INVALIDARG;
            UINT next = 0;
            for (uint32_t r = 0; r < count; ++r) {
                size_t from = ranges + (size_t)r * step;
                RootRange range = {(D3D12_DESCRIPTOR_RANGE_TYPE)in.word(from), in.word(from + 4), in.word(from + 8), in.word(from + 12),
                    in.word(from + step - 4)}; // the flags of 1.1 come before the offset
                if (range.offset == D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND) range.offset = next;
                next = range.count == UINT_MAX ? UINT_MAX : range.offset + range.count;
                parameter.ranges.push_back(range);
            }
        } else {
            parameter.base = in.word(body), parameter.space = in.word((size_t)body + 4);
            if (parameter.type == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS) {
                parameter.words = in.word((size_t)body + 8), parameter.first_word = out->words;
                if (parameter.words > D3D12_MAX_ROOT_COST) return E_INVALIDARG;
                out->words += parameter.words;
            } else if (parameter.type > D3D12_ROOT_PARAMETER_TYPE_UAV) {
                return E_INVALIDARG;
            }
        }
        if (!in.good) return E_INVALIDARG;
        out->parameters.push_back(std::move(parameter));
    }
    for (uint32_t i = 0; i < sampler_count; ++i) {
        size_t at = samplers + (size_t)i * 52;
        D3D12_STATIC_SAMPLER_DESC sampler = {};
        sampler.Filter = (D3D12_FILTER)in.word(at);
        sampler.AddressU = (D3D12_TEXTURE_ADDRESS_MODE)in.word(at + 4), sampler.AddressV = (D3D12_TEXTURE_ADDRESS_MODE)in.word(at + 8);
        sampler.AddressW = (D3D12_TEXTURE_ADDRESS_MODE)in.word(at + 12), sampler.MipLODBias = in.number(at + 16), sampler.MaxAnisotropy = in.word(at + 20);
        sampler.ComparisonFunc = (D3D12_COMPARISON_FUNC)in.word(at + 24), sampler.BorderColor = (D3D12_STATIC_BORDER_COLOR)in.word(at + 28);
        sampler.MinLOD = in.number(at + 32), sampler.MaxLOD = in.number(at + 36), sampler.ShaderRegister = in.word(at + 40);
        sampler.RegisterSpace = in.word(at + 44), sampler.ShaderVisibility = (D3D12_SHADER_VISIBILITY)in.word(at + 48);
        out->samplers.push_back(sampler);
    }
    UINT cost = out->words;
    for (const RootParameter &parameter : out->parameters)
        cost += parameter.type == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE ? 1 : parameter.type == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS ? 0 : 2;
    if (cost > D3D12_MAX_ROOT_COST) return invalid("a root signature that takes %u words, more than %d", cost, D3D12_MAX_ROOT_COST);
    return in.good ? S_OK : E_INVALIDARG;
}

// -- Writing ------------------------------------------------------------------

namespace {
class Writer {
public:
    uint32_t at() const { return (uint32_t)words.size() * 4; }
    size_t put(uint32_t value) { return words.push_back(value), words.size() - 1; }
    void put_number(float value)
    {
        uint32_t bits;
        memcpy(&bits, &value, 4);
        put(bits);
    }
    std::vector<uint32_t> words;
};
} // namespace

// The parts that differ between the versions of the description.
static UINT range_flags(const D3D12_DESCRIPTOR_RANGE &) { return 0; }
static UINT range_flags(const D3D12_DESCRIPTOR_RANGE1 &range) { return range.Flags; }
static UINT root_flags(const D3D12_ROOT_DESCRIPTOR &) { return 0; }
static UINT root_flags(const D3D12_ROOT_DESCRIPTOR1 &descriptor) { return descriptor.Flags; }

template <class Desc> static const char *write(const Desc &desc, bool newer, Writer *out)
{
    if ((desc.NumParameters && !desc.pParameters) || (desc.NumStaticSamplers && !desc.pStaticSamplers)) return "an array is missing";
    out->put(newer ? D3D_ROOT_SIGNATURE_VERSION_1_1 : D3D_ROOT_SIGNATURE_VERSION_1_0);
    out->put(desc.NumParameters);
    out->put(24);
    out->put(desc.NumStaticSamplers);
    size_t samplers = out->put(0);
    out->put(desc.Flags);
    size_t table = out->words.size();
    for (UINT i = 0; i < desc.NumParameters; ++i) {
        if (desc.pParameters[i].ShaderVisibility > D3D12_SHADER_VISIBILITY_MESH) return "a parameter has an unknown shader visibility";
        out->put(desc.pParameters[i].ParameterType), out->put(desc.pParameters[i].ShaderVisibility), out->put(0);
    }
    for (UINT i = 0; i < desc.NumParameters; ++i) {
        const auto &parameter = desc.pParameters[i];
        out->words[table + i * 3 + 2] = out->at();
        switch (parameter.ParameterType) {
        case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE: {
            UINT count = parameter.DescriptorTable.NumDescriptorRanges;
            if (count && !parameter.DescriptorTable.pDescriptorRanges) return "an array is missing";
            out->put(count), out->put(out->at() + 4);
            for (UINT r = 0; r < count; ++r) {
                const auto &range = parameter.DescriptorTable.pDescriptorRanges[r];
                if (range.RangeType > D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER || !range.NumDescriptors) return "a descriptor range has an unknown type or is empty";
                if ((range.RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER) !=
                    (parameter.DescriptorTable.pDescriptorRanges[0].RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER))
                    return "a descriptor table has both samplers and other descriptors";
                out->put(range.RangeType), out->put(range.NumDescriptors), out->put(range.BaseShaderRegister), out->put(range.RegisterSpace);
                if (newer) out->put(range_flags(range));
                out->put(range.OffsetInDescriptorsFromTableStart);
            }
            break;
        }
        case D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS:
            out->put(parameter.Constants.ShaderRegister), out->put(parameter.Constants.RegisterSpace), out->put(parameter.Constants.Num32BitValues);
            break;
        case D3D12_ROOT_PARAMETER_TYPE_CBV:
        case D3D12_ROOT_PARAMETER_TYPE_SRV:
        case D3D12_ROOT_PARAMETER_TYPE_UAV:
            out->put(parameter.Descriptor.ShaderRegister), out->put(parameter.Descriptor.RegisterSpace);
            if (newer) out->put(root_flags(parameter.Descriptor));
            break;
        default: return "a parameter has an unknown type";
        }
    }
    out->words[samplers] = out->at();
    for (UINT i = 0; i < desc.NumStaticSamplers; ++i) {
        const D3D12_STATIC_SAMPLER_DESC &s = desc.pStaticSamplers[i];
        out->put(s.Filter), out->put(s.AddressU), out->put(s.AddressV), out->put(s.AddressW), out->put_number(s.MipLODBias), out->put(s.MaxAnisotropy);
        out->put(s.ComparisonFunc), out->put(s.BorderColor), out->put_number(s.MinLOD), out->put_number(s.MaxLOD);
        out->put(s.ShaderRegister), out->put(s.RegisterSpace), out->put(s.ShaderVisibility);
    }
    return nullptr;
}

static HRESULT finish_blob(const char *problem, const Writer &body, ID3DBlob **blob, ID3DBlob **error)
{
    if (error) *error = nullptr;
    if (blob) *blob = nullptr;
    if (!blob) return E_INVALIDARG;
    if (problem) {
        report("D3D12SerializeRootSignature: %s", problem);
        if (error) make_blob(problem, strlen(problem) + 1, error);
        return E_INVALIDARG;
    }
    uint32_t length = body.at();
    std::vector<uint32_t> file = {0x43425844, 0, 0, 0, 0, 1, 44 + length, 1, 36, 0x30535452, length}; // "DXBC", one part, "RTS0"
    file.insert(file.end(), body.words.begin(), body.words.end());
    container_checksum(reinterpret_cast<const uint8_t *>(file.data()) + 20, file.size() * 4 - 20, &file[1]);
    return make_blob(file.data(), file.size() * 4, blob);
}

// -- What the program calls ---------------------------------------------------

HRESULT Device::CreateRootSignature(UINT, const void *blob, SIZE_T size, REFIID iid, void **out)
{
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    RootLayout layout;
    HRESULT hr = read_root_signature(blob, size, nullptr, &layout);
    if (FAILED(hr)) return invalid("CreateRootSignature got a blob that is no root signature");
    return hand_over(new RootSignature(this, std::move(layout)), iid, out);
}

namespace {
// The description that a serialized root signature was made from, in both versions.
class Deserializer final : public ID3D12RootSignatureDeserializer, public ID3D12VersionedRootSignatureDeserializer {
public:
    HRESULT open(const void *blob, size_t size)
    {
        HRESULT hr = read_root_signature(blob, size, &version, &layout);
        if (FAILED(hr)) return hr;
        const uint8_t *data;
        size_t length;
        find_chunk(blob, size, "RTS0", &data, &length);
        Reader in(data, length);
        bool newer = version == D3D_ROOT_SIGNATURE_VERSION_1_1;
        size_t ranges = 0;
        for (const RootParameter &parameter : layout.parameters) ranges += parameter.ranges.size();
        old_ranges.reserve(ranges), new_ranges.reserve(ranges); // the descriptions point into them
        for (size_t i = 0; i < layout.parameters.size(); ++i) {
            const RootParameter &from = layout.parameters[i];
            uint32_t body = in.word(in.word(8) + i * 12 + 8);
            D3D12_ROOT_PARAMETER old = {};
            D3D12_ROOT_PARAMETER1 made = {};
            old.ParameterType = made.ParameterType = from.type, old.ShaderVisibility = made.ShaderVisibility = from.visibility;
            if (from.type == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
                old.DescriptorTable = {(UINT)from.ranges.size(), old_ranges.data() + old_ranges.size()};
                made.DescriptorTable = {(UINT)from.ranges.size(), new_ranges.data() + new_ranges.size()};
                for (size_t r = 0; r < from.ranges.size(); ++r) {
                    const RootRange &range = from.ranges[r];
                    size_t at = in.word((size_t)body + 4) + r * (newer ? 24 : 20);
                    UINT offset = in.word(at + (newer ? 20 : 16)); // as it was written, which may be "append"
                    D3D12_DESCRIPTOR_RANGE_FLAGS flags = newer ? (D3D12_DESCRIPTOR_RANGE_FLAGS)in.word(at + 16)
                        : range.type == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER ? D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE
                        : D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE | D3D12_DESCRIPTOR_RANGE_FLAG_DATA_VOLATILE;
                    old_ranges.push_back({range.type, range.count, range.base, range.space, offset});
                    new_ranges.push_back({range.type, range.count, range.base, range.space, flags, offset});
                }
            } else if (from.type == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS) {
                old.Constants = made.Constants = {from.base, from.space, from.words};
            } else {
                old.Descriptor = {from.base, from.space};
                made.Descriptor = {from.base, from.space, newer ? (D3D12_ROOT_DESCRIPTOR_FLAGS)in.word((size_t)body + 8) : D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE};
            }
            old_parameters.push_back(old), new_parameters.push_back(made);
        }
        const D3D12_STATIC_SAMPLER_DESC *samplers = layout.samplers.empty() ? nullptr : layout.samplers.data();
        old_desc.Version = D3D_ROOT_SIGNATURE_VERSION_1_0, new_desc.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
        old_desc.Desc_1_0 = {(UINT)old_parameters.size(), old_parameters.data(), (UINT)layout.samplers.size(), samplers, layout.flags};
        new_desc.Desc_1_1 = {(UINT)new_parameters.size(), new_parameters.data(), (UINT)layout.samplers.size(), samplers, layout.flags};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_ID3D12RootSignatureDeserializer) *out = static_cast<ID3D12RootSignatureDeserializer *>(this);
        else if (iid == IID_ID3D12VersionedRootSignatureDeserializer) *out = static_cast<ID3D12VersionedRootSignatureDeserializer *>(this);
        if (*out) AddRef();
        return *out ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    const D3D12_ROOT_SIGNATURE_DESC *STDMETHODCALLTYPE GetRootSignatureDesc() override { return &old_desc.Desc_1_0; }
    HRESULT STDMETHODCALLTYPE GetRootSignatureDescAtVersion(D3D_ROOT_SIGNATURE_VERSION wanted, const D3D12_VERSIONED_ROOT_SIGNATURE_DESC **desc) override
    {
        if (!desc || (wanted != D3D_ROOT_SIGNATURE_VERSION_1_0 && wanted != D3D_ROOT_SIGNATURE_VERSION_1_1)) return E_INVALIDARG;
        *desc = wanted == D3D_ROOT_SIGNATURE_VERSION_1_0 ? &old_desc : &new_desc;
        return S_OK;
    }
    const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *STDMETHODCALLTYPE GetUnconvertedRootSignatureDesc() override
    {
        return version == D3D_ROOT_SIGNATURE_VERSION_1_0 ? &old_desc : &new_desc;
    }

private:
    std::atomic<ULONG> references{1};
    D3D_ROOT_SIGNATURE_VERSION version = D3D_ROOT_SIGNATURE_VERSION_1_0;
    RootLayout layout;
    std::vector<D3D12_DESCRIPTOR_RANGE> old_ranges;
    std::vector<D3D12_DESCRIPTOR_RANGE1> new_ranges;
    std::vector<D3D12_ROOT_PARAMETER> old_parameters;
    std::vector<D3D12_ROOT_PARAMETER1> new_parameters;
    D3D12_VERSIONED_ROOT_SIGNATURE_DESC old_desc = {}, new_desc = {};
};
} // namespace

static HRESULT deserializer(const void *data, size_t size, REFIID iid, void **out)
{
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    Deserializer *made = new Deserializer;
    HRESULT hr = made->open(data, size);
    if (SUCCEEDED(hr)) hr = made->QueryInterface(iid, out);
    made->Release();
    return hr;
}

} // namespace kit12

using namespace kit12;

extern "C" HRESULT WINAPI D3D12SerializeRootSignature(const D3D12_ROOT_SIGNATURE_DESC *desc, D3D_ROOT_SIGNATURE_VERSION version, ID3DBlob **blob, ID3DBlob **error)
{
    Writer body;
    const char *problem = !desc ? "there is no description" : version != D3D_ROOT_SIGNATURE_VERSION_1_0 ? "this description has version 1.0 only" : write(*desc, false, &body);
    return finish_blob(problem, body, blob, error);
}

extern "C" HRESULT WINAPI D3D12SerializeVersionedRootSignature(const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *desc, ID3DBlob **blob, ID3DBlob **error)
{
    Writer body;
    const char *problem = "the version is neither 1.0 nor 1.1";
    if (!desc) problem = "there is no description";
    else if (desc->Version == D3D_ROOT_SIGNATURE_VERSION_1_0) problem = write(desc->Desc_1_0, false, &body);
    else if (desc->Version == D3D_ROOT_SIGNATURE_VERSION_1_1) problem = write(desc->Desc_1_1, true, &body);
    return finish_blob(problem, body, blob, error);
}

extern "C" HRESULT WINAPI D3D12CreateRootSignatureDeserializer(LPCVOID data, SIZE_T size, REFIID iid, void **out) { return deserializer(data, size, iid, out); }
extern "C" HRESULT WINAPI D3D12CreateVersionedRootSignatureDeserializer(LPCVOID data, SIZE_T size, REFIID iid, void **out)
{
    return deserializer(data, size, iid, out);
}
