#include "ddraw_kit.h"

#include <algorithm>
#include <mutex>
#include <stdlib.h>

/* What kit_take_memory gives is counted in 64 KB, and textures come with many small mip levels. So small pieces are cut from
 * larger ones here, each size a power of two, and wait for the next surface of their size. */
namespace {
enum : size_t { SMALLEST = 256, SIZES = 8, LARGEST = SMALLEST << (SIZES - 1), CHUNK = 1 << 18 };
struct Pieces {
    std::mutex mutex;
    std::vector<BYTE *> waiting[SIZES];
    BYTE *chunk = NULL;
    size_t left = 0;
};
/* Never destroyed: surfaces may go while the program exits. */
Pieces &pieces = *new Pieces;

size_t size_index(size_t size)
{
    size_t index = 0;
    while (SMALLEST << index < size) ++index;
    return index;
}

BYTE *take_piece(size_t size)
{
    std::lock_guard<std::mutex> lock(pieces.mutex);
    size_t index = size_index(size), whole = SMALLEST << index;
    std::vector<BYTE *> &waiting = pieces.waiting[index];
    if (!waiting.empty()) {
        BYTE *piece = waiting.back();
        waiting.pop_back();
        return (BYTE *)memset(piece, 0, whole);
    }
    if (pieces.left < whole) {
        BYTE *chunk = (BYTE *)kit_take_memory(CHUNK);
        if (!chunk) return NULL;
        pieces.chunk = chunk, pieces.left = CHUNK;
    }
    BYTE *piece = pieces.chunk;
    pieces.chunk += whole, pieces.left -= whole;
    return piece;
}

void give_piece(BYTE *piece, size_t size)
{
    std::lock_guard<std::mutex> lock(pieces.mutex);
    pieces.waiting[size_index(size)].push_back(piece);
}
}

Memory::Memory(size_t size) : size_(size)
{
    if (kit_take_memory) at_ = size <= LARGEST ? take_piece(size) : (BYTE *)kit_take_memory(size);
    if (at_) kind_ = TAKEN;
    else at_ = (BYTE *)calloc(1, size);
}

Memory::~Memory()
{
    if (kind_ == HEAP) free(at_);
    else if (kind_ == TAKEN && size_ <= LARGEST) give_piece(at_, size_);
    else if (kind_ == TAKEN) kit_give_memory(at_, size_);
}

void Memory::swap(Memory &other)
{
    std::swap(kind_, other.kind_);
    std::swap(at_, other.at_);
    std::swap(size_, other.size_);
}
