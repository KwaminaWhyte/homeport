// Direct3D 12 for 64-bit programs: the objects of the kit's own layer (kit/src/d3d12), whose structures are the program's already.
#include "bridge64_d3d12.h"
#include "threads64.h"
#include "found_dll.h"
#include "../../kit/src/window/clock.h"

#include <unistd.h>

#include <cstdio>

static bool reached(ID3D12Fence *fence, UINT64 value) { return fence->GetCompletedValue() >= value; }

// Without an event it returns when the value is reached, and another thread of the program's may have to do that.
static void fence_event(Cpu64 *c, uint64_t target)
{
    if (c->r8) return method64<&ID3D12Fence::KitSetEventOnCompletion>(c, target);
    auto *fence = reinterpret_cast<ID3D12Fence *>(c->rcx);
    const UINT64 value = c->rdx;
    guest_waits_outside(true);
    guest_wait([=] { return reached(fence, value); }, INFINITE, {"a fence of Direct3D 12"});
    guest_waits_outside(false);
    finish64(c, S_OK);
}

static void fences_event(Cpu64 *c, uint64_t target)
{
    auto *const *fences = reinterpret_cast<ID3D12Fence *const *>(c->rdx);
    const auto *values = reinterpret_cast<const UINT64 *>(c->r8);
    const UINT count = static_cast<UINT>(c->r9), any = static_cast<UINT>(argument64(c, 4));
    bool whole = fences && values && count && any <= 1;
    for (UINT i = 0; whole && i < count; ++i) whole = fences[i];
    if (argument64(c, 5) || !whole) return method64<&ID3D12Device1::KitSetEventOnMultipleFenceCompletion>(c, target);
    guest_waits_outside(true);
    guest_wait([=] {
        UINT there = 0;
        for (UINT i = 0; i < count; ++i) there += reached(fences[i], values[i]);
        return any ? there > 0 : there == count;
    }, INFINITE, {"several fences of Direct3D 12"});
    guest_waits_outside(false);
    finish64(c, S_OK);
}

// The GPU works in real time, which a virtual clock would run ahead of, to the end of the program's next wait. So with one
// the GPU's work takes no time: the call returns once the fence has its value.
static void queue_signal(Cpu64 *c, uint64_t target)
{
    auto *fence = reinterpret_cast<ID3D12Fence *>(c->rdx);
    const UINT64 value = c->r8;
    method64<&ID3D12CommandQueue::KitSignal>(c, target);
    if (static_cast<HRESULT>(c->rax) < 0 || !kit_clock_is_virtual()) return;
    for (int i = 0; i < 20000 && !reached(fence, value); ++i) usleep(100);
    if (!reached(fence, value)) guest_waits_outside(true); // the queue itself waits, perhaps for this program
}
#define WIDE64(I, name) Method64{slot64(&I::name), std::is_same_v<I, ID3D12Fence> ? fence_event : std::is_same_v<I, ID3D12Device1> ? fences_event : queue_signal, #I "::" #name}

#include "interfaces64_d3d12.inc"
void bridge_objects_d3d12_64() { know_interfaces64_d3d12(); }

static HRESULT refused(const char *what, void **out)
{
    std::fprintf(stderr, "Direct3D 12: the kit does not have %s\n", what);
    if (out) *out = nullptr;
    return E_NOTIMPL;
}

static HRESULT own_D3D12CreateDevice(IUnknown *adapter, UINT level, REFIID iid, void **device)
{
    const HRESULT hr = kit_d3d12_create_device(adapter, level, &iid, device);
    guest_level_asked(level, hr == static_cast<HRESULT>(0x887a0004u), device && *device); // DXGI_ERROR_UNSUPPORTED
    return hr;
}
static HRESULT own_D3D12GetDebugInterface(REFIID iid, void **debug) { return kit_d3d12_get_debug_interface(&iid, debug); }
// Words about a mistake come with a call that failed, and the bridge looks only at what the others give.
static HRESULT with_words(HRESULT hr, ID3D10Blob **error)
{
    if (hr < 0 && error && *error) com_seen(*error);
    return hr;
}
static HRESULT own_D3D12SerializeRootSignature(const Struct12 *desc, UINT version, ID3D10Blob **blob, ID3D10Blob **error)
{
    if (error) *error = nullptr;
    return with_words(kit_d3d12_serialize_root_signature(desc, version, reinterpret_cast<void **>(blob), reinterpret_cast<void **>(error)), error);
}
static HRESULT own_D3D12SerializeVersionedRootSignature(const Struct12 *desc, ID3D10Blob **blob, ID3D10Blob **error)
{
    if (error) *error = nullptr;
    return with_words(kit_d3d12_serialize_versioned_root_signature(desc, reinterpret_cast<void **>(blob), reinterpret_cast<void **>(error)), error);
}
static HRESULT own_D3D12CreateRootSignatureDeserializer(const void *data, SIZE_T size, REFIID iid, void **out)
{
    return kit_d3d12_create_root_signature_deserializer(data, size, &iid, out);
}
static HRESULT own_D3D12CreateVersionedRootSignatureDeserializer(const void *data, SIZE_T size, REFIID iid, void **out)
{
    return kit_d3d12_create_root_signature_deserializer(data, size, &iid, out);
}
static HRESULT own_D3D12EnableExperimentalFeatures(UINT, const GUID *, void *, UINT *) { return refused("D3D12EnableExperimentalFeatures", nullptr); }
static HRESULT own_D3D12GetInterface(REFCLSID, REFIID, void **out) { return refused("D3D12GetInterface", out); }

// Microsoft's import library names two of them by their numbers.
#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_d3d12_64) {
    OWN64(D3D12CreateDevice), SAME64("D3D12#101", own_D3D12CreateDevice), OWN64(D3D12GetDebugInterface), SAME64("D3D12#102", own_D3D12GetDebugInterface),
    OWN64(D3D12SerializeRootSignature), OWN64(D3D12SerializeVersionedRootSignature), OWN64(D3D12CreateRootSignatureDeserializer),
    OWN64(D3D12CreateVersionedRootSignatureDeserializer), OWN64(D3D12EnableExperimentalFeatures), OWN64(D3D12GetInterface),
    {nullptr, nullptr, nullptr},
};
