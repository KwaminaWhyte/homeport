/* Direct3D 11 and DXGI when a program does not link the DXVK libraries, such as an old converted game.
 * The real functions in kit/src/d3d11 win when kit_use_d3d11 is used. */
#include "../d3d11/kit_d3d11_host.h"

#define WEAK __attribute__((weak))

WEAK int32_t kit_d3d11_create_device(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version, void **device,
    uint32_t *chosen_feature_level, void **immediate_context)
{
    (void)adapter, (void)driver_type, (void)software, (void)flags, (void)feature_levels, (void)feature_level_count;
    (void)sdk_version, (void)device, (void)chosen_feature_level, (void)immediate_context;
    return (int32_t)0x80004001;
}

WEAK int32_t kit_d3d11_create_device_and_swap_chain(const void *adapter, uint32_t driver_type, void *software,
    uint32_t flags, const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version,
    const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device,
    uint32_t *chosen_feature_level, void **immediate_context)
{
    (void)adapter, (void)driver_type, (void)software, (void)flags, (void)feature_levels, (void)feature_level_count;
    (void)sdk_version, (void)swap_chain_desc, (void)swap_chain, (void)device, (void)chosen_feature_level, (void)immediate_context;
    return (int32_t)0x80004001;
}

WEAK int32_t kit_dxgi_create_factory(const void *iid, void **factory) { (void)iid, (void)factory; return (int32_t)0x80004001; }
WEAK int32_t kit_dxgi_create_factory1(const void *iid, void **factory) { (void)iid, (void)factory; return (int32_t)0x80004001; }
WEAK int32_t kit_dxgi_create_factory2(uint32_t flags, const void *iid, void **factory)
{ (void)flags, (void)iid, (void)factory; return (int32_t)0x80004001; }
