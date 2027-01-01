// Direct3D 11 and DXGI for 64-bit programs: DXVK's own objects, whose structures are the program's already.
#include "bridge64_d3d11.h"
#include "threads64.h"

// DXVK writes the name at the start of a structure with 4 bytes a character. Letters is how many there are, Rest what follows.
template <int Letters, size_t Rest> static HRESULT wide_desc(void *object, uint64_t target, uint8_t *out)
{
    if (!out) return static_cast<HRESULT>(0x887a0001u); // DXGI_ERROR_INVALID_CALL
    alignas(8) uint8_t wide[Letters * 4 + Rest] = {};
    const HRESULT result = reinterpret_cast<HRESULT (*)(void *, void *)>(target)(object, wide);
    if (result < 0) return result;
    for (size_t i = 0; i < Letters; ++i) std::memcpy(out + 2 * i, wide + 4 * i, 2);
    std::memcpy(out + Letters * 2, wide + Letters * 4, Rest);
    return result;
}
template <int Letters, size_t Rest> static void wide_method(Cpu64 *c, uint64_t target)
{
    finish64(c, static_cast<uint32_t>(wide_desc<Letters, Rest>(reinterpret_cast<void *>(c->rcx), target, reinterpret_cast<uint8_t *>(c->rdx))));
}
// The program waits for the screen from here on: a virtual clock must give it real time.
static void frame_event(Cpu64 *c, uint64_t target)
{
    method64<&IDXGISwapChain2::KitGetFrameLatencyWaitableObject>(c, target);
    guest_waits_outside(true);
}
// The bytes after the name in the two of an output (the second also has its colours), and in the four of an adapter.
template <class I> constexpr GuestCall64 wide64(int slot)
{
    if constexpr (std::is_base_of_v<IDXGISwapChain, I>) return frame_event;
    else if constexpr (std::is_base_of_v<IDXGIOutput, I>) return slot == 7 ? wide_method<32, 32> : wide_method<32, 88>;
    else return slot == 8 ? wide_method<128, 48> : slot == 10 ? wide_method<128, 56> : wide_method<128, 64>;
}
#define WIDE64(I, name) Method64{slot64(&I::name), wide64<I>(slot64(&I::name)), #I "::" #name}

namespace {
SHOWS64(IDXGISwapChain, Present) SHOWS64(IDXGISwapChain1, Present1)
// Whoever has it may be another thread of the program, so they run meanwhile.
template <> void method64<&IDXGIKeyedMutex::AcquireSync>(Cpu64 *c, uint64_t target)
{
    HRESULT result = S_OK;
    auto acquire = reinterpret_cast<HRESULT (*)(uint64_t, uint64_t, DWORD)>(target);
    guest_wait([&] { return (result = acquire(c->rcx, c->rdx, 0)) != static_cast<HRESULT>(WAIT_TIMEOUT); }, static_cast<uint32_t>(c->r8), {"a picture that two devices share"});
    finish64(c, static_cast<uint32_t>(result));
}
}
#include "interfaces64_d3d11.inc"
void bridge_objects_d3d11_64() { know_interfaces64_d3d11(); }

static HRESULT own_D3D11CreateDevice(IUnknown *adapter, UINT kind, void *software, UINT flags, const UINT *levels, UINT count, UINT sdk, ID3D11Device **device, UINT *chosen,
                                     ID3D11DeviceContext **context)
{
    return kit_d3d11_create_device(adapter, kind, software, flags, levels, count, sdk, reinterpret_cast<void **>(device), chosen, reinterpret_cast<void **>(context));
}
static HRESULT own_D3D11CreateDeviceAndSwapChain(IUnknown *adapter, UINT kind, void *software, UINT flags, const UINT *levels, UINT count, UINT sdk,
                                                 const kit_d3d11_swap_chain_desc *desc, IDXGISwapChain **chain, ID3D11Device **device, UINT *chosen, ID3D11DeviceContext **context)
{
    return kit_d3d11_create_device_and_swap_chain(adapter, kind, software, flags, levels, count, sdk, desc, reinterpret_cast<void **>(chain), reinterpret_cast<void **>(device),
                                                  chosen, reinterpret_cast<void **>(context));
}
static HRESULT own_CreateDXGIFactory(REFIID iid, void **factory) { return kit_dxgi_create_factory(&iid, factory); }
static HRESULT own_CreateDXGIFactory1(REFIID iid, void **factory) { return kit_dxgi_create_factory1(&iid, factory); }
static HRESULT own_CreateDXGIFactory2(UINT flags, REFIID iid, void **factory) { return kit_dxgi_create_factory2(flags, &iid, factory); }

BRIDGE_TABLE64(guest_d3d11_64) {
    OWN64(D3D11CreateDevice), OWN64(D3D11CreateDeviceAndSwapChain), OWN64(CreateDXGIFactory), OWN64(CreateDXGIFactory1), OWN64(CreateDXGIFactory2),
    {nullptr, nullptr, nullptr},
};
