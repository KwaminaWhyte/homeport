// The resource, view, shader, state and query interfaces of Direct3D 10 and 10.1. The table of a 10.1 interface serves the
// 10.0 one too, which is its start, so an object has one address whichever of the two it is asked for as.
#include "bridge_d3d11.h"

#include <map>

namespace {

D3D_NAME(ID3D10Device1);
D3D_NAME(ID3D10Resource);

enum Kind { BUFFER, TEXTURE1D, TEXTURE2D, TEXTURE3D };
enum : uint32_t { MAP_READ = 1, MAP_WRITE_DISCARD = 4 };

struct Mapping { uint32_t block, size, how; void *data; };
std::map<std::pair<void *, uint32_t>, Mapping> mappings; // by resource and part

// A resource of Direct3D 10 is one of Direct3D 11 with another face. That face tells how large a mapped part is, which
// Direct3D 10 says of neither a compressed texture nor a buffer.
struct Behind {
    void *resource = nullptr, *context = nullptr;
    explicit Behind(void *object)
    {
        static const GUID resource11 = {0xdc8e63f3, 0xd12b, 0x4952, {0xb4, 0x7b, 0x5e, 0x45, 0x02, 0x6a, 0x86, 0x2d}};
        vtable_slot<HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void **)>(object, 0)(object, resource11, &resource);
        void *device = nullptr;
        using Get = void (STDMETHODCALLTYPE *)(void *, void **);
        if (resource) vtable_slot<Get>(resource, 3)(resource, &device);
        if (device) vtable_slot<Get>(device, 40)(device, &context), let_go(device);
    }
    ~Behind() { let_go(context), let_go(resource); }
    static void let_go(void *object) { if (object) static_cast<IUnknown *>(object)->Release(); }
};

// Buffer: Map(how, flags, void **). Textures: Map(part, how, flags, where), with the pitches there are for that kind.
template <Kind K> void map_resource(Cpu *c)
{
    struct { void *data; uint32_t row, depth; } mapped = {};
    const size_t first = K == BUFFER ? 1 : 2;
    void *object = native_object(argument(c, 0));
    uint32_t part = K == BUFFER ? 0 : argument(c, 1), how = argument(c, first), out = argument(c, first + 2);
    if (out) M32(out) = 0;
    Behind behind(object);
    HRESULT result = E_FAIL;
    if (behind.context) {
        using Map = HRESULT (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t, uint32_t, void *);
        result = vtable_slot<Map>(behind.context, 14)(behind.context, behind.resource, part, how, argument(c, first + 1), &mapped);
    }
    if (FAILED(result) || !mapped.data) {
        finish_method(c, static_cast<uint32_t>(result), first + 2);
        return;
    }
    uint64_t size = mapped.depth ? mapped.depth : mapped.row ? mapped.row : 1;
    if constexpr (K == TEXTURE3D) {
        uint32_t desc[9] = {}; // width, height, depth, mips...
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, void *)>(object, 12)(object, desc);
        size *= desc[2] >> part ? desc[2] >> part : 1;
    }
    uint32_t block = size <= 0x7fffffff ? guest_alloc(static_cast<uint32_t>(size)) : 0;
    if (!block) {
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, void *, uint32_t)>(behind.context, 15)(behind.context, behind.resource, part);
        finish_method(c, static_cast<uint32_t>(E_OUTOFMEMORY), first + 2);
        return;
    }
    if (how != MAP_WRITE_DISCARD) memcpy(&M8(block), mapped.data, size); // what is not written stays as it was
    Mapping &mapping = mappings[{object, part}];
    if (mapping.block) guest_free(mapping.block);
    mapping = {block, static_cast<uint32_t>(size), how, mapped.data};
    if (out) {
        M32(out) = block;
        if (K >= TEXTURE2D) M32(out + 4) = mapped.row;
        if (K == TEXTURE3D) M32(out + 8) = mapped.depth;
    }
    finish_method(c, static_cast<uint32_t>(out ? S_OK : S_FALSE), first + 2);
}

template <Kind K> void unmap_resource(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    uint32_t part = K == BUFFER ? 0 : argument(c, 1);
    auto found = mappings.find({object, part});
    if (found != mappings.end()) {
        const Mapping &mapping = found->second;
        if (mapping.how != MAP_READ) memcpy(mapping.data, &M8(mapping.block), mapping.size);
        guest_free(mapping.block);
        mappings.erase(found);
    }
    if constexpr (K == BUFFER) vtable_slot<void (STDMETHODCALLTYPE *)(void *)>(object, 11)(object);
    else vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t)>(object, 11)(object, part);
    finish_method(c, 0, K == BUFFER ? 0 : 1);
}

} // anonymous namespace

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_d3d10_resources) {
    {"ID3D10DeviceChild::QueryInterface", com_query}, {"ID3D10DeviceChild::AddRef", com_addref}, {"ID3D10DeviceChild::Release", com_release},
    {"ID3D10DeviceChild::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10DeviceChild::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10DeviceChild::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10DeviceChild::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Resource::QueryInterface", com_query}, {"ID3D10Resource::AddRef", com_addref}, {"ID3D10Resource::Release", com_release},
    {"ID3D10Resource::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Resource::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Resource::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Resource::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Resource::GetType", method<7, void, Place>},
    {"ID3D10Resource::SetEvictionPriority", method<8, void, uint32_t>},
    {"ID3D10Resource::GetEvictionPriority", method<9, uint32_t>},
    {"ID3D10Buffer::QueryInterface", com_query}, {"ID3D10Buffer::AddRef", com_addref}, {"ID3D10Buffer::Release", com_release},
    {"ID3D10Buffer::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Buffer::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Buffer::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Buffer::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Buffer::GetType", method<7, void, Place>},
    {"ID3D10Buffer::SetEvictionPriority", method<8, void, uint32_t>},
    {"ID3D10Buffer::GetEvictionPriority", method<9, uint32_t>},
    {"ID3D10Buffer::Map", map_resource<BUFFER>}, {"ID3D10Buffer::Unmap", unmap_resource<BUFFER>},
    {"ID3D10Buffer::GetDesc", method<12, void, Place>},
    {"ID3D10Texture1D::QueryInterface", com_query}, {"ID3D10Texture1D::AddRef", com_addref}, {"ID3D10Texture1D::Release", com_release},
    {"ID3D10Texture1D::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Texture1D::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Texture1D::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Texture1D::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Texture1D::GetType", method<7, void, Place>},
    {"ID3D10Texture1D::SetEvictionPriority", method<8, void, uint32_t>},
    {"ID3D10Texture1D::GetEvictionPriority", method<9, uint32_t>},
    {"ID3D10Texture1D::Map", map_resource<TEXTURE1D>}, {"ID3D10Texture1D::Unmap", unmap_resource<TEXTURE1D>},
    {"ID3D10Texture1D::GetDesc", method<12, void, Place>},
    {"ID3D10Texture2D::QueryInterface", com_query}, {"ID3D10Texture2D::AddRef", com_addref}, {"ID3D10Texture2D::Release", com_release},
    {"ID3D10Texture2D::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Texture2D::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Texture2D::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Texture2D::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Texture2D::GetType", method<7, void, Place>},
    {"ID3D10Texture2D::SetEvictionPriority", method<8, void, uint32_t>},
    {"ID3D10Texture2D::GetEvictionPriority", method<9, uint32_t>},
    {"ID3D10Texture2D::Map", map_resource<TEXTURE2D>}, {"ID3D10Texture2D::Unmap", unmap_resource<TEXTURE2D>},
    {"ID3D10Texture2D::GetDesc", method<12, void, Place>},
    {"ID3D10Texture3D::QueryInterface", com_query}, {"ID3D10Texture3D::AddRef", com_addref}, {"ID3D10Texture3D::Release", com_release},
    {"ID3D10Texture3D::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Texture3D::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Texture3D::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Texture3D::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Texture3D::GetType", method<7, void, Place>},
    {"ID3D10Texture3D::SetEvictionPriority", method<8, void, uint32_t>},
    {"ID3D10Texture3D::GetEvictionPriority", method<9, uint32_t>},
    {"ID3D10Texture3D::Map", map_resource<TEXTURE3D>}, {"ID3D10Texture3D::Unmap", unmap_resource<TEXTURE3D>},
    {"ID3D10Texture3D::GetDesc", method<12, void, Place>},
    {"ID3D10View::QueryInterface", com_query}, {"ID3D10View::AddRef", com_addref}, {"ID3D10View::Release", com_release},
    {"ID3D10View::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10View::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10View::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10View::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10View::GetResource", method<7, void, Out<Name_ID3D10Resource>>},
    {"ID3D10DepthStencilView::QueryInterface", com_query}, {"ID3D10DepthStencilView::AddRef", com_addref}, {"ID3D10DepthStencilView::Release", com_release},
    {"ID3D10DepthStencilView::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10DepthStencilView::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10DepthStencilView::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10DepthStencilView::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10DepthStencilView::GetResource", method<7, void, Out<Name_ID3D10Resource>>},
    {"ID3D10DepthStencilView::GetDesc", method<8, void, Place>},
    {"ID3D10RenderTargetView::QueryInterface", com_query}, {"ID3D10RenderTargetView::AddRef", com_addref}, {"ID3D10RenderTargetView::Release", com_release},
    {"ID3D10RenderTargetView::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10RenderTargetView::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10RenderTargetView::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10RenderTargetView::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10RenderTargetView::GetResource", method<7, void, Out<Name_ID3D10Resource>>},
    {"ID3D10RenderTargetView::GetDesc", method<8, void, Place>},
    {"ID3D10ShaderResourceView1::QueryInterface", com_query}, {"ID3D10ShaderResourceView1::AddRef", com_addref}, {"ID3D10ShaderResourceView1::Release", com_release},
    {"ID3D10ShaderResourceView1::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10ShaderResourceView1::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10ShaderResourceView1::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10ShaderResourceView1::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10ShaderResourceView1::GetResource", method<7, void, Out<Name_ID3D10Resource>>},
    {"ID3D10ShaderResourceView1::GetDesc", method<8, void, Place>},
    {"ID3D10ShaderResourceView1::GetDesc1", method<9, void, Place>},
    {"ID3D10BlendState1::QueryInterface", com_query}, {"ID3D10BlendState1::AddRef", com_addref}, {"ID3D10BlendState1::Release", com_release},
    {"ID3D10BlendState1::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10BlendState1::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10BlendState1::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10BlendState1::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10BlendState1::GetDesc", method<7, void, Place>},
    {"ID3D10BlendState1::GetDesc1", method<8, void, Place>},
    {"ID3D10DepthStencilState::QueryInterface", com_query}, {"ID3D10DepthStencilState::AddRef", com_addref}, {"ID3D10DepthStencilState::Release", com_release},
    {"ID3D10DepthStencilState::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10DepthStencilState::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10DepthStencilState::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10DepthStencilState::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10DepthStencilState::GetDesc", method<7, void, Place>},
    {"ID3D10RasterizerState::QueryInterface", com_query}, {"ID3D10RasterizerState::AddRef", com_addref}, {"ID3D10RasterizerState::Release", com_release},
    {"ID3D10RasterizerState::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10RasterizerState::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10RasterizerState::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10RasterizerState::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10RasterizerState::GetDesc", method<7, void, Place>},
    {"ID3D10SamplerState::QueryInterface", com_query}, {"ID3D10SamplerState::AddRef", com_addref}, {"ID3D10SamplerState::Release", com_release},
    {"ID3D10SamplerState::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10SamplerState::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10SamplerState::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10SamplerState::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10SamplerState::GetDesc", method<7, void, Place>},
    {"ID3D10InputLayout::QueryInterface", com_query}, {"ID3D10InputLayout::AddRef", com_addref}, {"ID3D10InputLayout::Release", com_release},
    {"ID3D10InputLayout::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10InputLayout::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10InputLayout::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10InputLayout::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10VertexShader::QueryInterface", com_query}, {"ID3D10VertexShader::AddRef", com_addref}, {"ID3D10VertexShader::Release", com_release},
    {"ID3D10VertexShader::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10VertexShader::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10VertexShader::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10VertexShader::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10GeometryShader::QueryInterface", com_query}, {"ID3D10GeometryShader::AddRef", com_addref}, {"ID3D10GeometryShader::Release", com_release},
    {"ID3D10GeometryShader::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10GeometryShader::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10GeometryShader::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10GeometryShader::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10PixelShader::QueryInterface", com_query}, {"ID3D10PixelShader::AddRef", com_addref}, {"ID3D10PixelShader::Release", com_release},
    {"ID3D10PixelShader::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10PixelShader::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10PixelShader::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10PixelShader::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Asynchronous::QueryInterface", com_query}, {"ID3D10Asynchronous::AddRef", com_addref}, {"ID3D10Asynchronous::Release", com_release},
    {"ID3D10Asynchronous::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Asynchronous::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Asynchronous::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Asynchronous::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Asynchronous::Begin", method<7, void>}, {"ID3D10Asynchronous::End", method<8, void>},
    {"ID3D10Asynchronous::GetData", method<9, HRESULT, Place, uint32_t, uint32_t>},
    {"ID3D10Asynchronous::GetDataSize", method<10, uint32_t>},
    {"ID3D10Query::QueryInterface", com_query}, {"ID3D10Query::AddRef", com_addref}, {"ID3D10Query::Release", com_release},
    {"ID3D10Query::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Query::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Query::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Query::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Query::Begin", method<7, void>}, {"ID3D10Query::End", method<8, void>},
    {"ID3D10Query::GetData", method<9, HRESULT, Place, uint32_t, uint32_t>},
    {"ID3D10Query::GetDataSize", method<10, uint32_t>},
    {"ID3D10Query::GetDesc", method<11, void, Place>},
    {"ID3D10Predicate::QueryInterface", com_query}, {"ID3D10Predicate::AddRef", com_addref}, {"ID3D10Predicate::Release", com_release},
    {"ID3D10Predicate::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Predicate::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Predicate::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Predicate::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Predicate::Begin", method<7, void>}, {"ID3D10Predicate::End", method<8, void>},
    {"ID3D10Predicate::GetData", method<9, HRESULT, Place, uint32_t, uint32_t>},
    {"ID3D10Predicate::GetDataSize", method<10, uint32_t>},
    {"ID3D10Predicate::GetDesc", method<11, void, Place>},
    {"ID3D10Counter::QueryInterface", com_query}, {"ID3D10Counter::AddRef", com_addref}, {"ID3D10Counter::Release", com_release},
    {"ID3D10Counter::GetDevice", method<3, void, Out<Name_ID3D10Device1>>},
    {"ID3D10Counter::GetPrivateData", method<4, HRESULT, Place, Place, Place>},
    {"ID3D10Counter::SetPrivateData", method<5, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Counter::SetPrivateDataInterface", method<6, HRESULT, Place, Object>},
    {"ID3D10Counter::Begin", method<7, void>}, {"ID3D10Counter::End", method<8, void>},
    {"ID3D10Counter::GetData", method<9, HRESULT, Place, uint32_t, uint32_t>},
    {"ID3D10Counter::GetDataSize", method<10, uint32_t>},
    {"ID3D10Counter::GetDesc", method<11, void, Place>},
    {"ID3D10Multithread::QueryInterface", com_query}, {"ID3D10Multithread::AddRef", com_addref}, {"ID3D10Multithread::Release", com_release},
    {"ID3D10Multithread::Enter", method<3, void>}, {"ID3D10Multithread::Leave", method<4, void>},
    {"ID3D10Multithread::SetMultithreadProtected", method<5, uint32_t, uint32_t>},
    {"ID3D10Multithread::GetMultithreadProtected", method<6, uint32_t>},
    {nullptr, nullptr}
};
