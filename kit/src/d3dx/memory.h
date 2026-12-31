/* Where D3DX keeps what a program may look at. A converted 32-bit program sees only a part of the memory: its bridge names
 * functions that take from there. */
#ifndef KIT_D3DX_MEMORY_H
#define KIT_D3DX_MEMORY_H

#include "../../include_d3d9/d3dx9.h"
#include <stddef.h>

typedef struct KitD3dxMemory {
    void *(*take)(size_t bytes); /* null when there is no more */
    void (*give_back)(void *block);
    unsigned (*address)(const void *at); /* for a program with 32-bit pointers what it calls this place; null for others */
    void *(*place)(unsigned address); /* and back */
    void *(*object)(unsigned number); /* the kit's object behind such a program's one, which is null for no object */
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

#include <string>
#include <utility>
#include <vector>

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

/* Structures with pointers to what lies behind them, in one buffer, with pointers as wide as the program's. */
class KitD3dxPacked {
public:
    void put(const void *data, size_t bytes) { bytes_.insert(bytes_.end(), static_cast<const BYTE *>(data), static_cast<const BYTE *>(data) + bytes); }
    void put(DWORD word) { put(&word, sizeof word); }
    void align() { bytes_.resize((bytes_.size() + width() - 1) / width() * width()); }
    size_t pointer() /* a place for one, null until it is told where it points */
    {
        align();
        bytes_.resize(bytes_.size() + width());
        return bytes_.size() - width();
    }
    void points_here(size_t pointer) { links_.push_back({pointer, bytes_.size()}); }
    void text(size_t pointer, const std::string &text) { points_here(pointer), put(text.c_str(), text.size() + 1); }
    HRESULT give(ID3DXBuffer **out) const;

private:
    static size_t width() { return kit_d3dx_memory.address ? 4 : sizeof(void *); }
    std::vector<BYTE> bytes_;
    std::vector<std::pair<size_t, size_t>> links_;
};
#endif

#endif
