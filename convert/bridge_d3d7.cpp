// Direct3D 3 to 7 for converted games: the main objects and what they make, but for the devices, which have their own file.
#include "bridge_d3d7.h"

#include <map>

enum : uint32_t { DEVICE_DESC_SIZE = sizeof(D3DDEVICEDESC) };

static HRESULT CALLBACK tell_device(GUID *guid, LPSTR description, LPSTR name, LPD3DDEVICEDESC hal, LPD3DDEVICEDESC hel, LPVOID to)
{
    auto listener = static_cast<const Listener *>(to);
    uint32_t second = listener->room + DEVICE_DESC_SIZE;
    if (hal) std::memcpy(&M8(listener->room), hal, DEVICE_DESC_SIZE);
    if (hel) std::memcpy(&M8(second), hel, DEVICE_DESC_SIZE);
    return listener->tell({kept_copy(guid, sizeof *guid), kept_text(description), kept_text(name), hal ? listener->room : 0, hel ? second : 0, listener->context});
}
static HRESULT CALLBACK tell_device7(LPSTR description, LPSTR name, LPD3DDEVICEDESC7 desc, LPVOID to)
{
    auto listener = static_cast<const Listener *>(to);
    std::memcpy(&M8(listener->room), desc, sizeof *desc);
    return listener->tell({kept_text(description), kept_text(name), listener->room, listener->context});
}
template <class I> static void d3d_EnumDevices(Cpu *c)
{
    Listener listener(argument(c, 1), argument(c, 2), 2 * DEVICE_DESC_SIZE);
    auto d3d = static_cast<I *>(com_object(argument(c, 0)));
    HRESULT result;
    if constexpr (std::is_same_v<I, IDirect3D7>) result = d3d->EnumDevices(listener.callback ? tell_device7 : nullptr, &listener);
    else result = d3d->EnumDevices(listener.callback ? tell_device : nullptr, &listener);
    finish(c, static_cast<uint32_t>(result), 3);
}
template <class I> static void d3d_EnumZBufferFormats(Cpu *c)
{
    Listener listener(argument(c, 2), argument(c, 3), sizeof(DDPIXELFORMAT));
    auto d3d = static_cast<I *>(com_object(argument(c, 0)));
    finish(c, static_cast<uint32_t>(d3d->EnumZBufferFormats(*pointer<GUID>(argument(c, 1)), listener.callback ? tell_format : nullptr, &listener)), 4);
}
// The result holds a GUID and two descriptions, of the version that the size says.
template <class I> static void d3d_FindDevice(Cpu *c)
{
    uint32_t to = argument(c, 2);
    D3DFINDDEVICERESULT found = {};
    uint32_t size = to ? std::min<uint32_t>(M32(to), sizeof found) : 0;
    if (to) std::memcpy(&found, &M8(to), std::max(size, 4u));
    auto d3d = static_cast<I *>(com_object(argument(c, 0)));
    HRESULT result = d3d->FindDevice(plain_memory<D3DFINDDEVICESEARCH>(argument(c, 1)), to ? &found : nullptr);
    if (SUCCEEDED(result)) std::memcpy(&M8(to), &found, size);
    finish(c, static_cast<uint32_t>(result), 3);
}

template <> struct Argument<LPD3DTRANSFORMDATA, false> { // 52 bytes
    uint32_t value;
    D3DTRANSFORMDATA data = {};
    LPD3DTRANSFORMDATA get()
    {
        if (!value) return nullptr;
        data.dwSize = host_size<D3DTRANSFORMDATA>(value, 52);
        data.lpIn = plain_memory<void>(M32(value + 4)), data.dwInSize = M32(value + 8);
        data.lpOut = plain_memory<void>(M32(value + 12)), data.dwOutSize = M32(value + 16);
        data.lpHOut = plain_memory<D3DHVERTEX>(M32(value + 20));
        std::memcpy(&data.dwClip, &M8(value + 24), 28);
        return &data;
    }
    void done()
    {
        if (value) std::memcpy(&M8(value + 24), &data.dwClip, 28);
    }
};
static_assert(offsetof(D3DTRANSFORMDATA, drExtent) == offsetof(D3DTRANSFORMDATA, dwClip) + 12);
template <> struct Argument<LPD3DLIGHTDATA, false> { // 20 bytes
    uint32_t value;
    D3DLIGHTDATA data = {};
    LPD3DLIGHTDATA get()
    {
        if (!value) return nullptr;
        data = {host_size<D3DLIGHTDATA>(value, 20), plain_memory<D3DLIGHTINGELEMENT>(M32(value + 4)), M32(value + 8),
                plain_memory<D3DTLVERTEX>(M32(value + 12)), M32(value + 16)};
        return &data;
    }
    void done() {}
};

// Buffers whose memory is not the program's are lent as a copy while they are locked.
struct BufferLoan { uint32_t guest, size; void *host; bool written; };
static std::map<IUnknown *, BufferLoan> buffer_loans;

static uint32_t lend(IUnknown *buffer, void *memory, uint32_t size, bool written)
{
    if (!memory) return 0;
    if (in_guest(memory)) return guest_address(memory);
    BufferLoan &loan = buffer_loans[buffer];
    if (loan.guest) guest_free(loan.guest);
    loan = {guest_copy(memory, size), size, memory, written};
    return loan.guest;
}
static void take_back(IUnknown *buffer, bool keep)
{
    auto found = buffer_loans.find(buffer);
    if (found == buffer_loans.end()) return;
    if (keep && found->second.written) std::memcpy(found->second.host, &M8(found->second.guest), found->second.size);
    guest_free(found->second.guest);
    buffer_loans.erase(found);
}
static void buffer_Release(Cpu *c)
{
    IUnknown *buffer = com_any_object(argument(c, 0));
    com_release(c);
    if (!c->eax) take_back(buffer, false);
}
template <class I> static void buffer_Unlock(Cpu *c)
{
    auto buffer = static_cast<I *>(com_object(argument(c, 0)));
    take_back(buffer, true);
    finish(c, static_cast<uint32_t>(buffer->Unlock()), 1);
}
static void execute_Lock(Cpu *c)
{
    auto buffer = static_cast<IDirect3DExecuteBuffer *>(com_object(argument(c, 0)));
    Argument<LPD3DEXECUTEBUFFERDESC> desc{argument(c, 1)};
    HRESULT result = buffer->Lock(desc.get());
    if (SUCCEEDED(result)) {
        M32(desc.value + 4) = desc.desc.dwFlags, M32(desc.value + 8) = desc.desc.dwCaps, M32(desc.value + 12) = desc.desc.dwBufferSize;
        M32(desc.value + 16) = lend(buffer, desc.desc.lpData, desc.desc.dwBufferSize, true);
    }
    finish(c, static_cast<uint32_t>(result), 2);
}
static HRESULT CALLBACK tell_offset(LPVOID to, DWORD offset)
{
    auto listener = static_cast<const Listener *>(to);
    return listener->tell({listener->context, offset});
}
static void execute_Validate(Cpu *c)
{
    auto buffer = static_cast<IDirect3DExecuteBuffer *>(com_object(argument(c, 0)));
    Listener listener(argument(c, 2), argument(c, 3), 0);
    finish(c, static_cast<uint32_t>(buffer->Validate(plain_memory<DWORD>(argument(c, 1)), listener.callback ? tell_offset : nullptr, &listener, argument(c, 4))), 5);
}
template <class I> static void vertices_Lock(Cpu *c)
{
    auto buffer = static_cast<I *>(com_object(argument(c, 0)));
    uint32_t flags = argument(c, 1), to = argument(c, 2), size_at = argument(c, 3);
    void *memory = nullptr;
    DWORD size = 0;
    HRESULT result = buffer->Lock(flags, to ? &memory : nullptr, &size);
    if (to) M32(to) = SUCCEEDED(result) ? lend(buffer, memory, size, !(flags & DDLOCK_READONLY)) : 0;
    if (size_at && SUCCEEDED(result)) M32(size_at) = size;
    finish(c, static_cast<uint32_t>(result), 4);
}

#define VIEWPORT_METHODS(I) \
    UNKNOWN(I), METHOD(I, Initialize), METHOD(I, GetViewport), METHOD(I, SetViewport), METHOD(I, TransformVertices), METHOD(I, LightElements), \
    METHOD(I, SetBackground), METHOD(I, GetBackground), METHOD(I, SetBackgroundDepth), METHOD(I, GetBackgroundDepth), METHOD(I, Clear), \
    METHOD(I, AddLight), METHOD(I, DeleteLight), METHOD(I, NextLight)
#define VERTEX_BUFFER_METHODS(I) \
    {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", buffer_Release}, {#I "::Lock", vertices_Lock<I>}, \
    {#I "::Unlock", buffer_Unlock<I>}, METHOD(I, ProcessVertices), METHOD(I, GetVertexBufferDesc), METHOD(I, Optimize)

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_d3d7) {
    UNKNOWN(IDirect3D), METHOD(IDirect3D, Initialize), {"IDirect3D::EnumDevices", d3d_EnumDevices<IDirect3D>}, METHOD(IDirect3D, CreateLight),
    METHOD(IDirect3D, CreateMaterial), METHOD(IDirect3D, CreateViewport), {"IDirect3D::FindDevice", d3d_FindDevice<IDirect3D>},

    UNKNOWN(IDirect3D2), {"IDirect3D2::EnumDevices", d3d_EnumDevices<IDirect3D2>}, METHOD(IDirect3D2, CreateLight), METHOD(IDirect3D2, CreateMaterial),
    METHOD(IDirect3D2, CreateViewport), {"IDirect3D2::FindDevice", d3d_FindDevice<IDirect3D2>}, METHOD(IDirect3D2, CreateDevice),

    UNKNOWN(IDirect3D3), {"IDirect3D3::EnumDevices", d3d_EnumDevices<IDirect3D3>}, METHOD(IDirect3D3, CreateLight), METHOD(IDirect3D3, CreateMaterial),
    METHOD(IDirect3D3, CreateViewport), {"IDirect3D3::FindDevice", d3d_FindDevice<IDirect3D3>}, METHOD(IDirect3D3, CreateDevice),
    METHOD(IDirect3D3, CreateVertexBuffer), {"IDirect3D3::EnumZBufferFormats", d3d_EnumZBufferFormats<IDirect3D3>}, METHOD(IDirect3D3, EvictManagedTextures),

    UNKNOWN(IDirect3D7), {"IDirect3D7::EnumDevices", d3d_EnumDevices<IDirect3D7>}, METHOD(IDirect3D7, CreateDevice), METHOD(IDirect3D7, CreateVertexBuffer),
    {"IDirect3D7::EnumZBufferFormats", d3d_EnumZBufferFormats<IDirect3D7>}, METHOD(IDirect3D7, EvictManagedTextures),

    {"IDirect3DExecuteBuffer::QueryInterface", com_query}, {"IDirect3DExecuteBuffer::AddRef", com_addref}, {"IDirect3DExecuteBuffer::Release", buffer_Release},
    METHOD(IDirect3DExecuteBuffer, Initialize), {"IDirect3DExecuteBuffer::Lock", execute_Lock}, {"IDirect3DExecuteBuffer::Unlock", buffer_Unlock<IDirect3DExecuteBuffer>},
    METHOD(IDirect3DExecuteBuffer, SetExecuteData), METHOD(IDirect3DExecuteBuffer, GetExecuteData), {"IDirect3DExecuteBuffer::Validate", execute_Validate},
    METHOD(IDirect3DExecuteBuffer, Optimize),

    UNKNOWN(IDirect3DLight), METHOD(IDirect3DLight, Initialize), METHOD(IDirect3DLight, SetLight), METHOD(IDirect3DLight, GetLight),

    UNKNOWN(IDirect3DMaterial), METHOD(IDirect3DMaterial, Initialize), METHOD(IDirect3DMaterial, SetMaterial), METHOD(IDirect3DMaterial, GetMaterial),
    METHOD(IDirect3DMaterial, GetHandle), METHOD(IDirect3DMaterial, Reserve), METHOD(IDirect3DMaterial, Unreserve),
    UNKNOWN(IDirect3DMaterial2), METHOD(IDirect3DMaterial2, SetMaterial), METHOD(IDirect3DMaterial2, GetMaterial), METHOD(IDirect3DMaterial2, GetHandle),
    UNKNOWN(IDirect3DMaterial3), METHOD(IDirect3DMaterial3, SetMaterial), METHOD(IDirect3DMaterial3, GetMaterial), METHOD(IDirect3DMaterial3, GetHandle),

    UNKNOWN(IDirect3DTexture), METHOD(IDirect3DTexture, Initialize), METHOD(IDirect3DTexture, GetHandle), METHOD(IDirect3DTexture, PaletteChanged),
    METHOD(IDirect3DTexture, Load), METHOD(IDirect3DTexture, Unload),
    UNKNOWN(IDirect3DTexture2), METHOD(IDirect3DTexture2, GetHandle), METHOD(IDirect3DTexture2, PaletteChanged), METHOD(IDirect3DTexture2, Load),

    VIEWPORT_METHODS(IDirect3DViewport),
    VIEWPORT_METHODS(IDirect3DViewport2), METHOD(IDirect3DViewport2, GetViewport2), METHOD(IDirect3DViewport2, SetViewport2),
    VIEWPORT_METHODS(IDirect3DViewport3), METHOD(IDirect3DViewport3, GetViewport2), METHOD(IDirect3DViewport3, SetViewport2),
    METHOD(IDirect3DViewport3, SetBackgroundDepth2), METHOD(IDirect3DViewport3, GetBackgroundDepth2), METHOD(IDirect3DViewport3, Clear2),

    VERTEX_BUFFER_METHODS(IDirect3DVertexBuffer),
    VERTEX_BUFFER_METHODS(IDirect3DVertexBuffer7), METHOD(IDirect3DVertexBuffer7, ProcessVerticesStrided),
    {nullptr, nullptr},
};
