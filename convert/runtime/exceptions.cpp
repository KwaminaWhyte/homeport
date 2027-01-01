// Windows exceptions: a list of handlers that starts in the thread's block, each asked in turn, innermost first.
// Compilers build try and catch on top of this inside the program itself.
#include "bridge.h"
#include "guest_files.h"
#include "threads.h"

#include <sanitizer/asan_interface.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#define _XOPEN_SOURCE_EXTENDED 1
#include <libunwind.h>
#include <sys/ucontext.h>
#include <vector>

enum { RECORD_SIZE = 80, CONTEXT_SIZE = 716, NOT_CONTINUABLE = 1, UNWINDING = 2, EXIT_UNWIND = 4 };
static const uint32_t LIST_END = 0xffffffffu, CPP_EXCEPTION = 0xe06d7363u, BAD_ACCESS = 0xc0000005u, GUARD_PAGE = 0x80000001u,
                      STACK_OVERFLOW = 0xc00000fdu, CANNOT_CONTINUE = 0xc0000025u;
static uint32_t last_resort; // SetUnhandledExceptionFilter
static std::string left_over; // the last exception that no handler took

static uint32_t room(Cpu *c, uint32_t size)
{
    c->esp = (c->esp - size) & ~15u;
    std::memset(&M8(c->esp), 0, size);
    return c->esp;
}

// The CONTEXT structure. Handlers may change it and carry on, so it holds all of the registers the program has.
enum { CONTEXT_ALL = 0x1003f, FLOATS = 0x1c, SEGMENTS = 0x8c, GENERAL = 0x9c, EXTENDED = 0xcc };
static uint32_t write_context(Cpu *c, const Cpu &at)
{
    uint32_t p = room(c, CONTEXT_SIZE), parity = !(__builtin_popcount(at.pr & 0xff) & 1);
    uint32_t flags = at.cf | 2 | parity << 2 | at.zf << 6 | at.sf << 7 | 0x200 | at.df << 10 | at.of << 11 | at.kept_flags;
    M32(p) = CONTEXT_ALL;
    fpu_store_env(&at, p + FLOATS);
    M32(p + FLOATS + 8) = 0xffff0000u; // every number counts as in use
    for (uint32_t i = 0; i < 8; ++i) fpu_store80(p + FLOATS + 28 + i * 10, at.st[(at.top + i) & 7]);
    const uint32_t segments[] = {0, 0x3b, 0x23, 0x23};
    std::memcpy(&M8(p + SEGMENTS), segments, sizeof segments);
    const uint32_t general[] = {at.edi, at.esi, at.ebx, at.edx, at.ecx, at.eax, at.ebp, at.eip, 0x1b, flags, at.esp, 0x23};
    std::memcpy(&M8(p + GENERAL), general, sizeof general);
    M16(p + EXTENDED) = static_cast<uint16_t>(at.fcw), M16(p + EXTENDED + 2) = M16(p + FLOATS + 4), M8(p + EXTENDED + 4) = 0xff;
    M32(p + EXTENDED + 24) = at.mxcsr, M32(p + EXTENDED + 28) = 0xffff;
    for (uint32_t i = 0; i < 8; ++i) std::memcpy(&M8(p + EXTENDED + 32 + i * 16), &M8(p + FLOATS + 28 + i * 10), 10);
    std::memcpy(&M8(p + EXTENDED + 160), at.x, sizeof at.x);
    return p;
}
static void read_context(Cpu *c, uint32_t p)
{
    fpu_load_env(c, p + FLOATS);
    for (uint32_t i = 0; i < 8; ++i) c->st[(c->top + i) & 7] = fpu_load80(p + FLOATS + 28 + i * 10);
    uint32_t general[12];
    std::memcpy(general, &M8(p + GENERAL), sizeof general);
    c->edi = general[0], c->esi = general[1], c->ebx = general[2], c->edx = general[3], c->ecx = general[4], c->eax = general[5];
    c->ebp = general[6], c->eip = general[7], c->esp = general[10];
    uint32_t flags = general[9];
    c->cf = flags & 1, c->pr = !(flags >> 2 & 1), c->zf = flags >> 6 & 1, c->sf = flags >> 7 & 1, c->df = flags >> 10 & 1, c->of = flags >> 11 & 1, c->kept_flags = flags & 0x240000;
    c->mxcsr = M32(p + EXTENDED + 24);
    std::memcpy(c->x, &M8(p + EXTENDED + 160), sizeof c->x);
}

static std::string describe(uint32_t record)
{
    char text[200];
    uint32_t code = M32(record);
    if (code == CPP_EXCEPTION && M32(record + 16) >= 3 && M32(record + 28)) {
        uint32_t types = M32(M32(record + 28) + 12), type = M32(M32(types + 4) + 4);
        std::snprintf(text, sizeof text, "a C++ exception of type %s", pointer<char>(type + 8));
    } else if (code == STACK_OVERFLOW) {
        std::snprintf(text, sizeof text, "it used up its stack");
    } else if (code == GUARD_PAGE) {
        std::snprintf(text, sizeof text, "it touched a guard page at 0x%x", M32(record + 24));
    } else if (code == BAD_ACCESS) {
        std::snprintf(text, sizeof text, "it %s memory at 0x%x, which it does not have (code at 0x%x)", M32(record + 20) ? "wrote to" : "read", M32(record + 24), M32(record + 12));
    } else {
        std::snprintf(text, sizeof text, "exception 0x%x", code);
    }
    return text;
}

static uint32_t unhandled(uint32_t pointers)
{
    left_over = describe(M32(pointers));
    if (last_resort) {
        const uint32_t arguments[] = {pointers};
        uint32_t answer = guest_callback(last_resort, arguments, 1);
        if (answer) return answer;
    }
    std::fprintf(stderr, "converted program: nothing handled %s\n", describe(M32(pointers)).c_str());
    guest_stopped_at(M32(M32(pointers) + 12));
    return 1; // EXCEPTION_EXECUTE_HANDLER: the program's start-up code ends it
}

// AddVectoredExceptionHandler's: asked before the ones on the stack. Those of the second list hear when the program carries on.
struct Vectored { uint32_t number, handler; };
static std::vector<Vectored> vectored[2];

// False when a handler left for elsewhere. Handlers may add and remove others, so this goes through a copy.
static bool ask_vectored(Cpu *c, int list, uint32_t pointers, bool *carry_on)
{
    *carry_on = false;
    const std::vector<Vectored> all = vectored[list];
    for (const Vectored &v : all) {
        const uint32_t arguments[] = {pointers};
        uint32_t answer = 0;
        if (!guest_try(c, v.handler, arguments, 1, &answer)) return false;
        if (answer == LIST_END) return *carry_on = true; // EXCEPTION_CONTINUE_EXECUTION
    }
    return true;
}

// GUEST_TRACE=1: what was raised, with the registers and the top of the stack, to find where a wrong pointer came from. The place is that of
// the block of code, and a register may be one that the block has changed since.
static void tell_where(const std::string &what, const Cpu &at)
{
    const Cpu *const c = &at;
    std::fprintf(stderr, "raised: %s\n  eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x eip %08x\n  stack", what.c_str(),
                 at.eax, at.ebx, at.ecx, at.edx, at.esi, at.edi, at.ebp, at.esp, at.eip);
    if (at.esp >= M32(TEB + 8) && !(at.esp & 3))
        for (uint32_t p = at.esp; p < at.esp + 96 && p < M32(TEB + 4); p += 4) std::fprintf(stderr, " %08x", M32(p));
    std::fputc('\n', stderr);
}

// What to do after the handlers were asked. LEFT: one took over, and c says where it goes. CHANGED: carry on with the
// registers now in c, which a handler set. SAME: carry on as if nothing happened.
enum class Next { LEFT, CHANGED, SAME };
static Next dispatch(Cpu *c, uint32_t record, const Cpu &at)
{
    uint32_t context = write_context(c, at), scratch = room(c, 16), pointers = room(c, 16);
    uint8_t before[CONTEXT_SIZE];
    std::memcpy(before, &M8(context), CONTEXT_SIZE);
    M32(pointers) = record, M32(pointers + 4) = context;
    static const bool trace = std::getenv("GUEST_TRACE") != nullptr;
    if (trace) tell_where(describe(record), at);
    bool carry_on = false, ignored;
    if (!ask_vectored(c, 0, pointers, &carry_on)) return Next::LEFT;
    for (uint32_t frame = M32(TEB); !carry_on && frame != LIST_END; frame = M32(frame)) {
        if (frame < M32(TEB + 8) || frame >= M32(TEB + 4)) guest_stop("its list of exception handlers is broken at 0x%x", frame);
        const uint32_t arguments[] = {record, frame, context, scratch};
        uint32_t answer = 0;
        if (!guest_try(c, M32(frame + 4), arguments, 4, &answer)) return Next::LEFT;
        carry_on = answer == 0;
    }
    if (!carry_on && unhandled(pointers) != LIST_END) kit_process_says_code(M32(record)), guest_stop("nothing handled %s", describe(record).c_str());
    if (M32(record + 4) & NOT_CONTINUABLE) {
        if (M32(record) == CANNOT_CONTINUE) guest_stop("a handler carried on after %s, which does not allow it", describe(M32(record + 8)).c_str());
        uint32_t second = room(c, RECORD_SIZE);
        M32(second) = CANNOT_CONTINUE, M32(second + 4) = NOT_CONTINUABLE, M32(second + 8) = record, M32(second + 12) = M32(record + 12);
        return dispatch(c, second, at);
    }
    if (!ask_vectored(c, 1, pointers, &ignored)) return Next::LEFT;
    if (!std::memcmp(before, &M8(context), CONTEXT_SIZE)) return Next::SAME;
    read_context(c, context);
    return Next::CHANGED;
}

// Ends a Windows call that raises one. When a handler lets the program carry on, the call takes its arguments off the stack.
void guest_raise(Cpu *c, uint32_t code, uint32_t flags, const guest_u32 *information, uint32_t count, size_t arguments)
{
    const Cpu before = *c;
    const uint32_t record = room(c, RECORD_SIZE);
    M32(record) = code, M32(record + 4) = flags & NOT_CONTINUABLE, M32(record + 12) = M32(before.esp);
    M32(record + 16) = count = information ? std::min<uint32_t>(count, 15) : 0;
    for (uint32_t i = 0; i < count; ++i) M32(record + 20 + i * 4) = information[i];
    Next next = dispatch(c, record, before);
    if (next == Next::LEFT) return;
    if (next == Next::CHANGED) {
        if (c->eip == before.eip && c->esp == before.esp) c->esp += 4 + 4 * static_cast<uint32_t>(arguments); // it returns as usual, with other registers
        return;
    }
    *c = before;
    finish(c, 0, arguments);
}
static void bridge_RaiseException(Cpu *c)
{
    if (const uint32_t info = argument(c, 3); argument(c, 0) == NAMES_A_THREAD && argument(c, 2) >= 3 && info && M32(info) == 0x1000 && M32(info + 4))
        thread_named(M32(info + 8), pointer<char>(M32(info + 4)));
    guest_raise(c, argument(c, 0), argument(c, 1), argument(c, 3) ? &M32(argument(c, 3)) : nullptr, argument(c, 2), 4);
}

// Tells every handler inside the target that it is being left, so finally blocks and destructors run. False when one of them
// left for elsewhere. Otherwise c is as before.
bool guest_unwind(Cpu *c, uint32_t target, uint32_t record)
{
    const Cpu before = *c;
    if (!record) {
        record = room(c, RECORD_SIZE);
        M32(record) = 0xc0000027u; // STATUS_UNWIND
    }
    M32(record + 4) |= UNWINDING | (target ? 0 : EXIT_UNWIND);
    uint32_t context = write_context(c, before), scratch = room(c, 16);
    for (uint32_t frame = M32(TEB); frame != LIST_END && frame != target;) {
        const uint32_t arguments[] = {record, frame, context, scratch};
        uint32_t answer = 0;
        if (!guest_try(c, M32(frame + 4), arguments, 4, &answer)) return false;
        if (answer == 3) frame = M32(scratch); // it was being unwound already: go on from there
        M32(TEB) = frame = M32(frame);
    }
    *c = before;
    return true;
}
static void bridge_RtlUnwind(Cpu *c)
{
    const uint32_t value = argument(c, 3);
    if (guest_unwind(c, argument(c, 0), argument(c, 2))) finish(c, value, 4);
}

static void bridge_UnhandledExceptionFilter(Cpu *c) { finish(c, unhandled(argument(c, 0)), 1); }
static void bridge_SetUnhandledExceptionFilter(Cpu *c)
{
    uint32_t old = last_resort;
    last_resort = argument(c, 0);
    finish(c, old, 1);
}

void guest_end(uint32_t why)
{
    if (left_over.empty()) guest_stop("it ended itself (reason %u)", why);
    kit_process_says_code(0xc0000409); // STATUS_STACK_BUFFER_OVERRUN, whatever the reason
    guest_stop("it ended itself (reason %u), because nothing handled %s", why, left_over.c_str());
}

// The program's own function that a place in the converted code belongs to, or 0 when it is not converted code.
static uint32_t function_at(uint64_t place)
{
    Dl_info symbol = {};
    if (!dladdr(reinterpret_cast<void *>(place), &symbol) || !symbol.dli_sname || std::strncmp(symbol.dli_sname, "sub_", 4)) return 0;
    return guest_copy_place(static_cast<uint32_t>(std::strtoul(symbol.dli_sname + 4, nullptr, 16)));
}

// Handlers get the start of the function as the place of a fault: which of its instructions it was is not known.
static bool moved_on(Cpu *c, Next next, uint32_t record, uint32_t place)
{
    if (next == Next::LEFT) return true;
    if (next == Next::CHANGED && c->eip != place) return true;
    if (next == Next::CHANGED) guest_stop("a handler changed registers and carried on after %s, which the converter cannot do", describe(record).c_str());
    return false;
}

void guest_fault(Cpu *c, uint32_t code) { guest_fault_at(c, code, function_at(reinterpret_cast<uint64_t>(__builtin_return_address(0)))); }
void guest_fault_at(Cpu *c, uint32_t code, uint32_t place)
{
    Cpu before = *c;
    before.eip = place;
    uint32_t record = room(c, RECORD_SIZE);
    M32(record) = code, M32(record + 12) = before.eip;
    if (!moved_on(c, dispatch(c, record, before), record, before.eip))
        guest_stop("it carried on after %s, which the converter cannot do", describe(record).c_str());
}

// A bad pointer in converted code. Its registers are lost inside the C function, but handlers only need the stack:
// the C function is made to return as if it had finished, and its caller sees where the exception went.
static void on_bad_memory(int, siginfo_t *info, void *place)
{
    auto &state = static_cast<ucontext_t *>(place)->uc_mcontext;
    auto whole = reinterpret_cast<uintptr_t>(info->si_addr) - reinterpret_cast<uintptr_t>(GUEST_MEMORY);
    if (whole >> 32) {
        signal(SIGSEGV, SIG_DFL), signal(SIGBUS, SIG_DFL);
        return;
    }
    auto at = static_cast<uint32_t>(whole);
    uint32_t function = guest_is_stepping(state->__ss.__pc) ? guest_cpu()->eip : function_at(state->__ss.__pc);
    bool guard = guest_take_guard(at);
    if (!function) { // the kit itself: what the program protected is no concern of a Windows call
        if (guard || guest_loosen(at)) return;
        guest_stop("a Windows call was given a bad pointer, 0x%x (after %s)", at, guest_last_call());
    }
    Cpu *c = guest_cpu();
    const Cpu before = *c;
    Cpu shown = before;
    shown.eip = function;
    const uint32_t floor = M32(TEB + 8), spare = STACK_SPARE / 2;
    bool overflow = at < floor && floor - at <= STACK_SPARE;
    if (overflow) { // the handlers run in the space kept below the stack
        guest_commit(floor - spare, spare);
        M32(TEB + 8) = floor - spare;
        c->esp = floor;
    } else {
        uint32_t limit = floor + 0x1000, top = std::min(c->esp, M32(TEB)); // below anything the function may keep on the stack
        c->esp = top - (top > limit ? std::min<uint32_t>(0x10000, (top - limit) / 2) : 0);
    }
    uint32_t record = room(c, RECORD_SIZE);
    M32(record) = guard ? GUARD_PAGE : overflow ? STACK_OVERFLOW : BAD_ACCESS, M32(record + 12) = function;
    M32(record + 16) = 2, M32(record + 20) = state->__es.__esr >> 6 & 1, M32(record + 24) = at;
    bool left = moved_on(c, dispatch(c, record, shown), record, function);
    if (overflow) {
        if (!left) guest_stop("it carried on after %s", describe(record).c_str());
        M32(TEB + 8) = floor;
        guest_decommit(floor - spare, spare);
    }
    if (!left) { // the handler made the memory good, so the same instruction runs again
        *c = before;
        return;
    }
    unw_context_t registers = {};
    std::memcpy(&registers, &state->__ss, 33 * sizeof(uint64_t)); // x0 to x28, fp, lr, sp, pc
    for (int i = 0; i < 32; ++i) std::memcpy(reinterpret_cast<uint64_t *>(&registers) + 34 + i, &state->__ns.__v[i], sizeof(uint64_t));
    unw_cursor_t cursor;
    unw_init_local(&cursor, &registers);
    if (unw_step(&cursor) <= 0) guest_stop("%s, and its function cannot be left", describe(record).c_str());
    // Not unw_resume: it can count down from an uninitialised number of frames first, for seconds.
    auto value = [&](int which) {
        unw_word_t word = 0;
        unw_get_reg(&cursor, which, &word);
        return word;
    };
    for (int i = 19; i <= 28; ++i) state->__ss.__x[i] = value(UNW_ARM64_X0 + i);
    for (int i = 8; i <= 15; ++i) {
        unw_fpreg_t number = 0;
        unw_get_fpreg(&cursor, UNW_ARM64_D0 + i, &number);
        std::memcpy(&state->__ns.__v[i], &number, sizeof number);
    }
    ASAN_UNPOISON_MEMORY_REGION(reinterpret_cast<void *>(state->__ss.__sp), value(UNW_REG_SP) - state->__ss.__sp);
    state->__ss.__fp = value(UNW_ARM64_FP);
    state->__ss.__sp = value(UNW_REG_SP);
    state->__ss.__pc = value(UNW_REG_IP);
}

void guest_watch_memory()
{
    struct sigaction action = {};
    action.sa_sigaction = on_bad_memory;
    action.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &action, nullptr);
    sigaction(SIGBUS, &action, nullptr);
}

template <int List> static void add_vectored(Cpu *c)
{
    Vectored v = {guest_alloc(16), argument(c, 1)};
    auto &list = vectored[List];
    list.insert(argument(c, 0) ? list.begin() : list.end(), v);
    finish(c, v.number, 2);
}
template <int List> static void remove_vectored(Cpu *c)
{
    auto &list = vectored[List];
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].number != argument(c, 0)) continue;
        guest_free(list[i].number);
        list.erase(list.begin() + static_cast<ptrdiff_t>(i));
        return finish(c, 1, 1);
    }
    finish(c, 0, 1);
}

BRIDGE_TABLE(guest_bridge_exceptions) {
    OWN(RaiseException), OWN(RtlUnwind), OWN(UnhandledExceptionFilter), OWN(SetUnhandledExceptionFilter),
    {"AddVectoredExceptionHandler", add_vectored<0>}, {"RemoveVectoredExceptionHandler", remove_vectored<0>},
    {"AddVectoredContinueHandler", add_vectored<1>}, {"RemoveVectoredContinueHandler", remove_vectored<1>}, {nullptr, nullptr},
};
