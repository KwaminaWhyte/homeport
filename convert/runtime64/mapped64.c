/* What the Mac has at an address, and the room for a program that must be at a place of its own. By itself, because the Mac's headers
 * and the Windows ones cannot meet in one file. */
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>

/* The program's place is taken before anything else in this process can take it: many programs cannot move. Nearly all want to be at
 * 0x140000000, and the libraries that macOS loads first can reach up to there, those of a large game always. So this part of the Mac's
 * program keeps the room free from the moment it starts. It has nothing in it, in the file or in memory, and lies right behind the
 * program's data, which is below 0x108000000: 1.5 GB reach far enough.
 * What the program does not use of it must stay taken. For macOS all of these addresses belong to the Mac's program, so a library that
 * was loaded into a gap would be looked for in the wrong place, and an exception inside it would find nobody to catch it. */
enum { ROOM = 0x60000000 };
__asm__(".zerofill __ROOM,__room,_guest_room,0x60000000,14");
extern char guest_room[ROOM];

static uint64_t least(uint64_t a, uint64_t b) { return a < b ? a : b; }
static uint64_t most(uint64_t a, uint64_t b) { return a > b ? a : b; }
/* The part of from..to that lies in the room. False when none does. */
static bool in_room(uint64_t *from, uint64_t *to)
{
    *from = most(*from, (uint64_t)guest_room), *to = least(*to, (uint64_t)guest_room + ROOM);
    return *from < *to;
}
static bool region(uint64_t *start, uint64_t *size, vm_region_basic_info_data_64_t *info)
{
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    return mach_vm_region(mach_task_self(), start, size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)info, &count, &object) == KERN_SUCCESS;
}
/* Room that nobody uses can never be read or written. That tells it from what a program has only reserved. */
static void keep(uint64_t from, uint64_t to)
{
    mmap((void *)from, to - from, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0);
    mach_vm_protect(mach_task_self(), from, to - from, true, VM_PROT_NONE);
}
static bool is_kept(uint64_t from, uint64_t to)
{
    while (from < to) {
        uint64_t start = from, size = 0;
        vm_region_basic_info_data_64_t info;
        if (!region(&start, &size, &info) || start > from || info.max_protection) return false;
        from = start + size;
    }
    return true;
}

void guest_keep_room64(void) { keep((uint64_t)guest_room, (uint64_t)guest_room + ROOM); }

/* Memory at this address or nowhere. */
void *guest_map_at64(uint64_t at, uint64_t size, int protection)
{
    const int flags = MAP_PRIVATE | MAP_ANON | MAP_NORESERVE;
    uint64_t from = at, to = at + size;
    const bool some = in_room(&from, &to);
    if (!some) from = to = at + size;
    else if (!is_kept(from, to)) return NULL;
    const uint64_t outside[2][2] = {{at, from}, {to, at + size}};
    for (int i = 0; i < 2; ++i) {
        const uint64_t start = outside[i][0], length = outside[i][1] - start;
        void *got = length ? mmap((void *)start, length, protection, flags, -1, 0) : NULL;
        if (!length || got == (void *)start) continue;
        if (got != MAP_FAILED) munmap(got, length);
        if (i && from > at) munmap((void *)at, from - at);
        return NULL;
    }
    if (some) mmap((void *)from, to - from, protection, flags | MAP_FIXED, -1, 0);
    return (void *)at;
}
void guest_unmap64(uint64_t at, uint64_t size)
{
    uint64_t from = at, to = at + size;
    if (!in_room(&from, &to)) from = to = at + size;
    else keep(from, to);
    if (from > at) munmap((void *)at, from - at);
    if (at + size > to) munmap((void *)to, at + size - to);
}

/* The first piece of memory at or after an address: where it begins and how long it is. False when nothing follows. */
bool guest_mapped64(uint64_t address, uint64_t *start, uint64_t *size, bool *readable, bool *writable)
{
    vm_region_basic_info_data_64_t info;
    for (*start = address;; *start += *size) {
        if (!region(start, size, &info)) return false;
        uint64_t from = *start, to = *start + *size;
        if (info.max_protection || !in_room(&from, &to)) break; /* unused room is free, for the program */
    }
    *readable = info.protection & VM_PROT_READ, *writable = info.protection & VM_PROT_WRITE;
    return true;
}
