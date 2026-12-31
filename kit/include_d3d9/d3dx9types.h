/* The structures of D3DX 9's maths: plain floats. The functions are in kit/src/d3d9/d3dx_math.h. */
#ifndef KIT_D3DX9TYPES_H
#define KIT_D3DX9TYPES_H

#include "d3d9.h"

typedef struct D3DXVECTOR2 { FLOAT x, y; } D3DXVECTOR2;
typedef struct D3DXVECTOR3 { FLOAT x, y, z; } D3DXVECTOR3;
typedef struct D3DXVECTOR4 { FLOAT x, y, z, w; } D3DXVECTOR4;
typedef struct D3DXMATRIX { FLOAT m[4][4]; } D3DXMATRIX;
typedef struct D3DXQUATERNION { FLOAT x, y, z, w; } D3DXQUATERNION;
typedef struct D3DXPLANE { FLOAT a, b, c, d; } D3DXPLANE;
typedef struct D3DXCOLOR { FLOAT r, g, b, a; } D3DXCOLOR;

#endif
