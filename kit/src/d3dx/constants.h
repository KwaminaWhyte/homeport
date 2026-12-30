/* Constant tables for the kit's own use: the registers that a value goes to, whoever takes them. */
#ifndef KIT_D3DX_CONSTANTS_H
#define KIT_D3DX_CONSTANTS_H

#include "memory.h"

struct KitD3dxRegisters {
    virtual HRESULT set(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count) = 0;

protected:
    ~KitD3dxRegisters() = default;
};

/* A value as SetValue takes it, for a table that the kit made. */
HRESULT kit_d3dx_send_constant(ID3DXConstantTable *table, D3DXHANDLE constant, const void *data, size_t bytes, KitD3dxRegisters &to);

#endif
