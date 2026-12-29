// Direct3D 11 and DXGI for 64-bit programs: DXVK's own objects, whose structures are the program's already.
#include "bridge64_d3d11.h"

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
// The bytes after the name in DXGI_OUTPUT_DESC, and in the four of an adapter.
template <class I> constexpr GuestCall64 wide64(int slot)
{
    if constexpr (std::is_base_of_v<IDXGIOutput, I>) return wide_method<32, 32>;
    else return slot == 8 ? wide_method<128, 48> : slot == 10 ? wide_method<128, 56> : wide_method<128, 64>;
}
#define WIDE64(I, name) Method64{slot64(&I::name), wide64<I>(slot64(&I::name)), #I "::" #name}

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
