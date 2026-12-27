/* What DXVK's Direct3D 8 exports as built by the kit. It draws with DXVK's Direct3D 9, so it is given the same host.
 * Included by the kit and, through our patch, by DXVK; so only plain types here. */
#ifndef KIT_D3D8_HOST_H
#define KIT_D3D8_HOST_H

#include "../d3d9/kit_d3d9_host.h"

#ifdef __cplusplus
extern "C" {
#endif

struct IDirect3D8;

struct IDirect3D8 *kit_dxvk_create_d3d8(unsigned sdk_version, const kit_d3d9_host *host);

#ifdef __cplusplus
}
#endif

#endif
