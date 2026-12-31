/* What fills a texture dot by dot, for the kit's own calls and for the bridges, whose programs have functions of another kind. */
#ifndef KIT_D3DX_FILL_H
#define KIT_D3DX_FILL_H

#include "../../include_d3d9/d3d9.h"

/* out: four numbers; at and size: two or three of them, as count tells. */
typedef void (*KitD3dxFill)(void *user, float *out, const float *at, const float *size, UINT count);
extern "C" HRESULT kit_d3dx_fill(IDirect3DBaseTexture9 *texture, D3DRESOURCETYPE type, KitD3dxFill fill, void *user);
void kit_d3dx_cube_direction(UINT face, float right, float down, float (&out)[3]); /* right and down from -1 to 1 */

#endif
