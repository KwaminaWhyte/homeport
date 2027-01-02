/* Lays the original program out in memory as Windows would and runs its converted code. */
#include "last_words.h"
#include "runtime.h"
#include "guest_files.h"
#include "module_data.h"
#include "module_use.h"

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
       CLASS_COUNT = 32, PIECE = 0x4000000, MAX_PIECES = 64, OWN_REGION = 0x4b1c0000, OWN_REGION_FROM = 0x200000, LARGE_BLOCK = 0x80000, FREED = 0x46524545 };

typedef struct Section {
    char name[8];
    uint32_t size, address, file_size, file_offset, unused[3], flags;
} Section;

static bool trace; /* GUEST_TRACE=1 lists every Windows call */
/* The heap: first one piece from HEAP_FIRST to HEAP_END, and when that is full more of them from where VirtualAlloc takes its room. */
typedef struct Piece { uint32_t first, next, committed, end; } Piece;
static Piece heap[MAX_PIECES];
static size_t heap_pieces;
static uint32_t free_blocks[CLASS_COUNT];

enum { MAX_TLS = 128, THREAD_NOTIFY = 1 }; /* THREAD_NOTIFY matches convert.py and guest_tls_callbacks */
typedef struct TlsInfo {
    uint32_t base, data, size, zeros, index_addr;
    const uint32_t *callbacks; /* modules only: the generated null-terminated list */
} TlsInfo;
static TlsInfo tls_info[MAX_TLS];
static size_t tls_count;
static ModuleData **module_data;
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
    fflush(NULL);
    kit_tell("converted program stopped: %s\n", text);
    if (kit_let_go_of_wheels) kit_let_go_of_wheels();
    _exit(70);
}

bool guest_may_step(uint32_t address)
{
    if (address < 0x10000 || !guest_is_committed(address)) return false; /* the numbers of Windows functions never are */
    return M8(address) || ((address & 0xfff) != 0xfff && M8(address + 1)); /* two zeros are memory that nobody wrote to */
}

static uint32_t header_word(const unsigned char *file, uint32_t at) { return *(const guest_u32 *)(file + *(const guest_u32 *)(file + 0x3c) + at); }

/* Which converted DLL an address lies in, or -1. In memory it is longer than its file: what its header says counts. */
static int module_at(uint32_t address)
{
    for (size_t i = 0; i < guest_module_count; ++i) {
        const unsigned char *data = guest_modules[i].data;
        uint32_t header, size;
        memcpy(&header, data + 0x3c, 4), memcpy(&size, data + header + 24 + 56, 4);
        if (address - guest_modules[i].base < size) return (int)i;
    }
    return -1;
}
void guest_stopped_at(uint32_t address)
{
    const int module = module_at(address);
    if (module >= 0) guest_dll_stopped(guest_modules[module].name);
}
static bool in_an_image(uint32_t address)
{
    if (module_at(address) >= 0) return true;
    return address - guest_base < header_word(kit_program_resources, 0x50);
}

void missing(Cpu *c, uint32_t address)
{
    if (guest_may_step(address)) {
        if (guest_run_copy(c, address)) return;
        static uint32_t told[32];
        static size_t count;
        size_t i = 0;
        while (i < count && told[i] != address) ++i;
        if (i == count && count < sizeof told / sizeof *told && in_an_image(address)) {
            told[count++] = address;
            fprintf(stderr, "converted program: code at 0x%x was not converted, so it runs step by step, which is slow. Convert again with --start 0x%x\n", address, address);
            if (module_at(address) < 0 && (address & 0xfff) <= 0xff0) guest_start_unknown(address, (const unsigned char *)&M8(address));
        }
        guest_interpret(c, address);
        return;
    }
    guest_stopped_at(address);
    if (!in_an_image(address))
        guest_stop("it called 0x%x, which is neither its own code nor a call the bridge knows (return address 0x%x, last call %s)%s", address, M32(c->esp),
                   guest_last_call(), last_words_not_found());
    guest_stop("it reached code at 0x%x that was not converted (return address 0x%x). Convert again with --start 0x%x", address,
               M32(c->esp), address);
}
void unsupported(uint32_t address, const char *what) { guest_stopped_at(address), guest_stop("no translation for \"%s\" at 0x%x", what, address); }

static bool in_heap(uint32_t block)
{
    for (size_t i = 0; i < heap_pieces; ++i) {
        if (block - heap[i].first < heap[i].next - heap[i].first) return true;
    }
    return false;
}

static void add_piece(uint32_t first, uint32_t end) { heap[heap_pieces++] = (Piece){first, first, first, end}; }

/* Room for a block that no other had yet, or 0. A new piece is smaller when there is no place for a whole one. */
static uint32_t fresh_block(uint32_t total)
{
    size_t i = 0;
    while (i < heap_pieces && total > heap[i].end - heap[i].next) ++i;
    if (i == heap_pieces) {
        if (heap_pieces == MAX_PIECES) return 0;
        uint32_t size = total > PIECE ? total : PIECE, first;
        while (!(first = guest_reserve(size))) {
            if (size / 2 < total) return 0;
            size /= 2;
        }
        add_piece(first, first + size);
    }
    Piece *p = &heap[i];
    uint32_t block = p->next;
    p->next += total;
    while (p->committed < p->next) {
        uint32_t step = p->end - p->committed < 0x100000 ? p->end - p->committed : 0x100000;
        guest_commit(p->committed, step);
        p->committed += step;
    }
    return block;
}

/* Blocks are powers of two with their size class in the 16 bytes before them, and FREED in the last four when nobody has them. Large ones get pages of their own, which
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
    if (total < (uint64_t)size + 16) return 0;
    if (block) {
        free_blocks[class] = M32(block + 8);
        /* Windows takes blocks this large straight from the system, so they are always zeros. Games have come to rely on it. */
        if (size >= LARGE_BLOCK) memset(&M8(block + 16), 0, size);
    }
    else if (!(block = fresh_block(total))) return 0;
    M32(block) = class;
    M32(block + 4) = size;
    M32(block + 12) = 0;
    return block + 16;
}
uint32_t guest_size(uint32_t address) { return address ? M32(address - 12) : 0; }
bool guest_is_block(uint32_t address)
{
    uint32_t block = address - 16, room = 0;
    if (address < 16 || block & 15 || !guest_is_committed(block)) return false;
    if (in_heap(block)) room = M32(block + 12) == FREED ? 0 : M32(block) < 31 ? 1u << M32(block) : 0;
    else if (!(block & 0xffff) && M32(block) == OWN_REGION) return true;
    return (uint64_t)M32(block + 4) + 16 <= room;
}
void guest_free(uint32_t address)
{
    if (!address) return;
    uint32_t block = address - 16;
    bool region = !(block & 0xffff) && !in_heap(block) && guest_is_committed(block) && M32(block) == OWN_REGION;
    if (region) {
        guest_give_back(block);
        return;
    }
    uint32_t class = in_heap(block) ? M32(block) : CLASS_COUNT;
    if (class >= CLASS_COUNT) guest_stop("it freed 0x%x, which is not from its heap", address);
    M32(block + 8) = free_blocks[class];
    M32(block + 12) = FREED;
    free_blocks[class] = block;
}
bool guest_next_block(GuestBlock *b)
{
    uint32_t block = b->address ? b->address - 16 : 0, i = 0;
    if (block && in_heap(block)) {
        while (block - heap[i].first >= heap[i].next - heap[i].first) ++i;
        block += 1u << M32(block);
        if (block == heap[i].next && ++i < heap_pieces) block = heap[i].first;
    } else if (!block && heap_pieces) block = heap[0].first;
    else i = (uint32_t)heap_pieces;
    if (i < heap_pieces && block < heap[i].next) {
        const bool freed = M32(block + 12) == FREED;
        *b = (GuestBlock){block + 16, freed ? (1u << M32(block)) - 16 : M32(block + 4), i, freed};
        return true;
    }
    for (uint32_t region = b->address && !in_heap(b->address - 16) ? b->address - 16 : 0; (region = guest_next_reserved(region));) {
        if (region & 0xffff || in_heap(region) || !guest_is_committed(region) || M32(region) != OWN_REGION) continue;
        *b = (GuestBlock){region + 16, M32(region + 4), i, false};
        return true;
    }
    return false;
}

static const Bridge *bridge[16384];
static size_t bridge_count;

static void collect_bridge(void)
{
    const Bridge *const tables[] = {guest_bridge_core, guest_bridge_messages, guest_bridge_classes, guest_bridge_windows_more, guest_bridge_menus, guest_bridge_gdi_more, guest_bridge_clipboard, guest_bridge_console, guest_bridge_gdiplus,
                                    guest_bridge_image_lists, guest_bridge_shell_more, guest_bridge_choose, guest_bridge_kernel_more, guest_bridge_newer_calls, guest_bridge_internet, guest_bridge_absent, guest_bridge_user, guest_bridge_threads, guest_bridge_pool, guest_bridge_symbols, guest_bridge_exceptions, guest_bridge_memory,
                                    guest_bridge_kernel, guest_bridge_media, guest_bridge_sound_3d, guest_bridge_streams, guest_bridge_small, guest_bridge_midi, guest_bridge_mci, guest_bridge_capture, guest_bridge_mmio, guest_bridge_dmusic, guest_bridge_ddraw, guest_bridge_ddraw_surface, guest_bridge_d3d7, guest_bridge_d3d7_device,
                                    guest_bridge_input, guest_bridge_calls,
                                    guest_bridge_d3d8_device, guest_bridge_d3d8_resources,
                                    guest_bridge_d3d9_core, guest_bridge_d3d9_device, guest_bridge_d3d9_resources, guest_bridge_d3dx, guest_bridge_d3dx_shaders, guest_bridge_d3dx_mesh, guest_bridge_d3dx_x, guest_bridge_d3dx_anim, guest_bridge_d3dx_pictures, guest_bridge_d3dx_missing, guest_bridge_extra,
                                    guest_bridge_d3d10_device, guest_bridge_d3d10_resources, guest_bridge_d3d10_shader, guest_bridge_d3dcompiler,
                                    guest_bridge_d3d11_dxgi, guest_bridge_d3d11_device, guest_bridge_d3d11_context,
                                    guest_bridge_d3d11_resources, guest_bridge_d3d11_reflect, guest_bridge_xinput, guest_bridge_steam, guest_bridge_rawinput, guest_bridge_net, guest_bridge_net_names,
                                    guest_bridge_net_events, guest_bridge_d3d12_device, guest_bridge_d3d12_list, guest_bridge_d3d12_dxgi,
                                    guest_bridge_ole, guest_bridge_film, guest_bridge_film_stream, guest_bridge_film_filters, guest_bridge_x_files, guest_bridge_browser, guest_bridge_wasapi, guest_bridge_mf, guest_bridge_wic, guest_bridge_devices, guest_bridge_codecs, guest_bridge_dialogs, guest_bridge_shell, guest_bridge_zlib, guest_bridge_crt, guest_bridge_legacy, guest_bridge_crt_text, guest_bridge_crt_files, guest_bridge_crt_throw, guest_bridge_crt_universal, guest_bridge_crt_versions, guest_bridge_xaudio2,
                                    guest_bridge_wgl, guest_bridge_gl, guest_bridge_glu, guest_bridge_programs, guest_bridge_msvcp};
    for (size_t i = 0; i < sizeof tables / sizeof *tables; ++i) {
        for (const Bridge *entry = tables[i]; entry->name; ++entry) {
            if (bridge_count == sizeof bridge / sizeof *bridge) guest_stop("too many Windows calls");
            bridge[bridge_count++] = entry;
        }
    }
}

uint32_t bridge_address(const char *name)
{
    static const char *const same[][2] = {
#define SAME_NAME(name, other) {name, other},
#define SAME_NAME64(name, other)
#include "crt_same.inc"
    };
    for (size_t i = 0; i < bridge_count; ++i) {
        if (!strcmp(bridge[i]->name, name)) return BRIDGE_BASE + (uint32_t)i * 16;
    }
    for (size_t i = 0; i < sizeof same / sizeof *same; ++i) {
        if (!strcmp(same[i][0], name)) return bridge_address(same[i][1]);
    }
    return 0;
}

/* A call of one library. Where it does something else there than under the same name in others, it stands in the bridge as LIBRARY!name. */
uint32_t bridge_address_in(const char *library, const char *name)
{
    const size_t length = strcspn(library, ".");
    for (size_t i = 0; i < bridge_count; ++i) {
        const char *own = strchr(bridge[i]->name, '!');
        if (own && (size_t)(own - bridge[i]->name) == length && !strncasecmp(bridge[i]->name, library, length) && !strcmp(own + 1, name)) return BRIDGE_BASE + (uint32_t)i * 16;
    }
    return bridge_address(name);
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

const GuestFunction *guest_function(uint32_t address)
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
    if (address < guest_functions[1].address || address > guest_functions[guest_function_count - 1].address) return false;
    return guest_function(address) != NULL;
}

static const char *last_call = "none"; /* for the message when the program stops */
const char *guest_last_call(void) { return last_call; }

/* Some programs read and write the last error in the thread's block themselves. So that place and the kit's own agree whenever one side
 * hands over to the other. */
#define LAST_ERROR(c) M32((c)->teb + 0x34)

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
        if (trace) fprintf(stderr, "%s from 0x%x (0x%x 0x%x 0x%x 0x%x) in 0x%x\n", last_call, M32(c->esp), M32(c->esp + 4), M32(c->esp + 8), M32(c->esp + 12), M32(c->esp + 16), (unsigned)GetCurrentThreadId());
        if (!bridge[index]->call) guest_stopped_at(M32(c->esp)), guest_stop("it called %s, which the bridge does not have yet", last_call);
        uint32_t top = c->esp;
        c->eip = M32(top);
        c->frame = 0;
        SetLastError(LAST_ERROR(c));
        bridge[index]->call(c);
        LAST_ERROR(c) = GetLastError();
        if (trace) fprintf(stderr, "    = 0x%x of %s in 0x%x\n", c->eax, bridge[index]->name, (unsigned)GetCurrentThreadId());
        if (c->esp <= top && bridge[index]->call != guest_make_frame) guest_stop("%s lost its place on the stack", last_call);
        return;
    }
    index -= (uint32_t)bridge_count;
    if (address >= BRIDGE_BASE && index < guest_import_count)
        guest_stopped_at(M32(c->esp)), guest_stop("it called %s in %s from 0x%x, which the bridge does not have yet", guest_imports[index].name, guest_imports[index].library, M32(c->esp));
    const GuestFunction *function = guest_function(address);
    if (!function) {
        missing(c, address);
        return;
    }
    *place = *function;
    place->run(c);
}

/* An exception, longjmp or a jump by return went to c->eip. If that part of the stack belongs to the function that started with
 * entry, or to one that it called, it carries on here, until it comes back to where the function expected it: to `expected`.
 * Or until the function itself has ended.
 * One that goes on elsewhere in itself again and again, in a loop, would do that from inside this each time. So the inner one
 * ends then, and the outermost goes round. Below `slot`, where the call put its return address, it is not itself yet. */
void guest_resume(Cpu *c, uint32_t entry, uint32_t expected, uint32_t slot)
{
    const uint32_t before = c->resumed;
    while (c->esp <= entry && c->eip != expected && (c->esp <= slot || before != entry)) {
        c->resumed = c->frame = entry;
        call_guest(c, c->eip);
        c->resumed = before;
    }
}

bool guest_try(Cpu *c, uint32_t address, const uint32_t *arguments, int count, uint32_t *result)
{
    const Cpu before = *c;
    for (int i = count; i--;) M32(c->esp -= 4) = arguments[i];
    M32(c->esp -= 4) = RETURN_HERE;
    LAST_ERROR(c) = GetLastError();
    uint32_t entry = c->esp;
    call_guest(c, address);
    if (c->eip != RETURN_HERE) guest_resume(c, entry, RETURN_HERE, entry);
    if (c->eip != RETURN_HERE || c->esp > before.esp) return false;
    *result = c->eax;
    SetLastError(LAST_ERROR(c));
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
    add_piece(heap_start, HEAP_END);
    guest_claim(heap_start, HEAP_END - heap_start, false);
    guest_keep_movable();
    setup_tls();
    for (size_t i = 0; i < guest_linked_import_count; ++i) M32(guest_linked_imports[i].slot) = guest_linked_imports[i].address;
    for (size_t i = 0; i < guest_import_count; ++i) {
        char name[128]; /* a function known only by its number is there as LIBRARY#number */
        snprintf(name, sizeof name, "%s%s", guest_imports[i].name[0] == '#' ? guest_imports[i].library : "", guest_imports[i].name);
        uint32_t address = bridge_address_in(guest_imports[i].library, name);
        if (!address) address = guest_data_symbol(name);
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
void guest_start_cpu(Cpu *c, uint32_t stack, uint32_t stack_size, uint32_t thread)
{
    *c = (Cpu){.fcw = 0x27f, .mxcsr = 0x1f80, .esp = stack + stack_size - 0x100, .teb = guest_alloc(0x1000), .resumed = 0};
    if (stack + stack_size == STACK_TOP) c->teb = MAIN_BLOCK;
    memset(&M8(TEB), 0, 0x1000);
    M32(TEB) = 0xffffffff; /* end of the exception handler list */
    M32(TEB + 4) = stack + stack_size;
    M32(TEB + 8) = stack;
    M32(TEB + 0x18) = TEB;
    M32(TEB + 0x30) = MAIN_BLOCK + 0x1000;
    M32(TEB + 0x20) = GetCurrentProcessId();
    M32(TEB + 0x24) = thread;
    M32(TEB + 0xf94) = guest_alloc(4096); /* more TlsAlloc places */
    memset(&M8(M32(TEB + 0xf94)), 0, 4096);
    start_thread_tls(c);
}

/* What guest_start_cpu took, once the thread has ended. */
void guest_end_cpu(Cpu *c)
{
    if (!c->teb || c->teb == MAIN_BLOCK) return;
    const uint32_t blocks = M32(TEB + 0x2c);
    for (size_t i = 0; blocks && i < tls_count; ++i) guest_free(M32(blocks + (uint32_t)i * 4));
    guest_free(blocks);
    guest_free(M32(TEB + 0xf94));
    guest_free(TEB);
    c->teb = 0;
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

static size_t module_count(void) { return guest_module_count; }
static const char *module_name(size_t i) { return guest_modules[i].name; }
static const uint32_t *module_needs(size_t i, uint32_t *count) { return *count = guest_modules[i].dep_count, guest_modules[i].deps; }

static uint32_t remade_tls;
static void remake_tls(Cpu *c)
{
    const TlsInfo *info = &tls_info[remade_tls];
    const uint32_t blocks = TEB ? M32(TEB + 0x2c) : 0, block = blocks ? M32(blocks + remade_tls * 4) : 0;
    if (!block) return;
    memcpy(&M8(block), &M8(info->data), info->size);
    memset(&M8(block + info->size), 0, info->zeros);
}
static void module_made_new(size_t i, bool ran_before)
{
    if (!module_data) module_data = calloc(guest_module_count + 1, sizeof *module_data);
    module_data_fresh(&module_data[i], &M8(guest_modules[i].base));
    if (!ran_before) return;
    for (remade_tls = 0; remade_tls < tls_count; ++remade_tls) {
        if (tls_info[remade_tls].base != guest_modules[i].base) continue;
        if (guest_modules[i].tls_index) M32(guest_modules[i].tls_index) = remade_tls; /* it is one of its variables */
        guest_each_thread(remake_tls);
    }
}
typedef uint32_t BlockWord;
#define BLOCK_WORD(at) M32(at)
static uint32_t block_room(uint32_t size)
{
    const uint32_t at = guest_alloc(size);
    return memset(&M8(at), 0, size), at;
}
#include "process_block.h"
static void module_listed(size_t i, bool runs)
{
    if (runs) block_list_module(i + 1, guest_modules[i].name, guest_modules[i].base, guest_modules[i].entry, header_word(guest_modules[i].data, 0x50));
    else block_forget_module(i + 1);
}

static bool module_tells(size_t i, uint32_t reason, uint64_t reserved, bool threads_too)
{
    const GuestModule *m = &guest_modules[i];
    const uint32_t arguments[] = {m->base, reason, (uint32_t)reserved};
    const bool begins = reason == PROCESS_BEGINS || reason == THREAD_BEGINS;
    bool answer = true;
    for (int part = 0; part < 2; ++part) { /* as it begins its TLS callbacks come first, as it ends its DllMain */
        if ((part == 0) == begins) {
            for (const uint32_t *callback = m->tls_callbacks; callback && *callback; ++callback) guest_callback(*callback, arguments, 3);
        } else if (threads_too && m->entry) answer = guest_callback(m->entry, arguments, 3) != 0;
    }
    return answer;
}

static size_t module_with_base(uint32_t base)
{
    size_t i = 0;
    while (i < guest_module_count && guest_modules[i].base != base) ++i;
    return i;
}
bool guest_module_started(uint32_t base)
{
    const size_t i = module_with_base(base);
    return i < guest_module_count && module_use(i)->state != MODULE_OFF;
}
uint32_t guest_module_at(uint32_t address)
{
    const int i = module_at(address);
    if (i >= 0) return guest_module_started(guest_modules[i].base) ? guest_modules[i].base : 0;
    return address - guest_base < header_word(kit_program_resources, 0x50) ? guest_base : 0;
}

/* LoadLibrary: the first load runs its DllMain, later ones only take a reference. */
uint32_t guest_load_module(uint32_t base)
{
    const size_t i = module_with_base(base);
    return i < guest_module_count && module_load(i, &module_failure, module_name) ? base : 0;
}
bool guest_unload_module(uint32_t base)
{
    if (!guest_module_started(base)) return false;
    module_let_go(module_with_base(base));
    return true;
}
void guest_keep_module(uint32_t base)
{
    if (guest_module_started(base)) module_use(module_with_base(base))->stays = true;
}

bool guest_disable_thread_library_calls(uint32_t base)
{
    const size_t i = module_with_base(base);
    if (i < guest_module_count) module_use(i)->no_threads = true;
    return i < guest_module_count || base == guest_base;
}

/* Called through the exe's guest_tls_callbacks hook when a guest thread starts or ends. */
void guest_thread_notifications(uint32_t reason)
{
    if (reason == THREAD_BEGINS || reason == THREAD_ENDS) modules_hear_of_thread(reason == THREAD_BEGINS);
}

/* Process end (WinMain returning, ExitProcess or the last thread ending). */
static void guest_process_detach(void)
{
    if (detaching) return;
    detaching = true;
    modules_end();
    for (const uint32_t *callback = guest_tls_callbacks; callback && *callback; ++callback) {
        if (*callback == THREAD_NOTIFY) continue;
        guest_callback(*callback, (const uint32_t[]){guest_base, PROCESS_ENDS, 1}, 3);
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
    make_process_block(MAIN_BLOCK + 0x1000, guest_base, guest_entry, header_word(kit_program_resources, 0x50), PROCESS_HEAP);
    guest_start_cpu(guest_cpu(), STACK_TOP - STACK_SIZE, STACK_SIZE, GetCurrentThreadId());
    guest_watch_memory();
    kit_before_exit = guest_process_detach;
    kit_program_missing = guest_program_missing;
    atexit(guest_process_detach); /* for exit() without ExitProcess */
    for (const uint32_t *start = guest_tls_callbacks; start && *start; ++start) {
        if (*start == THREAD_NOTIFY) continue;
        guest_callback(*start, (const uint32_t[]){guest_base, 1 /* DLL_PROCESS_ATTACH */, 0}, 3);
    }
    for (size_t i = 0; i < guest_module_count; ++i) {
        module_use(i)->stays = guest_modules[i].startup;
    }
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].startup && !module_load(i, &module_failure, module_name))
            guest_stop("%s did not start (DllMain returned FALSE for DLL_PROCESS_ATTACH)", module_failure ? module_failure : guest_modules[i].name);
    }
    int result = (int)guest_callback(guest_entry, NULL, 0);
    last_words(result);
    guest_process_detach();
    return result;
}
