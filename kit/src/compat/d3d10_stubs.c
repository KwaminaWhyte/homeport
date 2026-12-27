/* Direct3D 10 when a program does not link the DXVK libraries. The real function in kit/src/d3d10 wins when
 * kit_use_d3d10 is used. */
#include "../d3d10/kit_d3d10_host.h"

__attribute__((weak)) int32_t kit_d3d10_create_device(const void *adapter, uint32_t driver_type, void *software,
    uint32_t flags, uint32_t feature_level, const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device)
{
    (void)adapter, (void)driver_type, (void)software, (void)flags, (void)feature_level, (void)swap_chain_desc;
    if (swap_chain) *swap_chain = 0;
    if (device) *device = 0;
    return (int32_t)0x80004001;
}
