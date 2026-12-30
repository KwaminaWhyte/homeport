// Direct3D 10 and 10.1 for 64-bit programs: DXVK's own objects, whose structures are the program's already. What d3d10.dll has
// around shaders is in bridge64_compiler.cpp.
#include "bridge64_d3d10.h"

static void no_counters(Cpu64 *c, uint64_t) // D3D10_COUNTER_INFO
{
    if (c->rdx) std::memset(reinterpret_cast<void *>(c->rdx), 0, 12);
    finish64(c, 0);
}
#define WIDE64(I, name) Method64{slot64(&I::name), no_counters, #I "::" #name}

#include "interfaces64_d3d10.inc"
void bridge_objects_d3d10_64() { know_interfaces64_d3d10(); }

static HRESULT create(IUnknown *adapter, UINT kind, void *software, UINT flags, UINT level, const kit_d3d11_swap_chain_desc *desc, void **chain, ID3D10Device1 **device)
{
    static const GUID swap_chain = {0x310d36a0, 0xd2e7, 0x4c0a, {0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a}};
    const HRESULT result = kit_d3d10_create_device(adapter, kind, software, flags, level, desc, chain, reinterpret_cast<void **>(device));
    if (result >= 0 && chain && *chain) com_seen_iid64(swap_chain, *chain);
    return result;
}
static HRESULT own_D3D10CreateDevice(IUnknown *adapter, UINT kind, void *software, UINT flags, UINT, ID3D10Device1 **device)
    { return create(adapter, kind, software, flags, 0xa000, nullptr, nullptr, device); } // D3D10_FEATURE_LEVEL_10_0
static HRESULT own_D3D10CreateDeviceAndSwapChain(IUnknown *adapter, UINT kind, void *software, UINT flags, UINT, const kit_d3d11_swap_chain_desc *desc, void **chain, ID3D10Device1 **device)
    { return create(adapter, kind, software, flags, 0xa000, desc, chain, device); }
static HRESULT own_D3D10CreateDevice1(IUnknown *adapter, UINT kind, void *software, UINT flags, UINT level, UINT, ID3D10Device1 **device)
    { return create(adapter, kind, software, flags, level, nullptr, nullptr, device); }
static HRESULT own_D3D10CreateDeviceAndSwapChain1(IUnknown *adapter, UINT kind, void *software, UINT flags, UINT level, UINT, const kit_d3d11_swap_chain_desc *desc, void **chain,
                                                  ID3D10Device1 **device)
    { return create(adapter, kind, software, flags, level, desc, chain, device); }

// The best profile of a device: 4.1 from feature level 10.1 on.
static const char *best(ID3D10Device1 *device, const char *four, const char *four_one) { return !device ? nullptr : device->GetFeatureLevel() >= 0xa100 ? four_one : four; }
static const char *own_D3D10GetVertexShaderProfile(ID3D10Device1 *device) { return best(device, "vs_4_0", "vs_4_1"); }
static const char *own_D3D10GetGeometryShaderProfile(ID3D10Device1 *device) { return best(device, "gs_4_0", "gs_4_1"); }
static const char *own_D3D10GetPixelShaderProfile(ID3D10Device1 *device) { return best(device, "ps_4_0", "ps_4_1"); }

BRIDGE_TABLE64(guest_d3d10_64) {
    OWN64(D3D10CreateDevice), OWN64(D3D10CreateDeviceAndSwapChain), OWN64(D3D10CreateDevice1), OWN64(D3D10CreateDeviceAndSwapChain1),
    OWN64(D3D10GetVertexShaderProfile), OWN64(D3D10GetGeometryShaderProfile), OWN64(D3D10GetPixelShaderProfile), {nullptr, nullptr, nullptr},
};
