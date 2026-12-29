// VirtualAlloc and the calls beside it for a 64-bit program, whose memory is the Mac's own. The kit's versions keep no pages of
// 4 KB and no places of 64 KB, which a program may count on, so this does: see bridge_memory.cpp, whose rules it shares.
#include "bridge64.h"

#include <sys/mman.h>
#include <unistd.h>

#include <cstdlib>
#include <map>

enum : uint64_t { PAGE = 0x1000, GRAIN = 0x10000, USER_END = 0x7fffffff0000 };
enum : uint16_t { PROTECTION = 0x7ff, LOOSE = 0x4000, COMMITTED = 0x8000 };
enum : uint32_t { READ = 1, WRITE = 2, GUARDED = 0x100, NO_CACHE = 0x200, WRITE_COMBINE = 0x400, WRITE_COPY = 8, RUN = 0x10, RUN_READ = 0x20, RUN_WRITE_COPY = 0x80,
                  PRIVATE_BLOCK = 0x20000, IMAGE_BLOCK = 0x1000000, KEEP_BUT_FORGET = 0x80000 }; // the last is MEM_RESET

struct Block {
    uint64_t size, room; // room: what the Mac was asked for, from the same start
    uint32_t type, protect;
    bool ours; // the runtime's: the program can ask about it but not free it
    uint16_t *pages; // each with its protection; the Mac clears them when they are first used
};
static std::map<uint64_t, Block> blocks; // by address

static uint32_t rights(uint16_t page)
{
    if (!(page & COMMITTED) || page & GUARDED) return 0;
    switch (page & 0xff) {
    case PAGE_NOACCESS: return 0;
    case PAGE_READONLY: case RUN: case RUN_READ: return READ;
    default: return READ | WRITE;
    }
}
static uint64_t up(uint64_t value, uint64_t to) { return (value + to - 1) & ~(to - 1); }
static uint64_t group() // how many of our pages share one of the Mac's
{
    static const uint64_t count = std::max<uint64_t>(1, static_cast<uint64_t>(getpagesize()) / PAGE);
    return count;
}

static std::map<uint64_t, Block>::iterator block_at(uint64_t address)
{
    auto next = blocks.upper_bound(address);
    if (next == blocks.begin()) return blocks.end();
    auto found = std::prev(next);
    return address - found->first < found->second.size ? found : blocks.end();
}

// Page numbers count from the start of the block, which always begins a page of the Mac's too.
static void enforce(uint64_t base, const Block &b, uint64_t first, uint64_t end)
{
    const uint64_t n = group(), all = b.size / PAGE;
    int run = -1;
    uint64_t start = first -= first % n, at = first;
    auto flush = [&](uint64_t to) {
        if (run >= 0 && to > start && mprotect(reinterpret_cast<void *>(base + start * PAGE), (to - start) * PAGE, run)) guest_stop64("out of memory");
        start = to;
    };
    for (; at < end; at += n) {
        uint32_t allowed = 0;
        for (uint64_t i = at; i < at + n && i < all; ++i) allowed |= b.pages[i] & COMMITTED && b.pages[i] & LOOSE ? READ | WRITE : rights(b.pages[i]);
        int now = (allowed & READ ? PROT_READ : 0) | (allowed & WRITE ? PROT_WRITE : 0);
        if (now == run) continue;
        flush(at);
        run = now;
    }
    flush(at);
}
static void set_pages(uint64_t base, const Block &b, uint64_t first, uint64_t end, uint16_t value)
{
    std::fill(b.pages + first, b.pages + end, value);
    enforce(base, b, first, end);
}

// Pages are always clean when they are given back, so committing one never has to clear it.
static void take_back(uint64_t base, const Block &b, uint64_t first, uint64_t end)
{
    const uint64_t n = group(), all = b.size / PAGE;
    auto wipe = [&](uint64_t from, uint64_t to) {
        for (; from < to; ++from) {
            if (!(b.pages[from] & COMMITTED)) continue;
            b.pages[from] = COMMITTED | LOOSE | PAGE_READWRITE;
            enforce(base, b, from, from + 1);
            std::memset(reinterpret_cast<void *>(base + from * PAGE), 0, PAGE);
        }
    };
    uint64_t inner = up(first, n), inner_end = end == all ? up(end, n) : end - end % n;
    if (inner < inner_end) {
        void *at = reinterpret_cast<void *>(base + inner * PAGE);
        if (mmap(at, (inner_end - inner) * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0) != at)
            guest_stop64("its memory could not be given back");
        wipe(first, inner), wipe(std::min(inner_end, end), end);
    } else wipe(first, end);
    set_pages(base, b, first, end, 0);
}

static Block &remember(uint64_t base, uint64_t size, uint64_t room, uint32_t type, uint32_t protect, bool ours)
{
    size = up(size, PAGE);
    auto pages = static_cast<uint16_t *>(std::calloc(size / PAGE + group(), sizeof(uint16_t)));
    if (!pages) guest_stop64("out of memory");
    return blocks[base] = Block{size, room, type, protect, ours, pages};
}

// At a place that Windows would choose too: a multiple of 64 KB. With `at`, there or nowhere.
static uint64_t map_room(uint64_t at, uint64_t size, uint64_t *room)
{
    *room = up(size, static_cast<uint64_t>(getpagesize()));
    const int flags = MAP_PRIVATE | MAP_ANON | MAP_NORESERVE;
    if (at) {
        void *got = mmap(reinterpret_cast<void *>(at), *room, PROT_NONE, flags, -1, 0);
        if (got == MAP_FAILED) return 0;
        if (got == reinterpret_cast<void *>(at)) return at;
        munmap(got, *room);
        return 0;
    }
    void *got = mmap(nullptr, *room + GRAIN, PROT_NONE, flags, -1, 0);
    if (got == MAP_FAILED) return 0;
    auto start = reinterpret_cast<uint64_t>(got), base = up(start, GRAIN), end = start + *room + GRAIN;
    if (base > start) munmap(got, base - start);
    if (end > base + *room) munmap(reinterpret_cast<void *>(base + *room), end - base - *room);
    return base;
}

// -- For the runtime ----------------------------------------------------------

void guest_claim64(uint64_t address, size_t size, bool image)
{
    Block &b = remember(address, size, 0, image ? IMAGE_BLOCK : PRIVATE_BLOCK, image ? RUN_WRITE_COPY : PAGE_READWRITE, true);
    std::fill(b.pages, b.pages + b.size / PAGE, static_cast<uint16_t>(COMMITTED | LOOSE | (image ? PAGE_READONLY : PAGE_READWRITE)));
}
void *guest_reserve64(size_t size)
{
    uint64_t room, base = map_room(0, size, &room);
    if (!base) return nullptr;
    Block &b = remember(base, size, room, PRIVATE_BLOCK, PAGE_READWRITE, true);
    set_pages(base, b, 0, b.size / PAGE, COMMITTED | PAGE_READWRITE);
    return reinterpret_cast<void *>(base);
}
void guest_give_back64(void *place)
{
    auto found = blocks.find(reinterpret_cast<uint64_t>(place));
    if (found == blocks.end()) guest_stop64("memory at %p was given back twice", place);
    munmap(place, found->second.room);
    std::free(found->second.pages);
    blocks.erase(found);
}
// Sections are protected as the program asks. Where two share a page of the Mac's, both can do what either may.
void guest_describe_section64(uint64_t address, size_t size, uint32_t flags)
{
    auto found = block_at(address);
    if (found == blocks.end() || !size) return;
    bool runs = flags & 0x20000000u, writes = flags & 0x80000000u;
    uint16_t protect = runs ? writes ? PAGE_EXECUTE_READWRITE : RUN_READ : writes ? PAGE_READWRITE : PAGE_READONLY;
    uint64_t first = (address - found->first) / PAGE, end = std::min(found->second.size, up(address - found->first + size, PAGE)) / PAGE;
    set_pages(found->first, found->second, first, end, static_cast<uint16_t>(COMMITTED | protect));
}
static uint16_t *page_of(uint64_t address, uint64_t *base, Block **block)
{
    auto found = block_at(address);
    if (found == blocks.end()) return nullptr;
    *base = found->first, *block = &found->second;
    return &found->second.pages[(address - found->first) / PAGE];
}
bool guest_take_guard64(uint64_t address)
{
    uint64_t base;
    Block *b;
    uint16_t *page = page_of(address, &base, &b);
    if (!page || !(*page & COMMITTED) || !(*page & GUARDED)) return false;
    *page &= static_cast<uint16_t>(~GUARDED);
    enforce(base, *b, (address - base) / PAGE, (address - base) / PAGE + 1);
    return true;
}
bool guest_loosen64(uint64_t address)
{
    uint64_t base;
    Block *b;
    uint16_t *page = page_of(address, &base, &b);
    if (!page || !(*page & COMMITTED) || *page & LOOSE) return false;
    *page |= LOOSE;
    enforce(base, *b, (address - base) / PAGE, (address - base) / PAGE + 1);
    return true;
}

// -- Windows calls ------------------------------------------------------------

static bool good_protection(uint32_t protect, bool image)
{
    uint32_t kind = protect & 0xff, more = protect & ~0xffu;
    if (!kind || kind & (kind - 1) || more & ~(GUARDED | NO_CACHE | WRITE_COMBINE)) return false;
    if ((kind == WRITE_COPY || kind == RUN_WRITE_COPY) && !image) return false;
    return !(more && kind == PAGE_NOACCESS);
}
static uint64_t fail(uint32_t error) { return SetLastError(error), 0; }

// The pages that a range touches, when they all lie in one block.
static std::map<uint64_t, Block>::iterator range_in_block(uint64_t address, uint64_t size, uint64_t *first, uint64_t *end)
{
    auto found = block_at(address);
    if (found == blocks.end() || size > found->second.size - (address - found->first)) return blocks.end();
    *first = (address - found->first) / PAGE, *end = up(address - found->first + size, PAGE) / PAGE;
    return found;
}

static uint64_t own_VirtualAlloc(uint64_t address, uint64_t size, DWORD type, DWORD protect)
{
    if (!size || !good_protection(protect, false)) return fail(ERROR_INVALID_PARAMETER);
    if (type & KEEP_BUT_FORGET) return address & ~(PAGE - 1);
    if (!(type & (MEM_COMMIT | MEM_RESERVE))) return fail(ERROR_INVALID_PARAMETER);
    if (!address || type & MEM_RESERVE) {
        uint64_t base = address & ~(GRAIN - 1), room;
        if (address && (base < GRAIN || address >= USER_END || size > USER_END - address)) return fail(ERROR_INVALID_PARAMETER);
        if (size > USER_END) return fail(ERROR_NOT_ENOUGH_MEMORY);
        uint64_t whole = up(address - base + size, PAGE);
        base = map_room(base, whole, &room);
        if (!base) return fail(address ? ERROR_INVALID_ADDRESS : ERROR_NOT_ENOUGH_MEMORY);
        Block &b = remember(base, whole, room, PRIVATE_BLOCK, protect, false);
        if (type & MEM_COMMIT) set_pages(base, b, 0, whole / PAGE, static_cast<uint16_t>(COMMITTED | protect));
        return base;
    }
    uint64_t first, end;
    auto found = range_in_block(address, size, &first, &end);
    if (found == blocks.end()) return fail(ERROR_INVALID_ADDRESS);
    set_pages(found->first, found->second, first, end, static_cast<uint16_t>(COMMITTED | protect));
    return address & ~(PAGE - 1);
}
static BOOL own_VirtualFree(uint64_t address, uint64_t size, DWORD type)
{
    bool release = type == MEM_RELEASE;
    if ((!release && type != MEM_DECOMMIT) || (release && size)) return fail(ERROR_INVALID_PARAMETER), FALSE;
    auto found = block_at(address);
    if (found == blocks.end() || found->second.ours || ((release || !size) && found->first != address)) return fail(ERROR_INVALID_ADDRESS), FALSE;
    if (release) return guest_give_back64(reinterpret_cast<void *>(address)), TRUE;
    uint64_t first, end;
    if (range_in_block(address, size ? size : found->second.size, &first, &end) == blocks.end()) return fail(ERROR_INVALID_ADDRESS), FALSE;
    take_back(found->first, found->second, first, end);
    return TRUE;
}
static BOOL own_VirtualProtect(uint64_t address, uint64_t size, DWORD protect, DWORD *old)
{
    uint64_t first, end;
    if (!size) return fail(ERROR_INVALID_PARAMETER), FALSE;
    if (!old) return fail(ERROR_NOACCESS), FALSE;
    if (block_at(address) == blocks.end()) return VirtualProtect(reinterpret_cast<void *>(address), size, protect, old); // a heap's, or a file's
    auto found = range_in_block(address, size, &first, &end);
    if (found == blocks.end()) return fail(ERROR_INVALID_ADDRESS), FALSE;
    if (!good_protection(protect, found->second.type == IMAGE_BLOCK)) return fail(ERROR_INVALID_PARAMETER), FALSE;
    for (uint64_t i = first; i < end; ++i) {
        if (!(found->second.pages[i] & COMMITTED)) return fail(ERROR_INVALID_ADDRESS), FALSE;
    }
    *old = found->second.pages[first] & PROTECTION; // before the change, which may be to this very page
    set_pages(found->first, found->second, first, end, static_cast<uint16_t>(COMMITTED | protect));
    return TRUE;
}

extern "C" bool guest_mapped64(uint64_t address, uint64_t *start, uint64_t *size, bool *readable, bool *writable);
// One answer covers every page from here on that is alike, so that a program can walk through its memory.
static uint64_t own_VirtualQuery(uint64_t address, MEMORY_BASIC_INFORMATION *out, uint64_t length)
{
    static_assert(sizeof *out == 48);
    const uint64_t page = address & ~(PAGE - 1);
    if (length < sizeof *out) return fail(24 /* ERROR_BAD_LENGTH */);
    if (page >= USER_END) return fail(ERROR_INVALID_PARAMETER);
    std::memset(out, 0, sizeof *out);
    out->BaseAddress = reinterpret_cast<void *>(page);
    auto found = block_at(page);
    if (found != blocks.end()) {
        const Block &b = found->second;
        uint64_t first = (page - found->first) / PAGE, last = first + 1;
        const auto alike = static_cast<uint16_t>(COMMITTED | PROTECTION);
        while (last < b.size / PAGE && (b.pages[last] & alike) == (b.pages[first] & alike)) ++last;
        bool there = b.pages[first] & COMMITTED;
        out->AllocationBase = reinterpret_cast<void *>(found->first), out->AllocationProtect = b.protect, out->RegionSize = (last - first) * PAGE;
        out->State = there ? MEM_COMMIT : MEM_RESERVE, out->Protect = there ? b.pages[first] & PROTECTION : 0u, out->Type = b.type;
        return sizeof *out;
    }
    auto next = blocks.upper_bound(page);
    uint64_t end = next == blocks.end() ? static_cast<uint64_t>(USER_END) : next->first, start = 0, size = 0;
    bool readable = false, writable = false, any = guest_mapped64(page, &start, &size, &readable, &writable);
    if (any && start <= page) { // the kit's or the Mac's: a heap, a file, a library
        out->AllocationBase = reinterpret_cast<void *>(start), out->AllocationProtect = PAGE_READWRITE;
        out->RegionSize = std::min(end, start + size) - page, out->State = MEM_COMMIT, out->Type = PRIVATE_BLOCK;
        out->Protect = writable ? PAGE_READWRITE : readable ? PAGE_READONLY : PAGE_NOACCESS;
        return sizeof *out;
    }
    if (any) end = std::min(end, start);
    out->RegionSize = end - page, out->State = MEM_FREE, out->Protect = PAGE_NOACCESS;
    return sizeof *out;
}

// Trying a guard page uses it up, as it does on Windows, where these calls touch the memory.
static bool allowed(uint64_t address, uint64_t size, uint32_t right)
{
    if (!size) return true;
    if (address + size < address) return false;
    for (uint64_t at = address & ~(PAGE - 1); at < address + size;) {
        auto found = block_at(at);
        if (found == blocks.end()) {
            uint64_t start, length;
            bool readable, writable;
            if (!guest_mapped64(at, &start, &length, &readable, &writable) || start > at || !(right == READ ? readable : writable)) return false;
            at = start + length;
        } else {
            if (!(rights(found->second.pages[(at - found->first) / PAGE]) & right)) return guest_take_guard64(at), false;
            at += PAGE;
        }
    }
    return true;
}
static BOOL own_IsBadReadPtr(uint64_t address, uint64_t size) { return !allowed(address, size, READ); }
static BOOL own_IsBadWritePtr(uint64_t address, uint64_t size) { return !allowed(address, size, WRITE); }
static BOOL own_IsBadCodePtr(uint64_t address) { return !allowed(address, 1, READ); }
static uint64_t own_VirtualAllocEx(HANDLE, uint64_t address, uint64_t size, DWORD type, DWORD protect) { return own_VirtualAlloc(address, size, type, protect); }
static BOOL own_VirtualFreeEx(HANDLE, uint64_t address, uint64_t size, DWORD type) { return own_VirtualFree(address, size, type); }
static BOOL own_VirtualProtectEx(HANDLE, uint64_t address, uint64_t size, DWORD protect, DWORD *old) { return own_VirtualProtect(address, size, protect, old); }
static uint64_t own_VirtualQueryEx(HANDLE, uint64_t address, MEMORY_BASIC_INFORMATION *out, uint64_t length) { return own_VirtualQuery(address, out, length); }
static BOOL own_VirtualLock(uint64_t, uint64_t) { return TRUE; }
static BOOL own_VirtualUnlock(uint64_t, uint64_t) { return TRUE; }
static BOOL own_FlushInstructionCache(HANDLE, uint64_t, uint64_t) { return TRUE; }
static uint64_t own_GetLargePageMinimum() { return 0; }

BRIDGE_TABLE64(guest_memory64) {
    OWN64(VirtualAlloc), OWN64(VirtualFree), OWN64(VirtualProtect), OWN64(VirtualQuery), OWN64(IsBadReadPtr), OWN64(IsBadWritePtr), OWN64(IsBadCodePtr),
    OWN64(VirtualAllocEx), OWN64(VirtualFreeEx), OWN64(VirtualProtectEx), OWN64(VirtualQueryEx), OWN64(VirtualLock), OWN64(VirtualUnlock),
    OWN64(FlushInstructionCache), OWN64(GetLargePageMinimum), {nullptr, nullptr, nullptr},
};
