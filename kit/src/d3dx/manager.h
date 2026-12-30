/* The program's own object that gets the settings of an effect. */
#ifndef KIT_D3DX_MANAGER_H
#define KIT_D3DX_MANAGER_H

#include "../../include_d3d9/d3dx9effect.h"

/* The bridge for 64-bit programs puts an object of its own before the program's: calls of that one would stop for each method. */
extern ID3DXEffectStateManager *(*kit_d3dx_manager)(ID3DXEffectStateManager *program);

#endif
