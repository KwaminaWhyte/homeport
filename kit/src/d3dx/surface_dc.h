/* Drawing with GDI on a Direct3D 9 surface: what IDirect3DSurface9::GetDC and ReleaseDC do on Windows, and DXVK cannot here. */
#ifndef KIT_D3D9_SURFACE_DC_H
#define KIT_D3D9_SURFACE_DC_H

#include <windows.h>
#include "../../include_d3d9/d3d9.h"

HRESULT WINAPI kit_surface_get_dc(IDirect3DSurface9 *surface, HDC *dc);
HRESULT WINAPI kit_surface_release_dc(IDirect3DSurface9 *surface, HDC dc);

#endif
