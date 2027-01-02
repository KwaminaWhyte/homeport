// The program's 4 GB, as Windows keeps track of it: blocks that are reserved, and in them pages that are committed, each
// with its protection. VirtualAlloc and the calls beside it work on this, and the runtime tells it about its own blocks.
//
// Windows pages are 4 KB and the Mac's are 16 KB, so four of ours share one of the Mac's. The Mac's page allows what any of
// the four allows: a program never loses access it was given, but an odd page of 4 KB is not always enforced.
#include "bridge.h"

#include <sys/mman.h>
#include <unistd.h>

#include <map>

enum : uint32_t { PAGE_SIZE_ = 0x1000, GRAIN = 0x10000, USER_END = 0x7fff0000, LARGE_USER_END = 0xffff0000 };
enum : uint16_t { PROTECTION = 0x7ff, LOOSE = 0x4000, COMMITTED = 0x8000 }; // LOOSE: known to be protected, but not enforced
enum : uint32_t { READ = 1, WRITE = 2, GUARDED = 0x100, NO_CACHE = 0x200, WRITE_COMBINE = 0x400, WRITE_COPY = 8, RUN = 0x10, RUN_READ = 0x20, RUN_WRITE_COPY = 0x80,
                  PRIVATE_BLOCK = 0x20000, MAPPED_BLOCK = 0x40000, IMAGE_BLOCK = 0x1000000, KEEP_BUT_FORGET = 0x80000 }; // the last is MEM_RESET

struct Block {
    uint32_t size, type, protect;
    bool ours; // the runtime's: the program can ask about it but not free it
};
static std::map<uint32_t, Block> blocks; // by address
static uint16_t pages[1 << 20];

extern "C" const unsigned char kit_program_resources[]; // the .exe as it was in its file
// Windows gives a 32-bit program 2 GB of addresses, and 4 GB when its header says that it can use them (IMAGE_FILE_LARGE_ADDRESS_AWARE).
uint32_t guest_user_end()
{
    static const uint32_t end = [] {
        uint32_t header;
        uint16_t flags;
        std::memcpy(&header, kit_program_resources + 0x3c, 4), std::memcpy(&flags, kit_program_resources + header + 22, 2);
        return static_cast<uint32_t>(flags & 0x20 ? LARGE_USER_END : USER_END);
    }();
    return end;
}

// What the program may do with a page.
static uint32_t rights(uint16_t page)
{
    if (!(page & COMMITTED) || page & GUARDED) return 0;
    switch (page & 0xff) {
    case PAGE_NOACCESS: return 0;
    case PAGE_READONLY: case RUN: case RUN_READ: return READ;
    default: return READ | WRITE;
    }
}

static uint32_t up(uint64_t value, uint32_t to) { return static_cast<uint32_t>((value + to - 1) & ~static_cast<uint64_t>(to - 1)); }
static uint32_t first_page(uint32_t address) { return address / PAGE_SIZE_; }
static uint32_t end_page(uint32_t address, uint32_t size) { return static_cast<uint32_t>((static_cast<uint64_t>(address) + size + PAGE_SIZE_ - 1) / PAGE_SIZE_); }
static uint32_t group() // how many of our pages share one of the Mac's
{
    static const uint32_t count = std::max<uint32_t>(1, static_cast<uint32_t>(getpagesize()) / PAGE_SIZE_);
    return count;
}

static void enforce(uint32_t first, uint32_t end)
{
    const uint32_t n = group();
    first -= first % n;
    int run = -1;
    uint32_t start = first;
    auto flush = [&](uint32_t to) {
        if (run >= 0 && to > start && mprotect(&M8(start * PAGE_SIZE_), static_cast<size_t>(to - start) * PAGE_SIZE_, run)) guest_stop("out of memory");
        start = to;
    };
    uint32_t at = first;
    for (; at < end; at += n) {
        uint32_t allowed = 0;
        for (uint32_t i = 0; i < n; ++i) allowed |= pages[at + i] & COMMITTED && pages[at + i] & LOOSE ? READ | WRITE : rights(pages[at + i]);
        int now = (allowed & READ ? PROT_READ : 0) | (allowed & WRITE ? PROT_WRITE : 0);
        if (now == run) continue;
        flush(at);
        run = now;
    }
    flush(at);
}

static void set_pages(uint32_t first, uint32_t end, uint16_t value)
{
    std::fill(pages + first, pages + end, value);
    enforce(first, end);
}

// Pages are always clean when they are given back, so committing one never has to clear it.
static void take_back(uint32_t first, uint32_t end)
{
    const uint32_t n = group();
    auto wipe = [](uint32_t from, uint32_t to) {
        for (; from < to; ++from) {
            if (!(pages[from] & COMMITTED)) continue;
            pages[from] = COMMITTED | LOOSE | PAGE_READWRITE;
            enforce(from, from + 1);
            std::memset(&M8(from * PAGE_SIZE_), 0, PAGE_SIZE_);
        }
    };
    uint32_t inner = up(first, n), inner_end = end - end % n;
    if (inner < inner_end) {
        void *at = &M8(inner * PAGE_SIZE_);
        if (mmap(at, static_cast<size_t>(inner_end - inner) * PAGE_SIZE_, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0) != at)
            guest_stop("its memory could not be given back");
        wipe(first, inner), wipe(inner_end, end);
    } else {
        wipe(first, end);
    }
    set_pages(first, end, 0);
}

static std::map<uint32_t, Block>::iterator block_at(uint32_t address)
{
    auto next = blocks.upper_bound(address);
    if (next == blocks.begin()) return blocks.end();
    auto found = std::prev(next);
    return address - found->first < found->second.size ? found : blocks.end();
}

static bool is_free(uint32_t address, uint32_t size)
{
    if (block_at(address) != blocks.end()) return false;
    auto next = blocks.upper_bound(address);
    return next == blocks.end() || next->first - address >= size;
}

// Where the program's memory comes from, in this order: the widest part that nothing else is in, and when that is full what is left
// around it: after the numbers of the Windows functions, between the .exe and the main stack, and the upper 2 GB for who can use them.
// 0x6f000000 to 0x70000000 stays empty, as the bridge has a number for a DLL there.
struct Range { uint32_t first, end; };
static const Range ranges[] = {{0x31000000, 0x6f000000}, {0x70000000, USER_END}, {0x400000, 0x31000000}, {0x80010000, LARGE_USER_END}};

// The lowest place with room in the first of them that has any, as Windows picks.
static uint32_t find_room(uint32_t size)
{
    for (const Range &range : ranges) {
        if (!size || range.end > guest_user_end()) break;
        uint32_t at = range.first;
        auto next = blocks.upper_bound(at);
        if (next != blocks.begin()) --next; // a block that began before may reach in
        for (; at < range.end && size <= range.end - at; ++next) {
            if (next == blocks.end() || (next->first >= at && next->first - at >= size)) return at;
            at = std::max(at, up(static_cast<uint64_t>(next->first) + next->second.size, GRAIN));
        }
    }
    return 0;
}

// -- For the runtime ----------------------------------------------------------

void guest_claim(uint32_t address, uint32_t size, bool image)
{
    blocks[address] = Block{up(size, PAGE_SIZE_), image ? IMAGE_BLOCK : PRIVATE_BLOCK, image ? RUN_WRITE_COPY : PAGE_READWRITE, true};
}

uint32_t guest_reserve(uint32_t size)
{
    if (!size || size >= guest_user_end()) return 0;
    uint32_t address = find_room(up(size, PAGE_SIZE_));
    if (address) guest_claim(address, size, false);
    return address;
}

uint32_t guest_next_reserved(uint32_t after)
{
    for (auto at = blocks.upper_bound(after); at != blocks.end(); ++at) if (at->second.ours) return at->first;
    return 0;
}
bool guest_has_room(uint32_t size) { return size < guest_user_end() && find_room(up(size, PAGE_SIZE_)) != 0; }

void guest_give_back(uint32_t address)
{
    auto found = blocks.find(address);
    if (found == blocks.end()) guest_stop("memory at 0x%x was given back twice", address);
    take_back(first_page(address), end_page(address, found->second.size));
    blocks.erase(found);
}

void guest_commit(uint32_t address, uint32_t size) { set_pages(first_page(address), end_page(address, size), COMMITTED | LOOSE | PAGE_READWRITE); }
void guest_decommit(uint32_t address, uint32_t size) { take_back(first_page(address), end_page(address, size)); }

// A section of an .exe or DLL. The kit writes to these too, so the protection counts once the program sets one itself.
void guest_describe_section(uint32_t address, uint32_t size, uint32_t flags)
{
    bool runs = flags & 0x20000000u, writes = flags & 0x80000000u;
    uint16_t protect = runs ? writes ? PAGE_EXECUTE_READWRITE : RUN_READ : writes ? PAGE_READWRITE : PAGE_READONLY;
    std::fill(pages + first_page(address), pages + end_page(address, size), static_cast<uint16_t>(COMMITTED | LOOSE | protect));
}

bool guest_is_committed(uint32_t address) { return rights(pages[first_page(address)]) & READ; }

bool guest_take_guard(uint32_t address)
{
    uint32_t page = first_page(address);
    if (!(pages[page] & COMMITTED) || !(pages[page] & GUARDED)) return false;
    pages[page] &= static_cast<uint16_t>(~GUARDED);
    enforce(page, page + 1);
    return true;
}

bool guest_loosen(uint32_t address)
{
    uint32_t page = first_page(address);
    if (!(pages[page] & COMMITTED) || pages[page] & LOOSE) return false;
    pages[page] |= LOOSE;
    enforce(page, page + 1);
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

static void fail(Cpu *c, uint32_t error, size_t arguments)
{
    SetLastError(error);
    finish(c, 0, arguments);
}

// The pages that a range touches, when they all lie in one block.
static bool range_in_block(uint32_t address, uint32_t size, uint32_t *first, uint32_t *end)
{
    auto block = block_at(address);
    if (block == blocks.end() || size > block->second.size - (address - block->first)) return false;
    *first = first_page(address), *end = end_page(address, size);
    return true;
}

static void bridge_VirtualAlloc(Cpu *c)
{
    uint32_t address = argument(c, 0), size = argument(c, 1), type = argument(c, 2), protect = argument(c, 3);
    if (!size || !good_protection(protect, false)) return fail(c, ERROR_INVALID_PARAMETER, 4);
    if (type & KEEP_BUT_FORGET) return finish(c, address & ~(PAGE_SIZE_ - 1), 4); // MEM_RESET: the contents may be dropped, and keeping them is allowed
    if (!(type & (MEM_COMMIT | MEM_RESERVE))) return fail(c, ERROR_INVALID_PARAMETER, 4);
    if (!address || type & MEM_RESERVE) {
        uint32_t base = address & ~(GRAIN - 1);
        if (address && (base < GRAIN || address >= guest_user_end() || size > guest_user_end() - address)) return fail(c, ERROR_INVALID_PARAMETER, 4);
        if (size >= guest_user_end()) return fail(c, ERROR_NOT_ENOUGH_MEMORY, 4);
        uint32_t whole = up(static_cast<uint64_t>(address - base) + size, PAGE_SIZE_);
        if (!address) base = find_room(whole);
        else if (!is_free(base, whole)) return fail(c, ERROR_INVALID_ADDRESS, 4);
        if (!base) return fail(c, ERROR_NOT_ENOUGH_MEMORY, 4);
        blocks[base] = Block{whole, PRIVATE_BLOCK, protect, false};
        if (type & MEM_COMMIT) set_pages(first_page(base), end_page(base, whole), static_cast<uint16_t>(COMMITTED | protect));
        return finish(c, base, 4);
    }
    uint32_t first, end;
    if (!range_in_block(address, size, &first, &end)) return fail(c, ERROR_INVALID_ADDRESS, 4);
    set_pages(first, end, static_cast<uint16_t>(COMMITTED | protect));
    finish(c, address & ~(PAGE_SIZE_ - 1), 4);
}

static void bridge_VirtualFree(Cpu *c)
{
    uint32_t address = argument(c, 0), size = argument(c, 1), type = argument(c, 2);
    bool release = type == MEM_RELEASE;
    if ((!release && type != MEM_DECOMMIT) || (release && size)) return fail(c, ERROR_INVALID_PARAMETER, 3);
    auto block = block_at(address);
    if (block == blocks.end() || block->second.ours || block->second.type == MAPPED_BLOCK || ((release || !size) && block->first != address)) return fail(c, ERROR_INVALID_ADDRESS, 3);
    uint32_t first, end;
    if (!range_in_block(address, size ? size : block->second.size, &first, &end)) return fail(c, ERROR_INVALID_ADDRESS, 3);
    if (release) guest_give_back(address);
    else take_back(first, end);
    finish(c, 1, 3);
}

static void bridge_VirtualProtect(Cpu *c)
{
    uint32_t address = argument(c, 0), size = argument(c, 1), protect = argument(c, 2), old_at = argument(c, 3), first, end;
    if (!size) return fail(c, ERROR_INVALID_PARAMETER, 4);
    if (!old_at || !guest_is_committed(old_at)) return fail(c, ERROR_NOACCESS, 4);
    if (!range_in_block(address, size, &first, &end)) return fail(c, ERROR_INVALID_ADDRESS, 4);
    if (!good_protection(protect, block_at(address)->second.type == IMAGE_BLOCK)) return fail(c, ERROR_INVALID_PARAMETER, 4);
    for (uint32_t i = first; i < end; ++i) {
        if (!(pages[i] & COMMITTED)) return fail(c, ERROR_INVALID_ADDRESS, 4);
    }
    M32(old_at) = pages[first] & PROTECTION; // before the change, which may be to this very page
    set_pages(first, end, static_cast<uint16_t>(COMMITTED | protect));
    finish(c, 1, 4);
}

// One answer covers every page from here on that is alike, so that a program can walk through its memory.
static void bridge_VirtualQuery(Cpu *c)
{
    uint32_t page = argument(c, 0) & ~(PAGE_SIZE_ - 1), out = argument(c, 1);
    if (argument(c, 2) < 28) return fail(c, 24 /* ERROR_BAD_LENGTH */, 3);
    if (page >= guest_user_end()) return fail(c, ERROR_INVALID_PARAMETER, 3);
    auto block = block_at(page);
    if (block == blocks.end()) {
        auto next = blocks.upper_bound(page);
        uint32_t end = next == blocks.end() ? guest_user_end() : std::min(next->first, guest_user_end());
        const uint32_t answer[] = {page, 0, 0, end - page, MEM_FREE, PAGE_NOACCESS, 0};
        std::memcpy(&M8(out), answer, sizeof answer);
        return finish(c, 28, 3);
    }
    uint32_t first = first_page(page), end = first_page(block->first + block->second.size - 1) + 1, last = first + 1;
    const auto alike = static_cast<uint16_t>(COMMITTED | PROTECTION);
    while (last < end && (pages[last] & alike) == (pages[first] & alike)) ++last;
    bool there = pages[first] & COMMITTED;
    const uint32_t answer[] = {page, block->first, block->second.protect, (last - first) * PAGE_SIZE_, static_cast<uint32_t>(there ? MEM_COMMIT : MEM_RESERVE),
                               there ? pages[first] & PROTECTION : 0u, block->second.type};
    std::memcpy(&M8(out), answer, sizeof answer);
    finish(c, 28, 3);
}

// Trying a guard page uses it up, as it does on Windows, where these calls touch the memory.
static bool allowed(uint32_t address, uint32_t size, uint32_t right)
{
    if (!size) return true;
    if (static_cast<uint64_t>(address) + size > 1ull << 32) return false;
    for (uint32_t i = first_page(address), end = end_page(address, size); i < end; ++i) {
        if (rights(pages[i]) & right) continue;
        guest_take_guard(i * PAGE_SIZE_);
        return false;
    }
    return true;
}
static void bridge_IsBadReadPtr(Cpu *c) { finish(c, !allowed(argument(c, 0), argument(c, 1), READ), 2); }
static void bridge_IsBadWritePtr(Cpu *c) { finish(c, !allowed(argument(c, 0), argument(c, 1), WRITE), 2); }
static void bridge_IsBadCodePtr(Cpu *c) { finish(c, !allowed(argument(c, 0), 1, READ), 1); }

// How much memory there is: 2 GB of addresses, or 4 GB for a program marked large address aware.
static MEMORYSTATUSEX memory_now()
{
    MEMORYSTATUSEX now = {};
    now.dwLength = sizeof now;
    GlobalMemoryStatusEx(&now);
    now.ullTotalVirtual = now.ullAvailVirtual = guest_user_end() - GRAIN; // the first 64 KB are nobody's
    for (const auto &[address, block] : blocks) now.ullAvailVirtual -= std::min<uint64_t>(block.size, now.ullAvailVirtual);
    return now;
}
static void bridge_GlobalMemoryStatusEx(Cpu *c)
{
    const uint32_t out = argument(c, 0);
    if (!out || M32(out) != sizeof(MEMORYSTATUSEX)) return fail(c, ERROR_INVALID_PARAMETER, 1);
    const MEMORYSTATUSEX now = memory_now();
    std::memcpy(&M8(out), &now, sizeof now);
    finish(c, 1, 1);
}
// The older call has 32 bits for each number. What is more than 2 GB it tells as 2 GB, or to a large address aware program as
// what 32 bits can hold (Microsoft's page of GlobalMemoryStatus).
static void bridge_GlobalMemoryStatus(Cpu *c)
{
    const uint32_t out = argument(c, 0);
    const uint64_t most = guest_user_end() == LARGE_USER_END ? 0xffffffffu : 0x7fffffffu;
    const MEMORYSTATUSEX now = memory_now();
    const uint64_t answer[] = {32, now.dwMemoryLoad, now.ullTotalPhys, now.ullAvailPhys, now.ullTotalPageFile, now.ullAvailPageFile, now.ullTotalVirtual, now.ullAvailVirtual};
    for (uint32_t i = 0; i < 8; ++i) M32(out + 4 * i) = static_cast<uint32_t>(std::min(answer[i], most));
    finish(c, 0, 1);
}

// A view of a file or of shared memory lies in the program's own memory, so what it writes is there for every other view at once.
static void map_view(Cpu *c, uint32_t wanted, size_t arguments)
{
    HANDLE mapping = object_of(argument(c, 0));
    const uint32_t access = argument(c, 1);
    const uint64_t offset = static_cast<uint64_t>(argument(c, 2)) << 32 | argument(c, 3);
    const uint64_t length = rr95_view_length(mapping, access, offset, argument(c, 4));
    if (!length) return finish(c, 0, arguments);
    if (length >= guest_user_end()) return fail(c, ERROR_NOT_ENOUGH_MEMORY, arguments);
    const uint32_t size = up(length, PAGE_SIZE_);
    if (wanted && wanted % GRAIN) return fail(c, 1132 /* ERROR_MAPPED_ALIGNMENT */, arguments);
    if (wanted && (wanted >= guest_user_end() || size > guest_user_end() - wanted || !is_free(wanted, size))) return fail(c, ERROR_INVALID_ADDRESS, arguments);
    const uint32_t place = wanted ? wanted : find_room(size);
    if (!place) return fail(c, ERROR_NOT_ENOUGH_MEMORY, arguments);
    if (!rr95_view_at(mapping, access, offset, static_cast<SIZE_T>(length), &M8(place))) return finish(c, 0, arguments);
    const uint16_t protect = access & FILE_MAP_WRITE ? PAGE_READWRITE : access & FILE_MAP_COPY ? static_cast<uint16_t>(WRITE_COPY) : PAGE_READONLY;
    blocks[place] = Block{size, MAPPED_BLOCK, protect, false};
    set_pages(first_page(place), end_page(place, size), static_cast<uint16_t>(COMMITTED | protect));
    finish(c, place, arguments);
}
static void bridge_MapViewOfFile(Cpu *c) { map_view(c, 0, 5); }
static void bridge_MapViewOfFileEx(Cpu *c) { map_view(c, argument(c, 5), 6); }

static void bridge_UnmapViewOfFile(Cpu *c)
{
    auto view = block_at(argument(c, 0));
    if (view == blocks.end() || view->second.type != MAPPED_BLOCK || !UnmapViewOfFile(&M8(view->first))) return fail(c, ERROR_INVALID_ADDRESS, 1);
    set_pages(first_page(view->first), end_page(view->first, view->second.size), 0); // the place is empty again
    blocks.erase(view);
    finish(c, 1, 1);
}
static void bridge_FlushViewOfFile(Cpu *c) // the file and its view are one memory
{
    auto view = block_at(argument(c, 0));
    if (view == blocks.end() || view->second.type != MAPPED_BLOCK) return fail(c, ERROR_INVALID_ADDRESS, 2);
    finish(c, 1, 2);
}

BRIDGE_TABLE(guest_bridge_memory) {
    OWN(MapViewOfFile), OWN(MapViewOfFileEx), OWN(UnmapViewOfFile), OWN(FlushViewOfFile),
    OWN(VirtualAlloc), OWN(VirtualFree), OWN(VirtualProtect), OWN(VirtualQuery), OWN(IsBadReadPtr), OWN(IsBadWritePtr), OWN(IsBadCodePtr),
    OWN(GlobalMemoryStatus), OWN(GlobalMemoryStatusEx), {nullptr, nullptr},
};
