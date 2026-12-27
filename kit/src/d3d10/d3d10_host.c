/* Direct3D 10's entry point. Windows, displays and pictures are those of Direct3D 11, in d3d11_host.c. */
#include "../d3d9/kit_d3d9_host.h"
#include "kit_d3d10_host.h"

#include <stddef.h>

const kit_d3d9_host *kit_d3d11_prepare(void); /* d3d11_host.c */

/* From libdxvk_d3d11.dylib. */
int32_t kit_dxvk_create_d3d10(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    uint32_t feature_level, const void *swap_chain_desc, void **swap_chain, void **device, const kit_d3d9_host *host);

enum { INVALID_ARGUMENT = (int32_t)0x80070057, DRIVER_SOFTWARE = 3, DRIVER_WARP = 5, UNKNOWN_11 = 0, HARDWARE_11 = 1 };

int32_t kit_d3d10_create_device(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    uint32_t feature_level, const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device)
{
    if (swap_chain) *swap_chain = NULL;
    if (device) *device = NULL;
    /* A software driver is a DLL of the program's own, which cannot run here. The reference, null and WARP drivers
     * draw the same pictures as the hardware, so the hardware answers for them. */
    if (driver_type == DRIVER_SOFTWARE || driver_type > DRIVER_WARP || software) return INVALID_ARGUMENT;
    /* Direct3D 11 wants no kind of driver beside an adapter; Direct3D 10 allows both. */
    return kit_dxvk_create_d3d10(adapter, adapter ? UNKNOWN_11 : HARDWARE_11, NULL, flags, feature_level,
        swap_chain_desc, swap_chain, device, kit_d3d11_prepare());
}
