/* Lays a 64-bit program out in the Mac's own memory as Windows would, and runs its converted code. See docs/64-bit.md. */
#include "last_words.h"
#include "runtime64.h"
#include "turns64.h"
#include "guest_files.h"
#include "module_data.h"
#include "module_use.h"

#include <windows.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <crt_externs.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/mman.h>
#include <unistd.h>

enum { GRAIN = 0x10000, TEB_SIZE = 0x2000, PEB_SIZE = 0x1000, NO_RELOCATIONS = 1, MAX_STACK = 64 << 20, MIN_STACK = 1 << 20 };
/* flow64.h tells converted code that these never change, which is true once they are set here. */
#ifdef GUEST_APART /* the game's code is a library of its own, which holds the table: see app/runner */
extern uint64_t *const guest_image_table;
#define guest_image guest_image_table
#else
uint64_t guest_image[GUEST_MODULES] __attribute__((visibility("hidden")));
#endif
const char guest_return_here64[64] = "return here";
const Crossing64 *guest_crossing64;

static bool trace; /* GUEST_TRACE=1 lists every Windows call */
static uint32_t tls_index[GUEST_MODULES], tls_count;
static ModuleData *module_data[GUEST_MODULES];
static uint64_t process_block;
static const char *module_failure;

extern void (*kit_let_go_of_wheels)(void); /* see kit/src/window/kit.h */
void guest_stop64(const char *format, ...)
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

/* -- Images ------------------------------------------------------------------ */

uint64_t guest_base64(size_t module) { return guest_image[module]; }
int guest_module_at64(uint64_t address)
{
    for (size_t i = 0; i < guest_module_count64; ++i) {
        if (address - guest_image[i] < guest_modules64[i].image_size) return (int)i;
    }
    return -1;
}
void guest_stopped_at64(uint64_t address)
{
    const int module = guest_module_at64(address);
    if (module > 0) guest_dll_stopped(guest_modules64[module].name);
}

/* The address of a place, in the words that --start and the converter's log use. */
static const char *place_name(uint64_t address)
{
    static char text[2][160];
    static int turn;
    char *out = text[turn ^= 1];
    int module = guest_module_at64(address);
    if (module < 0) snprintf(out, sizeof text[0], "0x%llx", (unsigned long long)address);
    else if (!module) snprintf(out, sizeof text[0], "0x%llx", (unsigned long long)(address - guest_image[0]));
    else snprintf(out, sizeof text[0], "0x%llx in %s", (unsigned long long)(address - guest_image[module]), guest_modules64[module].name);
    return out;
}

/* mapped64.c */
void guest_keep_room64(void);
void *guest_map_at64(uint64_t at, uint64_t size, int protection);
static void *first_place;
static size_t whole(size_t size) { return (size + GRAIN - 1) & ~(size_t)(GRAIN - 1); }
static void *map_at(uint64_t preferred, size_t size) { return guest_map_at64(preferred, whole(size), PROT_READ | PROT_WRITE); }
static uint32_t u32(const unsigned char *p) { return *(const guest_u32 *)p; }
static uint16_t u16(const unsigned char *p) { return *(const guest_u16 *)p; }
static bool cannot_move(const GuestModule64 *m)
{
    const uint32_t pe = *m->size < 0x40 ? 0 : u32(m->data + 0x3c);
    return pe && *m->size > 0x108 && pe < *m->size - 0x108 && u16(m->data + pe + 22) & NO_RELOCATIONS;
}
/* macOS lays out a process anew each time, and now and then puts something of its own where a program must be that cannot move.
 * Then this process starts itself over, before anything has happened, until the place is free. */
#define STARTS_OVER "KIT_STARTS_OVER"
enum { MOST_STARTS = 50 };
__attribute__((constructor(101))) static void take_place(int count, char **words)
{
    (void)count;
    if (!guest_module_count64) return;
    const char *before = getenv(STARTS_OVER);
    const int starts = before ? atoi(before) : 0;
    unsetenv(STARTS_OVER); /* not for the programs that this one starts */
    guest_keep_room64();
    first_place = map_at(guest_modules64[0].preferred, guest_modules64[0].image_size);
    if (first_place || starts >= MOST_STARTS || !cannot_move(&guest_modules64[0])) return;
    char path[PATH_MAX], number[12];
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size)) return;
    snprintf(number, sizeof number, "%d", starts + 1);
    setenv(STARTS_OVER, number, 1);
    execve(path, words, *_NSGetEnviron());
    unsetenv(STARTS_OVER); /* it did not work: map_module says why the program cannot run */
}

static void relocate(uint64_t base, uint64_t delta, uint32_t at, uint32_t size, uint32_t image_size)
{
    for (uint32_t end = at + size; at + 8 <= end;) {
        uint32_t page = M32(base + at), block = M32(base + at + 4);
        if (block < 8 || at + block > end) break;
        for (uint32_t i = at + 8; i + 2 <= at + block; i += 2) {
            uint16_t entry = M16(base + i);
            uint32_t place = page + (entry & 0xfff);
            if (place + 8 > image_size) continue;
            if (entry >> 12 == 10) M64(base + place) += delta;
            else if (entry >> 12 == 3) M32(base + place) += (uint32_t)delta;
        }
        at += block;
    }
}

static void map_module(size_t number)
{
    const GuestModule64 *m = &guest_modules64[number];
    const unsigned char *data = m->data;
    size_t size = *m->size;
    if (size < 0x40 || memcmp(data, "MZ", 2)) guest_stop64("%s is not a program", m->name);
    uint32_t pe = u32(data + 0x3c);
    if (pe > size - 0x108 || memcmp(data + pe, "PE\0\0", 4) || u16(data + pe + 24) != 0x20b) guest_stop64("%s is not a 64-bit program", m->name);
    const unsigned char *optional = data + pe + 24;
    uint32_t sections = u16(data + pe + 6), headers = u32(optional + 60), table = pe + 24 + u16(data + pe + 20);
    void *place = number ? map_at(m->preferred, m->image_size) : first_place;
    if (!place) {
        if (u16(data + pe + 22) & NO_RELOCATIONS) guest_stop64("%s only runs at 0x%llx, where something else is", m->name, (unsigned long long)m->preferred);
        size_t room = whole(m->image_size) + GRAIN;
        void *any = mmap(NULL, room, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
        if (any == MAP_FAILED) guest_stop64("no room for %s in memory", m->name);
        place = (void *)whole((size_t)any);
    }
    uint64_t base = guest_image[number] = (uint64_t)place;
    guest_claim64(base, m->image_size, true);
    if (headers > size) headers = (uint32_t)size;
    memcpy(place, data, headers < m->image_size ? headers : m->image_size);
    for (uint32_t i = 0; i < sections; ++i) {
        const unsigned char *s = data + table + i * 40;
        if (table + (i + 1) * 40 > size) guest_stop64("%s has a cut section table", m->name);
        uint32_t address = u32(s + 12), raw_size = u32(s + 16), raw = u32(s + 20);
        if (address >= m->image_size) guest_stop64("a section of %s lies outside its image", m->name);
        if (raw_size > m->image_size - address) raw_size = m->image_size - address;
        if (raw > size || raw_size > size - raw) guest_stop64("%s is cut short", m->name);
        memcpy((char *)place + address, data + raw, raw_size);
    }
    if (base != m->preferred) {
        relocate(base, base - m->preferred, u32(optional + 112 + 5 * 8), u32(optional + 112 + 5 * 8 + 4), m->image_size);
        M64(base + pe + 24 + 24) = base;
    }
}

/* Once the runtime has filled in the calls. */
static void protect_module(size_t number)
{
    const GuestModule64 *m = &guest_modules64[number];
    uint32_t pe = u32(m->data + 0x3c), sections = u16(m->data + pe + 6), table = pe + 24 + u16(m->data + pe + 20);
    guest_describe_section64(guest_image[number], u32(m->data + pe + 24 + 60), 0x40000000);
    for (uint32_t i = 0; i < sections; ++i) {
        const unsigned char *s = m->data + table + i * 40;
        uint32_t size = u32(s + 8) > u32(s + 16) ? u32(s + 8) : u32(s + 16), address = u32(s + 12);
        if (size > m->image_size - address) size = m->image_size - address;
        guest_describe_section64(guest_image[number] + address, size, u32(s + 36));
    }
}

/* -- Functions --------------------------------------------------------------- */

const GuestFunction64 *guest_function64(uint64_t address)
{
    int module = guest_module_at64(address);
    if (module < 0) return NULL;
    const GuestFunction64 *all = guest_modules64[module].functions;
    uint32_t rva = (uint32_t)(address - guest_image[module]);
    size_t low = 0, high = guest_modules64[module].function_count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (all[middle].rva < rva) low = middle + 1;
        else high = middle;
    }
    return low < guest_modules64[module].function_count && all[low].rva == rva ? &all[low] : NULL;
}

typedef struct HostPlace { uint64_t start; const GuestFunction64 *function; uint32_t module; } HostPlace;
static int by_place(const void *a, const void *b)
{
    uint64_t x = ((const HostPlace *)a)->start, y = ((const HostPlace *)b)->start;
    return (x > y) - (x < y);
}
const GuestFunction64 *guest_function_of64(uint64_t place, uint64_t *image)
{
    static HostPlace *all;
    static size_t count;
    if (!all) { /* the first time that a fault asks */
        for (size_t m = 0; m < guest_module_count64; ++m) count += guest_modules64[m].function_count;
        all = malloc(count * sizeof *all);
        size_t n = 0;
        for (size_t m = 0; m < guest_module_count64; ++m) {
            for (uint32_t i = 0; i < guest_modules64[m].function_count; ++i)
                all[n++] = (HostPlace){(uint64_t)guest_modules64[m].functions[i].run, &guest_modules64[m].functions[i], (uint32_t)m};
        }
        qsort(all, count, sizeof *all, by_place);
    }
    size_t low = 0, high = count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (all[middle].start <= place) low = middle + 1;
        else high = middle;
    }
    if (!low || place - all[low - 1].start > 0x4000000) return NULL;
    if (image) *image = guest_image[all[low - 1].module];
    return all[low - 1].function;
}

bool guest_can_call64(uint64_t address)
{
    KnownCall64 known;
    return guest_function64(address) || bridge_known64(address, &known) || address - (uint64_t)guest_imports64 < guest_import_count64 * sizeof *guest_imports64;
}

/* The program's memory is the Mac's own, where the Mac's code lies too. Only that can be executed. */
bool guest_may_step64(uint64_t address)
{
    static _Thread_local mach_vm_address_t start; /* what was asked about last */
    static _Thread_local mach_vm_size_t size;
    if (address - start >= size) {
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object;
        mach_vm_address_t at = address;
        mach_vm_size_t bytes;
        if (mach_vm_region(mach_task_self(), &at, &bytes, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object) || at > address) return false;
        if (!(info.protection & VM_PROT_READ) || info.protection & VM_PROT_EXECUTE) return false;
        start = at, size = bytes;
    }
    return M8(address) || ((address & 0xfff) != 0xfff && M8(address + 1)); /* two zeros are memory that nobody wrote to */
}

void missing64(Cpu64 *c, uint64_t target)
{
    if (guest_may_step64(target)) {
        static uint64_t told[32];
        static size_t count;
        size_t i = 0;
        while (i < count && told[i] != target) ++i;
        if (i == count && count < sizeof told / sizeof *told && guest_module_at64(target) >= 0) {
            told[count++] = target;
            fprintf(stderr, "converted program: code at %s was not converted, so it runs step by step, which is slow\n", place_name(target));
            if (!guest_module_at64(target) && (target & 0xfff) <= 0xff0) guest_start_unknown((uint32_t)(target - guest_image[0]), (const unsigned char *)&M8(target));
        }
        guest_interpret64(c, target);
        return;
    }
    guest_stopped_at64(guest_module_at64(target) > 0 ? target : M64(c->rsp));
    if (guest_module_at64(target) > 0) guest_stop64("it reached code at %s that was not converted (return address %s)", place_name(target), place_name(M64(c->rsp)));
    if (!guest_module_at64(target))
        guest_stop64("it reached code at %s that was not converted (return address %s). Convert again with --start %s", place_name(target), place_name(M64(c->rsp)), place_name(target));
    guest_stop64("it called 0x%llx, which is neither its own code nor a call the bridge knows (return address %s, last call %s)%s", (unsigned long long)target,
                 place_name(M64(c->rsp)), guest_last_call64(), last_words_not_found());
}
void unsupported64(uint64_t address, const char *what) { guest_stopped_at64(address), guest_stop64("no translation for \"%s\" at %s", what, place_name(address)); }

/* -- Calls ------------------------------------------------------------------- */

static const char *last_call = "none"; /* for the message when the program stops */
const char *guest_last_call64(void) { return last_call; }

/* Go's programs read and write the last error in the thread's block themselves, without GetLastError. So that place and the kit's own
 * agree whenever one side hands over to the other. */
#define LAST_ERROR(c) M32((c)->teb + 0x68)

static void call_kit(Cpu64 *c, uint64_t target, GuestCall64 call, const char *name)
{
    last_call = name;
    if (trace) fprintf(stderr, "%s from %s (0x%llx 0x%llx 0x%llx 0x%llx) in 0x%x\n", name, place_name(M64(c->rsp)), (unsigned long long)c->rcx, (unsigned long long)c->rdx,
                       (unsigned long long)c->r8, (unsigned long long)c->r9, (unsigned)GetCurrentThreadId());
    c->frame = 0;
    SetLastError(LAST_ERROR(c));
    call(c, target);
    LAST_ERROR(c) = GetLastError();
    if (trace) fprintf(stderr, "    = 0x%llx of %s in 0x%x\n", (unsigned long long)c->rax, name, (unsigned)GetCurrentThreadId());
}

typedef struct Import { uint64_t address, slot; GuestCall64 call; const char *name; } Import;
static Import *imports;

static void missing_import(Cpu64 *c, uint64_t target)
{
    const GuestImport64 *i = (const GuestImport64 *)target;
    guest_stopped_at64(M64(c->rsp));
    guest_stop64("it called %s in %s from %s, which the bridge does not have yet", i->name, i->library, place_name(M64(c->rsp)));
}

void call_import64(Cpu64 *c, uint32_t number)
{
    const Import *i = &imports[number];
    uint64_t target = M64(i->slot);
    if (__builtin_expect(target != i->address || !i->call, 0)) call_guest64(c, target); /* the program put another function there */
    else call_kit(c, target, i->call, i->name);
}

void call_guest64(Cpu64 *c, uint64_t target)
{
    /* Programs written in C++ call through a pointer all the time, and mostly to the same places. */
    static struct Recent { uint64_t address; void (*run)(Cpu64 *c); KnownCall64 known; } recent[8192];
    struct Recent *place = &recent[(target >> 2 ^ target >> 15) & 8191];
    if (place->address == target && target) {
        if (place->run) place->run(c);
        else call_kit(c, target, place->known.call, place->known.name);
        return;
    }
    const GuestFunction64 *function = guest_function64(target);
    KnownCall64 known;
    if (function) {
        *place = (struct Recent){.address = target, .run = function->run};
        function->run(c);
    } else if (bridge_known64(target, &known)) {
        *place = (struct Recent){.address = target, .known = known};
        call_kit(c, target, known.call, known.name);
    } else if (target - (uint64_t)guest_imports64 < guest_import_count64 * sizeof *guest_imports64) missing_import(c, target);
    else missing64(c, target);
}

/* See guest_resume in runtime.c. */
void guest_resume64(Cpu64 *c, uint64_t entry, uint64_t expected, uint64_t slot)
{
    const uint64_t before = c->resumed;
    while (c->rsp <= entry && c->rip != expected && c->rip - (uint64_t)guest_return_here64 >= sizeof guest_return_here64 && (c->rsp <= slot || before != entry)) {
        c->resumed = c->frame = entry;
        call_guest64(c, c->rip);
        c->resumed = before;
    }
}

/* A program with coroutines of its own, as Go's are, puts their stacks where it likes. */
static bool on_own_stack(const Cpu64 *c) { return c->rsp >= M64(c->teb + 16) && c->rsp <= M64(c->teb + 8); }

bool guest_try64(Cpu64 *c, uint64_t address, const uint64_t *arguments, int count, GuestResult64 *result)
{
    const Cpu64 before = *c;
    const Crossing64 own = {.from = &before}, *crossing = guest_crossing64 ? guest_crossing64 : &own;
    guest_crossing64 = NULL;
    uint64_t *registers[] = {&c->rcx, &c->rdx, &c->r8, &c->r9};
    const uint64_t words = (uint64_t)(count > 4 ? count + (count & 1) : 4), back = (uint64_t)guest_return_here64 + words;
    c->rsp = ((c->rsp - words * 8 - 16) & ~15ull);
    M64(c->rsp + words * 8) = (uint64_t)crossing;
    for (int i = 0; i < count; ++i) {
        if (i < 4) *registers[i] = arguments[i], c->x[i] = (Xmm){.q = {arguments[i], 0}};
        else M64(c->rsp + (uint64_t)i * 8) = arguments[i];
    }
    M64(c->rsp -= 8) = back;
    c->frame = 0, c->df = 0;
    LAST_ERROR(c) = GetLastError();
    uint64_t entry = c->rsp;
    call_guest64(c, address);
    while (c->rip != back) {
        guest_resume64(c, entry, back, entry);
        if (c->rip == back || on_own_stack(c)) break;
        /* It went on in a coroutine, whose place says nothing about what has ended. All it needs is in its memory. */
        c->resumed = c->frame = 0;
        call_guest64(c, c->rip);
    }
    if (c->rip != back || c->rsp > before.rsp) return false;
    *result = (GuestResult64){c->rax, c->x[0]};
    SetLastError(LAST_ERROR(c));
    int32_t budget = c->budget;
    *c = before;
    c->budget = budget;
    return true;
}

GuestResult64 guest_callback64(uint64_t address, const uint64_t *arguments, int count)
{
    GuestResult64 result = {0};
    const bool came = guest_turns64 && guest_come_in64();
    if (!guest_try64(guest_cpu64(), address, arguments, count, &result))
        guest_stop64("an exception left the procedure at %s, which Windows had called, for code outside it at %s", place_name(address), place_name(guest_cpu64()->rip));
    if (came) guest_go_out64();
    return result;
}

/* -- Modules and threads ----------------------------------------------------- */

uint64_t bridge_address_in64(const char *library, const char *name); /* bridge64_core.cpp */
static void link_modules(void)
{
    for (size_t i = 0; i < guest_link_count64; ++i) {
        const GuestLink64 *l = &guest_links64[i];
        M64(guest_image[l->module] + l->slot) = guest_image[l->target] + l->rva;
    }
    imports = calloc(guest_import_count64 + 1, sizeof *imports);
    for (size_t i = 0; i < guest_import_count64; ++i) {
        const GuestImport64 *from = &guest_imports64[i];
        char name[160]; /* a function known only by its number is there as LIBRARY#number */
        snprintf(name, sizeof name, "%s%s", from->name[0] == '#' ? from->library : "", from->name);
        uint64_t address = bridge_address_in64(from->library, name);
        KnownCall64 known = {0};
        if (address) bridge_known64(address, &known);
        else if (trace) fprintf(stderr, "not in the bridge: %s %s\n", from->library, from->name);
        if (!address) address = (uint64_t)from, known = (KnownCall64){missing_import, from->name};
        imports[i] = (Import){address, guest_image[from->module] + from->slot, known.call, from->name};
        M64(imports[i].slot) = address;
    }
}

/* A copy of each module's variables per thread. */
static void start_thread_variables(Cpu64 *c)
{
    uint64_t *blocks = calloc(tls_count + 1, sizeof *blocks);
    for (size_t i = 0; i < guest_module_count64; ++i) {
        const uint32_t *tls = guest_modules64[i].tls;
        if (!tls[3]) continue;
        size_t size = ((size_t)tls[1] + tls[2] + 63) & ~(size_t)63;
        void *block = aligned_alloc(64, size ? size : 64);
        memset(block, 0, size);
        memcpy(block, (const void *)(guest_image[i] + tls[0]), tls[1]);
        blocks[tls_index[i]] = (uint64_t)block;
    }
    M64(c->teb + 0x58) = (uint64_t)blocks;
}

void guest_start_cpu64(Cpu64 *c, uint64_t stack, uint64_t stack_size, uint32_t thread)
{
    *c = (Cpu64){.fcw = 0x27f, .mxcsr = 0x1f80, .rsp = stack + stack_size - 0x100, .teb = (uint64_t)calloc(1, TEB_SIZE)};
    M64(c->teb + 0x08) = stack + stack_size;
    M64(c->teb + 0x10) = stack;
    M64(c->teb + 0x30) = c->teb;
    M64(c->teb + 0x40) = GetCurrentProcessId();
    M64(c->teb + 0x48) = thread;
    M64(c->teb + 0x60) = process_block;
    M64(c->teb + 0x1478) = stack; /* the whole reservation */
    start_thread_variables(c);
}

void guest_end_cpu64(Cpu64 *c)
{
    if (!c->teb) return;
    free((void *)M64(c->teb + 0x1780)); /* more TlsAlloc places */
    uint64_t *blocks = (uint64_t *)M64(c->teb + 0x58);
    for (uint32_t i = 0; blocks && i < tls_count; ++i) free((void *)blocks[i]);
    free(blocks);
    free((void *)c->teb);
    c->teb = 0;
}

/* The program itself is module 0, which runs all the time. */
static size_t module_count(void) { return guest_module_count64; }
static const char *module_name(size_t i) { return guest_modules64[i].name; }
static const uint32_t *module_needs(size_t i, uint32_t *count) { return *count = guest_modules64[i].needed_count, guest_modules64[i].needed; }

static size_t remade;
static void remake_variables(Cpu64 *c)
{
    const uint32_t *tls = guest_modules64[remade].tls;
    const uint64_t *blocks = c->teb ? (const uint64_t *)M64(c->teb + 0x58) : NULL;
    if (!blocks) return;
    memcpy((void *)blocks[tls_index[remade]], (const void *)(guest_image[remade] + tls[0]), tls[1]);
    memset((void *)(blocks[tls_index[remade]] + tls[1]), 0, tls[2]);
}
static void module_made_new(size_t i, bool ran_before)
{
    module_data_fresh(&module_data[i], (unsigned char *)guest_image[i]);
    if (!ran_before || !guest_modules64[i].tls[3]) return;
    M32(guest_image[i] + guest_modules64[i].tls[3]) = tls_index[i]; /* it is one of its variables */
    remade = i;
    guest_each_thread64(remake_variables);
}
typedef uint64_t BlockWord;
#define BLOCK_WORD(at) M64(at)
static uint64_t block_room(uint32_t size) { return (uint64_t)calloc(1, size); }
#include "process_block.h"
static void module_listed(size_t i, bool runs)
{
    if (runs) block_list_module(i, guest_modules64[i].name, guest_image[i], guest_image[i] + guest_modules64[i].entry, guest_modules64[i].image_size);
    else block_forget_module(i);
}

static bool module_tells(size_t i, uint32_t reason, uint64_t reserved, bool threads_too)
{
    const GuestModule64 *m = &guest_modules64[i];
    const uint64_t arguments[] = {guest_image[i], reason, reserved};
    bool answer = true;
    for (int part = 0; part < 2; ++part) { /* its TLS callbacks come first, but as the program ends its DllMain */
        if ((part == 0) == (reason != PROCESS_ENDS)) {
            for (const uint32_t *callback = m->callbacks; *callback; ++callback) guest_callback64(guest_image[i] + *callback, arguments, 3);
        } else if (threads_too && i && m->entry) answer = (uint32_t)guest_callback64(guest_image[i] + m->entry, arguments, 3).whole != 0;
    }
    return answer;
}

uint64_t guest_load_module64(size_t i) { return !i || module_load(i, &module_failure, module_name) ? guest_image[i] : 0; }
bool guest_unload_module64(size_t i)
{
    if (i && module_use(i)->state == MODULE_OFF) return false;
    if (i) module_let_go(i);
    return true;
}
void guest_keep_module64(size_t i) { module_use(i)->stays = true; }
bool guest_module_started64(size_t i) { return !i || module_use(i)->state != MODULE_OFF; }
bool guest_disable_thread_calls64(size_t i) { return module_use(i)->no_threads = true; }

void guest_thread_notifications64(bool begins)
{
    if (begins) module_tells(0, THREAD_BEGINS, 0, false);
    modules_hear_of_thread(begins);
    if (!begins) module_tells(0, THREAD_ENDS, 0, false);
}

static void end_process(void)
{
    static bool ending;
    if (ending) return;
    ending = true;
    modules_end();
    module_tells(0, PROCESS_ENDS, 1, false);
}

/* The kit starts every program here; the original's own start-up code takes over. */
int APIENTRY WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    (void)instance, (void)previous, (void)command, (void)show;
    trace = getenv("GUEST_TRACE") != NULL;
    if (guest_module_count64 > GUEST_MODULES) guest_stop64("too many DLLs");
    for (size_t i = 0; i < guest_module_count64; ++i) map_module(i);
    bridge_start64();
    for (size_t i = 0; i < guest_module_count64; ++i) {
        if (guest_modules64[i].tls[3]) M32(guest_image[i] + guest_modules64[i].tls[3]) = tls_index[i] = tls_count++;
    }
    link_modules();
    for (size_t i = 0; i < guest_module_count64; ++i) protect_module(i);
    make_process_block(block_room(PEB_SIZE), guest_image[0], guest_image[0] + guest_modules64[0].entry, guest_modules64[0].image_size, (uint64_t)GetProcessHeap());
    size_t stack_size = (guest_stack_size64 + 0xffff) & ~0xffffull;
    stack_size = stack_size < MIN_STACK ? MIN_STACK : stack_size > MAX_STACK ? MAX_STACK : stack_size;
    char *stack = guest_reserve64(stack_size + STACK_SPARE64);
    if (!stack) guest_stop64("no room for its stack");
    mprotect(stack, STACK_SPARE64, PROT_NONE);
    guest_start_cpu64(guest_cpu64(), (uint64_t)stack + STACK_SPARE64, stack_size, GetCurrentThreadId());
    if (guest_has_mono64() || getenv("KIT_OWN_THREADS")) guest_use_own_threads64(); /* the second is for tests */
    guest_watch_memory64();
    kit_before_exit = end_process;
    kit_program_missing = guest_program_missing;
    atexit(end_process); /* for exit() without ExitProcess */
    module_tells(0, PROCESS_BEGINS, 0, false);
    for (size_t i = 1; i < guest_module_count64; ++i) module_use(i)->stays = guest_modules64[i].startup;
    for (size_t i = 1; i < guest_module_count64; ++i) {
        if (guest_modules64[i].startup && !module_load(i, &module_failure, module_name))
            guest_stop64("%s did not start (its DllMain returned FALSE)", module_failure ? module_failure : guest_modules64[i].name);
    }
    int result = (int)guest_callback64(guest_image[0] + guest_modules64[0].entry, NULL, 0).whole;
    last_words(result);
    end_process();
    return result;
}
