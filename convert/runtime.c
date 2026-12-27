/* Lays the original program out in memory as Windows would and runs its converted code. */
#include "runtime.h"

#include <windows.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/mman.h>
#include <unistd.h>

extern const unsigned char kit_program_resources[];
extern const size_t kit_program_resources_size;

enum { STACK_TOP = 0x30000000, STACK_SIZE = 0x200000, HEAP_FIRST = 0x10000000, HEAP_END = 0x2f000000, RETURN_HERE = 0x7ffe0000, MAIN_BLOCK = 0x7ffd0000,
       REGION_FIRST = 0x31000000, REGION_END = 0x6f000000, CLASS_COUNT = 32 };

typedef struct Section {
    char name[8];
    uint32_t size, address, file_size, file_offset, unused[3], flags;
} Section;

static bool trace; /* GUEST_TRACE=1 lists every Windows call */
static uint32_t heap_next = HEAP_FIRST, heap_committed = HEAP_FIRST, region_next = REGION_FIRST;
static uint32_t free_blocks[CLASS_COUNT];

void guest_stop(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    fprintf(stderr, "converted program stopped: %s\n", text);
    fflush(NULL);
    _exit(70);
}

void missing(Cpu *c, uint32_t address)
{
    guest_stop("it reached code at 0x%x that was not converted (return address 0x%x). Convert again with --start 0x%x", address,
               M32(c->esp), address);
}
void unsupported(uint32_t address, const char *what) { guest_stop("no translation for \"%s\" at 0x%x", what, address); }

void guest_commit(uint32_t address, uint32_t size)
{
    uintptr_t page = (uintptr_t)getpagesize(), from = ((uintptr_t)GUEST_MEMORY + address) & ~(page - 1);
    uintptr_t to = ((uintptr_t)GUEST_MEMORY + address + size + page - 1) & ~(page - 1);
    if (mprotect((void *)from, to - from, PROT_READ | PROT_WRITE)) guest_stop("out of memory");
}

bool guest_is_committed(uint32_t address)
{
    mach_vm_address_t at = (mach_vm_address_t)(uintptr_t)(GUEST_MEMORY + address), asked = at;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t name = MACH_PORT_NULL;
    kern_return_t found = mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &name);
    return found == KERN_SUCCESS && at <= asked && info.protection & VM_PROT_READ;
}

uint32_t guest_reserve(uint32_t address, uint32_t size)
{
    if (address) return address & ~0xffffu;
    size = (size + 0xffff) & ~0xffffu;
    if (size > REGION_END - region_next) return 0;
    address = region_next;
    region_next += size;
    return address;
}

/* A few data symbols from the Microsoft C runtime; the game's DLLs read or pass them. */
uint32_t guest_data_symbol(const char *name)
{
    static uint32_t base;
    if (!base) {
        base = 0x6ff00000u; /* between the program's regions and its bridge table */
        guest_commit(base, 0x1000);
        memset(&M8(base), 0, 0x1000);
    }
    if (!strcmp(name, "_iob")) return base;          /* stdin, stdout, stderr, 0x20 bytes each */
    if (!strcmp(name, "_adjust_fdiv")) return base + 0x100; /* one word the DLL reads through a pointer */
    if (!strcmp(name, "_errno")) return base + 0x104;
    return 0;
}

/* Blocks are powers of two with their size class in the 16 bytes before them. */
uint32_t guest_alloc(uint32_t size)
{
    uint32_t class = 5;
    while (class < 29 && (1u << class) < (uint64_t)size + 16) ++class;
    uint32_t block = free_blocks[class], total = 1u << class;
    if (block) free_blocks[class] = M32(block + 8);
    else {
        if (total > HEAP_END - heap_next) return 0;
        block = heap_next;
        heap_next += total;
        while (heap_committed < heap_next) guest_commit(heap_committed, 0x100000), heap_committed += 0x100000;
    }
    M32(block) = class;
    M32(block + 4) = size;
    return block + 16;
}
uint32_t guest_size(uint32_t address) { return address ? M32(address - 12) : 0; }
void guest_free(uint32_t address)
{
    if (!address) return;
    uint32_t block = address - 16, class = M32(block);
    if (block < HEAP_FIRST || block >= heap_next || class >= CLASS_COUNT) guest_stop("it freed 0x%x, which is not from its heap", address);
    M32(block + 8) = free_blocks[class];
    free_blocks[class] = block;
}

static const Bridge *bridge[8192];
static size_t bridge_count;

static void collect_bridge(void)
{
    const Bridge *const tables[] = {guest_bridge_core, guest_bridge_user, guest_bridge_threads, guest_bridge_exceptions,
                                    guest_bridge_kernel, guest_bridge_media, guest_bridge_input, guest_bridge_calls,
                                    guest_bridge_d3d8_device, guest_bridge_d3d8_resources,
                                    guest_bridge_d3d9_core, guest_bridge_d3d9_device, guest_bridge_d3d9_resources, guest_bridge_extra,
                                    guest_bridge_d3d10_device, guest_bridge_d3d10_resources, guest_bridge_d3d10_shader,
                                    guest_bridge_d3d11_dxgi, guest_bridge_d3d11_device, guest_bridge_d3d11_context,
                                    guest_bridge_d3d11_resources, guest_bridge_d3d11_reflect, guest_bridge_xinput, guest_bridge_net, guest_bridge_net_names,
                                    guest_bridge_net_events, guest_bridge_d3d12_device, guest_bridge_d3d12_list, guest_bridge_d3d12_dxgi,
                                    guest_bridge_ole, guest_bridge_shell, guest_bridge_zlib, guest_bridge_crt, guest_bridge_legacy};
    for (size_t i = 0; i < sizeof tables / sizeof *tables; ++i) {
        for (const Bridge *entry = tables[i]; entry->name; ++entry) {
            if (bridge_count == sizeof bridge / sizeof *bridge) guest_stop("too many Windows calls");
            bridge[bridge_count++] = entry;
        }
    }
}

uint32_t bridge_address(const char *name)
{
    for (size_t i = 0; i < bridge_count; ++i) {
        if (!strcmp(bridge[i]->name, name)) return BRIDGE_BASE + (uint32_t)i * 16;
    }
    return 0;
}

uint32_t bridge_methods(const char *type)
{
    size_t length = strlen(type), count = 0, found = 0;
    for (size_t i = 0; i < bridge_count; ++i) {
        if (!strncmp(bridge[i]->name, type, length) && bridge[i]->name[length] == ':') count++;
    }
    if (!count) guest_stop("no table for %s", type);
    uint32_t table = guest_alloc((uint32_t)(count * 4));
    for (size_t i = 0; i < bridge_count; ++i) {
        if (!strncmp(bridge[i]->name, type, length) && bridge[i]->name[length] == ':')
            M32(table + 4 * (uint32_t)found++) = BRIDGE_BASE + (uint32_t)i * 16;
    }
    return table;
}

static const char *last_call = "none"; /* for the message when the program stops */
const char *guest_last_call(void) { return last_call; }

void call_guest(Cpu *c, uint32_t address)
{
    uint32_t index = (address - BRIDGE_BASE) / 16;
    if (address >= BRIDGE_BASE && index < bridge_count) {
        last_call = bridge[index]->name;
        if (trace) fprintf(stderr, "%s from 0x%x (0x%x 0x%x 0x%x 0x%x)\n", last_call, M32(c->esp), M32(c->esp + 4), M32(c->esp + 8), M32(c->esp + 12), M32(c->esp + 16));
        if (!bridge[index]->call) guest_stop("it called %s, which the bridge does not have yet", last_call);
        uint32_t top = c->esp;
        c->eip = M32(top);
        c->frame = 0;
        bridge[index]->call(c);
        if (trace) fprintf(stderr, "    = 0x%x\n", c->eax);
        if (c->esp <= top) guest_stop("%s lost its place on the stack", last_call);
        return;
    }
    index -= (uint32_t)bridge_count;
    if (address >= BRIDGE_BASE && index < guest_import_count)
        guest_stop("it called %s in %s from 0x%x, which the bridge does not have yet", guest_imports[index].name, guest_imports[index].library, M32(c->esp));
    size_t low = 0, high = guest_function_count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (guest_functions[middle].address < address) low = middle + 1;
        else high = middle;
    }
    if (low == guest_function_count || guest_functions[low].address != address) missing(c, address);
    guest_functions[low].run(c);
}

/* An exception or longjmp went to c->eip. If that part of the stack belongs to the function that started with entry, it
 * carries on here. When it does so again and again, in a loop, the earlier one ends first and this goes round. */
void guest_resume(Cpu *c, uint32_t entry)
{
    if (c->esp > entry) return;
    if (entry == c->resumed) {
        c->again = 1;
        return;
    }
    uint32_t before = c->resumed;
    do {
        c->again = 0;
        c->resumed = c->frame = entry;
        call_guest(c, c->eip);
    } while (c->again);
    c->resumed = before;
}

bool guest_try(Cpu *c, uint32_t address, const uint32_t *arguments, int count, uint32_t *result)
{
    const Cpu before = *c;
    for (int i = count; i--;) M32(c->esp -= 4) = arguments[i];
    M32(c->esp -= 4) = RETURN_HERE;
    uint32_t entry = c->esp;
    call_guest(c, address);
    if (c->eip != RETURN_HERE) guest_resume(c, entry);
    if (c->eip != RETURN_HERE || c->esp > before.esp) return false;
    *result = c->eax;
    int32_t budget = c->budget;
    *c = before;
    c->budget = budget;
    return true;
}

uint32_t guest_callback(uint32_t address, const uint32_t *arguments, int count)
{
    uint32_t result = 0;
    if (!guest_try(guest_cpu(), address, arguments, count, &result))
        guest_stop("an exception left the procedure at 0x%x, which Windows had called, for code outside it at 0x%x", address, guest_cpu()->eip);
    return result;
}

static const Section *sections(int *count)
{
    static Section table[96];
    static int found;
    if (!found) {
        uint32_t pe = *(const guest_u32 *)(kit_program_resources + 0x3c);
        found = *(const guest_u16 *)(kit_program_resources + pe + 6);
        if (found > 96) guest_stop("too many sections");
        memcpy(table, kit_program_resources + pe + 24 + *(const guest_u16 *)(kit_program_resources + pe + 20), (size_t)found * sizeof *table);
    }
    *count = found;
    return table;
}

uint32_t guest_from_file(const void *place)
{
    size_t offset = (size_t)((const unsigned char *)place - kit_program_resources);
    int count;
    const Section *s = sections(&count);
    for (int i = 0; i < count; ++i) {
        if (offset - s[i].file_offset < s[i].file_size) return guest_base + s[i].address + (uint32_t)(offset - s[i].file_offset);
    }
    return 0;
}

static uint32_t pe_u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint16_t pe_u16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* A converted DLL loads at its own preferred base, with all its sections and data as Windows laid them out. */
static uint32_t map_image(uint32_t base, const unsigned char *data, uint32_t size)
{
    if (!data || size < 0x40 || data[0] != 'M' || data[1] != 'Z') guest_stop("a DLL is not a PE file");
    uint32_t pe = pe_u32(data + 0x3c);
    if (pe > size - 24 || memcmp(data + pe, "PE\0\0", 4)) guest_stop("a DLL is not a PE file");
    unsigned sections_count = pe_u16(data + pe + 6);
    unsigned optional_size = pe_u16(data + pe + 20);
    if (optional_size < 64 || pe + 24 + optional_size > size) guest_stop("a DLL has a short PE header");
    const unsigned char *optional = data + pe + 24;
    uint32_t image_size = pe_u32(optional + 56), headers_size = pe_u32(optional + 60);
    uint32_t preferred = pe_u32(optional + 28);
    if (!image_size || base + image_size < base) guest_stop("a DLL has no room in memory");
    guest_commit(base, image_size);
    memset(&M8(base), 0, image_size);
    if (headers_size > size) headers_size = size;
    if (headers_size) memcpy(&M8(base), data, headers_size);
    size_t at = pe + 24 + optional_size;
    for (unsigned i = 0; i < sections_count; ++i, at += 40) {
        if (at + 40 > size) guest_stop("a DLL has a cut section table");
        uint32_t virtual_size = pe_u32(data + at + 8), address = pe_u32(data + at + 12);
        uint32_t raw_size = pe_u32(data + at + 16), raw = pe_u32(data + at + 20);
        if (address >= image_size) guest_stop("a DLL section lies outside its image");
        uint32_t space = image_size - address;
        uint32_t copy = raw_size < size - raw ? raw_size : size - raw;
        if (copy > space) copy = space;
        if (virtual_size < copy) virtual_size = copy;
        if (copy && raw <= size) memcpy(&M8(base + address), data + raw, copy);
    }
    if (base != preferred) {
        uint32_t delta = base - preferred;
        uint32_t reloc_rva = pe_u32(optional + 96 + 5 * 8), reloc_size = pe_u32(optional + 96 + 5 * 8 + 4);
        if (reloc_rva && reloc_rva + reloc_size <= image_size) {
            uint32_t at = reloc_rva;
            while (at + 8 <= reloc_rva + reloc_size) {
                uint32_t page = M32(base + at), block = M32(base + at + 4);
                if (block < 8 || at + block > reloc_rva + reloc_size) break;
                for (uint32_t i = at + 8; i + 2 <= at + block; i += 2) {
                    uint16_t entry = M16(base + i), kind = entry >> 12, offset = entry & 0xfff;
                    if (page + offset + (kind == 3 ? 4u : 2u) > image_size) continue;
                    if (kind == 3) M32(base + page + offset) += delta;
                    else if (kind == 1) M16(base + page + offset) = (uint16_t)(M16(base + page + offset) + (delta >> 16));
                }
                at += block;
            }
        }
    }
    return image_size;
}

static void load_program(void)
{
    void *at = mmap(GUEST_MEMORY, (size_t)1 << 32, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (at != GUEST_MEMORY) guest_stop("no room for the program's memory");
    int count;
    const Section *s = sections(&count);
    guest_commit(guest_base, 0x1000);
    memcpy(&M8(guest_base), kit_program_resources, s[0].file_offset < 0x1000 ? s[0].file_offset : 0x1000);
    for (int i = 0; i < count; ++i) {
        uint32_t size = s[i].size > s[i].file_size ? s[i].size : s[i].file_size;
        if (s[i].file_offset > kit_program_resources_size || s[i].file_size > kit_program_resources_size - s[i].file_offset)
            guest_stop("the .exe is cut short");
        guest_commit(guest_base + s[i].address, size);
        memcpy(&M8(guest_base + s[i].address), kit_program_resources + s[i].file_offset, s[i].file_size);
    }
    uint32_t heap_start = HEAP_FIRST;
    for (size_t i = 0; i < guest_module_count; ++i) {
        uint32_t span = map_image(guest_modules[i].base, guest_modules[i].data, guest_modules[i].size);
        uint32_t end = guest_modules[i].base + span;
        if (end > heap_start) heap_start = (end + 0xffffu) & ~0xffffu;
    }
    if (heap_start > HEAP_END) guest_stop("the game's DLLs leave no room for its heap");
    heap_next = heap_committed = heap_start;
    for (size_t i = 0; i < guest_linked_import_count; ++i) M32(guest_linked_imports[i].slot) = guest_linked_imports[i].address;
    for (size_t i = 0; i < guest_import_count; ++i) {
        char name[128]; /* a function known only by its number is there as LIBRARY#number */
        snprintf(name, sizeof name, "%s%s", guest_imports[i].name[0] == '#' ? guest_imports[i].library : "", guest_imports[i].name);
        bool is_data = !strcmp(guest_imports[i].name, "_iob") || !strcmp(guest_imports[i].name, "_adjust_fdiv");
        if (is_data) {
            M32(guest_imports[i].slot) = guest_data_symbol(guest_imports[i].name);
            continue;
        }
        uint32_t address = bridge_address(name);
        if (!address && trace) fprintf(stderr, "not in the bridge: %s %s at 0x%x\n", guest_imports[i].library, guest_imports[i].name,
            BRIDGE_BASE + (uint32_t)(bridge_count + i) * 16);
        M32(guest_imports[i].slot) = address ? address : BRIDGE_BASE + (uint32_t)(bridge_count + i) * 16;
    }
}

/* A thread's registers, and its block with its handler list, stack limits and own variables. */
void guest_start_cpu(Cpu *c, uint32_t stack, uint32_t stack_size)
{
    *c = (Cpu){.fcw = 0x27f, .mxcsr = 0x1f80, .esp = stack + stack_size - 0x100, .teb = guest_alloc(0x1000), .resumed = 0};
    if (stack + stack_size == STACK_TOP) c->teb = MAIN_BLOCK;
    memset(&M8(TEB), 0, 0x1000);
    M32(TEB) = 0xffffffff; /* end of the exception handler list */
    M32(TEB + 4) = stack + stack_size;
    M32(TEB + 8) = stack;
    M32(TEB + 0x18) = TEB;
    M32(TEB + 0x30) = MAIN_BLOCK + 0x1000;
    M32(TEB + 0xf94) = guest_alloc(4096); /* more TlsAlloc places */
    memset(&M8(M32(TEB + 0xf94)), 0, 4096);
    if (guest_tls[3]) { /* variables each thread has its own copy of */
        uint32_t block = guest_alloc(guest_tls[1] + guest_tls[2] + 16), blocks = guest_alloc(4);
        memset(&M8(block), 0, guest_tls[1] + guest_tls[2]);
        memcpy(&M8(block), &M8(guest_tls[0]), guest_tls[1]);
        M32(blocks) = block;
        M32(TEB + 0x2c) = blocks;
        M32(guest_tls[3]) = 0;
    }
}

static unsigned char *module_state;

static bool start_module(size_t index)
{
    if (!module_state) module_state = calloc(guest_module_count ? guest_module_count : 1, 1);
    if (module_state[index] == 2) return true;
    if (module_state[index] == 3) return false;
    if (module_state[index] == 1) return true;
    module_state[index] = 1;
    for (uint32_t i = 0; i < guest_modules[index].dep_count; ++i) {
        if (!start_module(guest_modules[index].deps[i])) return module_state[index] = 3, false;
    }
    if (guest_modules[index].entry) {
        const uint32_t arguments[] = {guest_modules[index].base, 1 /* DLL_PROCESS_ATTACH */, 0};
        if (!guest_callback(guest_modules[index].entry, arguments, 3)) return module_state[index] = 3, false;
    }
    module_state[index] = 2;
    return true;
}

uint32_t guest_load_module(uint32_t base)
{
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].base == base) return start_module(i) ? base : 0;
    }
    return 0;
}

/* The kit starts every program here; the original's own start-up code takes over. */
int APIENTRY WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    (void)instance, (void)previous, (void)command, (void)show;
    trace = getenv("GUEST_TRACE") != NULL;
    collect_bridge();
    load_program();
    guest_commit(STACK_TOP - STACK_SIZE, STACK_SIZE);
    guest_commit(MAIN_BLOCK, 0x2000);
    uint32_t process = MAIN_BLOCK + 0x1000; /* the process block, and at +0x800 its parameters: all zero but these */
    M32(process + 8) = guest_base;
    M32(process + 0x10) = process + 0x800;
    guest_start_cpu(guest_cpu(), STACK_TOP - STACK_SIZE, STACK_SIZE);
    guest_watch_memory();
    for (const uint32_t *start = guest_tls_callbacks; *start; ++start) guest_callback(*start, (const uint32_t[]){guest_base, 1, 0}, 3);
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].startup && !start_module(i)) guest_stop("%s did not start", guest_modules[i].name);
    }
    return (int)guest_callback(guest_entry, NULL, 0);
}
