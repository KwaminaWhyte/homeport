/* Direct3D 11 and DXGI for the kit. The drawing is DXVK's; these calls tell it which window to draw in. */
#ifndef KIT_D3D11_HOST_H
#define KIT_D3D11_HOST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The same layout as DXGI_SWAP_CHAIN_DESC on 64-bit Windows, and as DXVK sees it. */
typedef struct kit_d3d11_swap_chain_desc {
    uint32_t width, height;
    uint32_t refresh_num, refresh_den;
    uint32_t format, scanline, scaling;
    uint32_t sample_count, sample_quality;
    uint32_t buffer_usage, buffer_count;
    void *output_window;
    int32_t windowed;
    uint32_t swap_effect, flags;
} kit_d3d11_swap_chain_desc;

/* HRESULT from the kit's Direct3D 11, in the same order as D3D11CreateDevice and its swap chain cousin. */
int32_t kit_d3d11_create_device(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version, void **device,
    uint32_t *chosen_feature_level, void **immediate_context);
int32_t kit_d3d11_create_device_and_swap_chain(const void *adapter, uint32_t driver_type, void *software,
    uint32_t flags, const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version,
    const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device,
    uint32_t *chosen_feature_level, void **immediate_context);

/* What DXVK asks the kit about windows, for the kit's Direct3D 12, whose swap chains DXGI hands to it. */
const struct kit_d3d9_host *kit_d3d11_window_host(void);
/* The same with its settings made: for Vulkan (kit/src/vulkan), which a program can use without Direct3D. */
const struct kit_d3d9_host *kit_d3d11_prepare(void);

int32_t kit_dxgi_create_factory(const void *iid, void **factory);
int32_t kit_dxgi_create_factory1(const void *iid, void **factory);
int32_t kit_dxgi_create_factory2(uint32_t flags, const void *iid, void **factory);

#ifdef __cplusplus
}
#endif
#endif
