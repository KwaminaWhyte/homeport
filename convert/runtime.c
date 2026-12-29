/* Lays the original program out in memory as Windows would and runs its converted code. */
#include "runtime.h"

#include <windows.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

extern const unsigned char kit_program_resources[];
extern const size_t kit_program_resources_size;

enum { STACK_TOP = 0x30000000, STACK_SIZE = 0x200000, HEAP_FIRST = 0x10000000, HEAP_END = 0x2f000000, RETURN_HERE = 0x7ffe0000, MAIN_BLOCK = 0x7ffd0000,
       CLASS_COUNT = 32, OWN_REGION = 0x4b1c0000, OWN_REGION_FROM = 0x200000 };

typedef struct Section {
    char name[8];
    uint32_t size, address, file_size, file_offset, unused[3], flags;
} Section;

static bool trace; /* GUEST_TRACE=1 lists every Windows call */
static uint32_t heap_next = HEAP_FIRST, heap_committed = HEAP_FIRST;
static uint32_t free_blocks[CLASS_COUNT];

enum { MAX_TLS = 128, THREAD_NOTIFY = 1 }; /* THREAD_NOTIFY matches convert.py and guest_tls_callbacks */
typedef struct TlsInfo {
    uint32_t base, data, size, zeros, index_addr;
    const uint32_t *callbacks; /* modules only: the generated null-terminated list */
} TlsInfo;
static TlsInfo tls_info[MAX_TLS];
static size_t tls_count;
static uint8_t *module_state, *module_disabled; /* 0 unloaded, 1 starting, 2 started */
static uint32_t *module_refs;
static const char *module_failure;
static bool detaching;
static void setup_tls(void);

extern void (*kit_let_go_of_wheels)(void); /* see kit/src/window/kit.h */
void guest_stop(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    fprintf(stderr, "converted program stopped: %s\n", text);
    fflush(NULL);
    if (kit_let_go_of_wheels) kit_let_go_of_wheels();
    _exit(70);
}

void missing(Cpu *c, uint32_t address)
{
    guest_stop("it reached code at 0x%x that was not converted (return address 0x%x). Convert again with --start 0x%x", address,
               M32(c->esp), address);
}
void unsupported(uint32_t address, const char *what) { guest_stop("no translation for \"%s\" at 0x%x", what, address); }

/* A few data symbols from the Microsoft C runtime; the game's DLLs read or pass them. */
uint32_t guest_data_symbol(const char *name)
{
    static uint32_t base;
    if (!base) {
        base = 0x6ff00000u; /* between the program's regions and its bridge table */
        guest_claim(base, 0x1000, false);
        guest_commit(base, 0x1000);
    }
    if (!strcmp(name, "_iob")) return base;          /* stdin, stdout, stderr, 0x20 bytes each */
    if (!strcmp(name, "_adjust_fdiv")) return base + 0x100; /* one word the DLL reads through a pointer */
    if (!strcmp(name, "_errno")) return base + 0x104;
    return 0;
}

/* Blocks are powers of two with their size class in the 16 bytes before them. Large ones get pages of their own, which
 * go back to the Mac when they are freed. */
uint32_t guest_alloc(uint32_t size)
{
    if (size > OWN_REGION_FROM && size < 0x7fff0000u) {
        uint32_t region = guest_reserve(size + 16);
        if (region) {
            guest_commit(region, size + 16);
            M32(region) = OWN_REGION;
            M32(region + 4) = size;
            return region + 16;
        }
    }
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
    uint32_t block = address - 16;
    bool region = !(block & 0xffff) && (block < HEAP_FIRST || block >= heap_next) && guest_is_committed(block) && M32(block) == OWN_REGION;
    if (region) {
        guest_give_back(block);
        return;
    }
    uint32_t class = block < HEAP_FIRST || block >= heap_next ? CLASS_COUNT : M32(block);
    if (class >= CLASS_COUNT) guest_stop("it freed 0x%x, which is not from its heap", address);
    M32(block + 8) = free_blocks[class];
    free_blocks[class] = block;
}

static const Bridge *bridge[8192];
static size_t bridge_count;

static void collect_bridge(void)
{
    const Bridge *const tables[] = {guest_bridge_core, guest_bridge_user, guest_bridge_threads, guest_bridge_exceptions, guest_bridge_memory,
                                    guest_bridge_kernel, guest_bridge_media, guest_bridge_ddraw, guest_bridge_ddraw_surface, guest_bridge_d3d7, guest_bridge_d3d7_device,
                                    guest_bridge_input, guest_bridge_calls,
                                    guest_bridge_d3d8_device, guest_bridge_d3d8_resources,
                                    guest_bridge_d3d9_core, guest_bridge_d3d9_device, guest_bridge_d3d9_resources, guest_bridge_extra,
                                    guest_bridge_d3d10_device, guest_bridge_d3d10_resources, guest_bridge_d3d10_shader,
                                    guest_bridge_d3d11_dxgi, guest_bridge_d3d11_device, guest_bridge_d3d11_context,
                                    guest_bridge_d3d11_resources, guest_bridge_d3d11_reflect, guest_bridge_xinput, guest_bridge_rawinput, guest_bridge_net, guest_bridge_net_names,
                                    guest_bridge_net_events, guest_bridge_d3d12_device, guest_bridge_d3d12_list, guest_bridge_d3d12_dxgi,
                                    guest_bridge_ole, guest_bridge_film, guest_bridge_film_stream, guest_bridge_codecs, guest_bridge_dialogs, guest_bridge_shell, guest_bridge_zlib, guest_bridge_crt, guest_bridge_legacy, guest_bridge_xaudio2};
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
    /* A program may believe that the interface goes on, when it is a newer one: that ends with a message, not in whatever lies behind. */
    enum { BEYOND = 64 };
    uint32_t table = guest_alloc((uint32_t)((count + BEYOND) * 4)), unknown = bridge_address("ComUnknownMethod");
    for (size_t i = 0; i < BEYOND; ++i) M32(table + 4 * (uint32_t)(count + i)) = unknown;
    for (size_t i = 0; i < bridge_count; ++i) {
        if (!strncmp(bridge[i]->name, type, length) && bridge[i]->name[length] == ':')
            M32(table + 4 * (uint32_t)found++) = BRIDGE_BASE + (uint32_t)i * 16;
    }
    return table;
}

static const GuestFunction *find_function(uint32_t address)
{
    size_t low = 0, high = guest_function_count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (guest_functions[middle].address < address) low = middle + 1;
        else high = middle;
    }
    return low < guest_function_count && guest_functions[low].address == address ? &guest_functions[low] : NULL;
}

bool guest_can_call(uint32_t address)
{
    uint32_t index = (address - BRIDGE_BASE) / 16;
    if (address >= BRIDGE_BASE && index < bridge_count) return !(address % 16) && bridge[index]->call;
    return find_function(address) != NULL;
}

static const char *last_call = "none"; /* for the message when the program stops */
const char *guest_last_call(void) { return last_call; }

void call_guest(Cpu *c, uint32_t address)
{
    /* Programs written in C++ call through a pointer all the time, and mostly to the same places. */
    static GuestFunction recent[4096];
    GuestFunction *place = &recent[(address ^ address >> 12) & 4095];
    if (place->address == address && place->run) {
        place->run(c);
        return;
    }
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
    const GuestFunction *function = find_function(address);
    if (!function) missing(c, address);
    *place = *function;
    place->run(c);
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
    guest_claim(base, image_size, true);
    guest_commit(base, image_size);
    guest_describe_section(base, headers_size < image_size ? headers_size : image_size, 0);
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
        guest_describe_section(base + address, virtual_size < space ? virtual_size : space, pe_u32(data + at + 36));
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
    guest_claim(guest_base, *(const guest_u32 *)(kit_program_resources + *(const guest_u32 *)(kit_program_resources + 0x3c) + 0x50), true);
    guest_commit(guest_base, 0x1000);
    guest_describe_section(guest_base, 0x1000, 0);
    memcpy(&M8(guest_base), kit_program_resources, s[0].file_offset < 0x1000 ? s[0].file_offset : 0x1000);
    for (int i = 0; i < count; ++i) {
        uint32_t size = s[i].size > s[i].file_size ? s[i].size : s[i].file_size;
        if (s[i].file_offset > kit_program_resources_size || s[i].file_size > kit_program_resources_size - s[i].file_offset)
            guest_stop("the .exe is cut short");
        guest_commit(guest_base + s[i].address, size);
        memcpy(&M8(guest_base + s[i].address), kit_program_resources + s[i].file_offset, s[i].file_size);
        guest_describe_section(guest_base + s[i].address, size, s[i].flags);
    }
    uint32_t heap_start = HEAP_FIRST;
    for (size_t i = 0; i < guest_module_count; ++i) {
        uint32_t span = map_image(guest_modules[i].base, guest_modules[i].data, guest_modules[i].size);
        uint32_t end = guest_modules[i].base + span;
        if (end > heap_start) heap_start = (end + 0xffffu) & ~0xffffu;
    }
    if (heap_start > HEAP_END) guest_stop("the game's DLLs leave no room for its heap");
    heap_next = heap_committed = heap_start;
    guest_claim(heap_start, HEAP_END - heap_start, false);
    setup_tls();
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

/* Each module's TLS template is copied into a fresh block for every thread, as Windows does. */
static void start_thread_tls(Cpu *c)
{
    if (!tls_count) return;
    uint32_t blocks = guest_alloc(4 * (uint32_t)tls_count);
    for (size_t i = 0; i < tls_count; ++i) {
        uint32_t total = tls_info[i].size + tls_info[i].zeros;
        uint32_t block = guest_alloc(total ? total : 1);
        if (total) {
            memset(&M8(block), 0, total);
            if (tls_info[i].size) memcpy(&M8(block), &M8(tls_info[i].data), tls_info[i].size);
        }
        M32(blocks + (uint32_t)i * 4) = block;
    }
    M32(TEB + 0x2c) = blocks;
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
    start_thread_tls(c);
}

/* The exe first, then each module in load order. Writes each module's index into its AddressOfIndex. */
static void setup_tls(void)
{
    tls_count = 0;
    if (guest_tls[3]) {
        TlsInfo *info = &tls_info[tls_count];
        *info = (TlsInfo){.base = guest_base, .data = guest_tls[0], .size = guest_tls[1], .zeros = guest_tls[2],
                          .index_addr = guest_tls[3], .callbacks = 0};
        M32(info->index_addr) = (uint32_t)tls_count++;
    }
    for (size_t i = 0; i < guest_module_count; ++i) {
        const GuestModule *m = &guest_modules[i];
        bool has = m->tls_index || m->tls_data || m->tls_size || m->tls_zeros || (m->tls_callbacks && m->tls_callbacks[0]);
        if (!has) continue;
        if (tls_count == MAX_TLS) guest_stop("too many modules with thread-local data");
        TlsInfo *info = &tls_info[tls_count];
        *info = (TlsInfo){.base = m->base, .data = m->tls_data, .size = m->tls_size, .zeros = m->tls_zeros,
                          .index_addr = m->tls_index, .callbacks = m->tls_callbacks};
        if (m->tls_index) M32(m->tls_index) = (uint32_t)tls_count;
        ++tls_count;
    }
}

static void ensure_modules(void)
{
    if (module_state) return;
    size_t count = guest_module_count ? guest_module_count : 1;
    module_state = calloc(count, 1);
    module_disabled = calloc(count, 1);
    module_refs = calloc(count, sizeof *module_refs);
}

static void call_tls_callbacks(const GuestModule *m, uint32_t reason, uint32_t reserved)
{
    if (!m->tls_callbacks) return;
    for (const uint32_t *callback = m->tls_callbacks; *callback; ++callback)
        guest_callback(*callback, (const uint32_t[]){m->base, reason, reserved}, 3);
}

/* Dependencies first: their TLS callbacks (DLL_PROCESS_ATTACH) and DllMain run before this module's. */
static bool start_module(size_t index)
{
    ensure_modules();
    if (module_state[index] == 2) return true;
    if (module_state[index] == 1) return true; /* a module or dependency being started */
    module_state[index] = 1;
    for (uint32_t i = 0; i < guest_modules[index].dep_count; ++i) {
        if (!start_module(guest_modules[index].deps[i])) return module_state[index] = 0, false;
    }
    call_tls_callbacks(&guest_modules[index], 1 /* DLL_PROCESS_ATTACH */, 0);
    if (guest_modules[index].entry) {
        const uint32_t arguments[] = {guest_modules[index].base, 1 /* DLL_PROCESS_ATTACH */, 0};
        if (!guest_callback(guest_modules[index].entry, arguments, 3)) {
            module_failure = guest_modules[index].name;
            return module_state[index] = 0, false;
        }
    }
    module_state[index] = 2;
    if (!module_refs[index]) module_refs[index] = 1;
    return true;
}

/* LoadLibrary: the first load runs initialization, later ones only take a reference. */
uint32_t guest_load_module(uint32_t base)
{
    ensure_modules();
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].base != base) continue;
        if (module_state[i] == 2) { ++module_refs[i]; return base; }
        if (module_state[i] == 1) return base;
        return start_module(i) ? base : 0;
    }
    return 0;
}

/* FreeLibrary: drop a reference; at zero call DllMain(DLL_PROCESS_DETACH) and TLS callbacks. */
bool guest_unload_module(uint32_t base)
{
    ensure_modules();
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].base != base) continue;
        if (module_state[i] != 2) return false;
        if (module_refs[i] > 1) { --module_refs[i]; return true; }
        module_refs[i] = 0;
        if (guest_modules[i].entry)
            guest_callback(guest_modules[i].entry, (const uint32_t[]){base, 0 /* DLL_PROCESS_DETACH */, 0}, 3);
        call_tls_callbacks(&guest_modules[i], 0, 0);
        module_state[i] = 0;
        return true;
    }
    return false;
}

bool guest_disable_thread_library_calls(uint32_t base)
{
    ensure_modules();
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].base == base) {
            module_disabled[i] = 1;
            return true;
        }
    }
    return base == guest_base;
}

/* Called through the exe's guest_tls_callbacks hook when a guest thread starts or ends. */
void guest_thread_notifications(uint32_t reason)
{
    if (reason != 2 && reason != 3) return;
    ensure_modules();
    if (reason == 2) { /* DLL_THREAD_ATTACH: TLS callbacks first, then DllMain */
        for (size_t i = 0; i < guest_module_count; ++i) {
            if (module_state[i] != 2) continue;
            call_tls_callbacks(&guest_modules[i], 2, 0);
            if (!module_disabled[i] && guest_modules[i].entry)
                guest_callback(guest_modules[i].entry, (const uint32_t[]){guest_modules[i].base, 2, 0}, 3);
        }
    } else { /* DLL_THREAD_DETACH: reverse order, DllMain before TLS callbacks */
        for (size_t i = guest_module_count; i--;) {
            if (module_state[i] != 2) continue;
            if (!module_disabled[i] && guest_modules[i].entry)
                guest_callback(guest_modules[i].entry, (const uint32_t[]){guest_modules[i].base, 3, 0}, 3);
            call_tls_callbacks(&guest_modules[i], 3, 0);
        }
    }
}

/* Process end (WinMain returning, ExitProcess or the last thread ending): detach loaded modules. */
static void guest_process_detach(void)
{
    if (detaching) return;
    detaching = true;
    ensure_modules();
    for (size_t i = guest_module_count; i--;) {
        if (module_state[i] != 2) continue;
        if (guest_modules[i].entry)
            guest_callback(guest_modules[i].entry, (const uint32_t[]){guest_modules[i].base, 0 /* DLL_PROCESS_DETACH */, 1}, 3);
        call_tls_callbacks(&guest_modules[i], 0, 1);
        module_state[i] = 0;
        module_refs[i] = 0;
    }
    for (const uint32_t *callback = guest_tls_callbacks; callback && *callback; ++callback) {
        if (*callback == THREAD_NOTIFY) continue;
        guest_callback(*callback, (const uint32_t[]){guest_base, 0, 1}, 3);
    }
}

/* The kit starts every program here; the original's own start-up code takes over. */
int APIENTRY WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    (void)instance, (void)previous, (void)command, (void)show;
    trace = getenv("GUEST_TRACE") != NULL;
    collect_bridge();
    load_program();
    guest_claim(STACK_TOP - STACK_SIZE - STACK_SPARE, STACK_SIZE + STACK_SPARE, false);
    guest_commit(STACK_TOP - STACK_SIZE, STACK_SIZE);
    guest_claim(MAIN_BLOCK, 0x20000, false); /* up to the end of what a program can have, RETURN_HERE too */
    guest_claim(BRIDGE_BASE, (uint32_t)(bridge_count + guest_import_count) * 16, false);
    guest_commit(MAIN_BLOCK, 0x2000);
    uint32_t process = MAIN_BLOCK + 0x1000; /* the process block, and at +0x800 its parameters: all zero but these */
    M32(process + 8) = guest_base;
    M32(process + 0x10) = process + 0x800;
    guest_start_cpu(guest_cpu(), STACK_TOP - STACK_SIZE, STACK_SIZE);
    guest_watch_memory();
    atexit(guest_process_detach);
    for (const uint32_t *start = guest_tls_callbacks; start && *start; ++start) {
        if (*start == THREAD_NOTIFY) continue;
        guest_callback(*start, (const uint32_t[]){guest_base, 1 /* DLL_PROCESS_ATTACH */, 0}, 3);
    }
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].startup && !start_module(i))
            guest_stop("%s did not start (DllMain returned FALSE for DLL_PROCESS_ATTACH)", module_failure ? module_failure : guest_modules[i].name);
    }
    int result = (int)guest_callback(guest_entry, NULL, 0);
    guest_process_detach();
    return result;
}
