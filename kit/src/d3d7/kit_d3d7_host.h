/* What D7VK exports as built by the kit. D7VK is DXVK's Direct3D 9 with Direct3D 3 to 7 on top: it wraps a DirectDraw,
 * here the kit's, and draws the 3D itself. It asks about windows through the Direct3D 9 host.
 * Included by the kit and, through our patch, by D7VK, whose windows.h differs from the kit's; so only plain types here. */
#ifndef KIT_D3D7_HOST_H
#define KIT_D3D7_HOST_H

#include "../d3d9/kit_d3d9_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Takes over the caller's reference to a DirectDraw object of the kit and gives back one that has Direct3D too. version is
 * 1 for an IDirectDraw and 7 for an IDirectDraw7. The result is an HRESULT; on failure the object is still the caller's. */
int32_t kit_dxvk_wrap_ddraw(void *ddraw, int version, const kit_d3d9_host *host, void **wrapped);
/* The same for a clipper made by DirectDrawCreateClipper. */
int32_t kit_dxvk_wrap_clipper(void *clipper, void **wrapped);
/* From now on changed is called with 1 for each new Direct3D device and with -1 for each that goes. While there is one, a
 * Present shows the picture; what DirectDraw draws on the primary surface meanwhile is the kit's to show. */
void kit_dxvk_wrap_devices(void (*changed)(int more));

#ifdef __cplusplus
}
#endif

#endif
