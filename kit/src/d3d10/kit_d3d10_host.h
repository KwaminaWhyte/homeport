/* Direct3D 10 and 10.1 for the kit. The drawing is DXVK's, in the same library as Direct3D 11. */
#ifndef KIT_D3D10_HOST_H
#define KIT_D3D10_HOST_H

#include "../d3d11/kit_d3d11_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* D3D10CreateDevice, D3D10CreateDevice1 and their swap chain cousins in one. driver_type is a D3D10_DRIVER_TYPE and
 * feature_level a D3D10_FEATURE_LEVEL1: 0xa000 for Direct3D 10. The swap chain's two arguments may be NULL. The device
 * is an ID3D10Device1. */
int32_t kit_d3d10_create_device(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    uint32_t feature_level, const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device);

#ifdef __cplusplus
}
#endif
#endif
