/* Where D3DX keeps what a program may look at. A converted 32-bit program sees only a part of the memory: its bridge names
 * functions that take from there. */
#ifndef KIT_D3DX_MEMORY_H
#define KIT_D3DX_MEMORY_H

#include "../../include_d3d9/d3dx9.h"
#include <stddef.h>

typedef struct KitD3dxMemory {
    void *(*take)(size_t bytes); /* null when there is no more */
    void (*give_back)(void *block);
} KitD3dxMemory;

#ifdef __cplusplus
extern "C" {
#endif

extern KitD3dxMemory kit_d3dx_memory; /* malloc and free, if nobody changes it */

HRESULT kit_d3dx_buffer(const void *data, size_t bytes, ID3DXBuffer **buffer); /* a copy, or zeros when data is null */
/* From the table alone, as D3DXCompileShader makes it: what stands after 'CTAB' in a shader. */
HRESULT kit_d3dx_constant_table(const void *table, size_t bytes, ID3DXConstantTable **out);

#ifdef __cplusplus
}

bool kit_d3dx_whole_shader(const void *data, size_t bytes); /* a shader that ends within these bytes */

/* A block of that memory. */
class KitD3dxBlock {
public:
    explicit KitD3dxBlock(size_t bytes) : data_(static_cast<BYTE *>(kit_d3dx_memory.take(bytes ? bytes : 1))) {}
    ~KitD3dxBlock() { if (data_) kit_d3dx_memory.give_back(data_); }
    KitD3dxBlock(const KitD3dxBlock &) = delete;
    KitD3dxBlock &operator=(const KitD3dxBlock &) = delete;
    BYTE *data() const { return data_; }

private:
    BYTE *data_;
};
#endif

#endif
