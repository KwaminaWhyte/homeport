// Windows exceptions: a list of handlers that starts in the thread's block, each asked in turn, innermost first.
// Compilers build try and catch on top of this inside the program itself.
#include "bridge.h"

#include <sanitizer/asan_interface.h>
#include <csignal>
#include <cstdio>
#include <dlfcn.h>
#include <fcntl.h>
#define _XOPEN_SOURCE_EXTENDED 1
#include <libunwind.h>
#include <sys/ucontext.h>
#include <unistd.h>

enum { RECORD_SIZE = 80, CONTEXT_SIZE = 716, NOT_CONTINUABLE = 1, UNWINDING = 2, EXIT_UNWIND = 4 };
static const uint32_t LIST_END = 0xffffffffu, CPP_EXCEPTION = 0xe06d7363u;
static uint32_t last_resort; // SetUnhandledExceptionFilter
static std::string left_over; // the last exception that no handler took

static uint32_t room(Cpu *c, uint32_t size)
{
    c->esp = (c->esp - size) & ~15u;
    std::memset(&M8(c->esp), 0, size);
    return c->esp;
}

static uint32_t write_context(Cpu *c, const Cpu &at)
{
    uint32_t p = room(c, CONTEXT_SIZE);
    M32(p) = 0x10007; // CONTEXT_FULL
    const uint32_t general[] = {at.edi, at.esi, at.ebx, at.edx, at.ecx, at.eax, at.ebp, at.eip, 0x1b, 0x202, at.esp, 0x23};
    std::memcpy(&M8(p + 0x9c), general, sizeof general);
    return p;
}

static std::string describe(uint32_t record)
{
    char text[200];
    uint32_t code = M32(record);
    if (code == CPP_EXCEPTION && M32(record + 16) >= 3 && M32(record + 28)) {
        uint32_t types = M32(M32(record + 28) + 12), type = M32(M32(types + 4) + 4);
        std::snprintf(text, sizeof text, "a C++ exception of type %s", pointer<char>(type + 8));
    } else if (code == 0xc0000005u) {
        std::snprintf(text, sizeof text, "it %s memory at 0x%x, which it does not have", M32(record + 20) ? "wrote to" : "read", M32(record + 24));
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
    return 1; // EXCEPTION_EXECUTE_HANDLER: the program's start-up code ends it
}

// Asks each handler. True to carry on where the exception happened; false when a handler took over, and c says where it goes.
static bool dispatch(Cpu *c, uint32_t record, const Cpu &at)
{
    uint32_t context = write_context(c, at), scratch = room(c, 16);
    for (uint32_t frame = M32(TEB); frame != LIST_END; frame = M32(frame)) {
        if (frame < M32(TEB + 8) || frame >= M32(TEB + 4)) guest_stop("its list of exception handlers is broken at 0x%x", frame);
        const uint32_t arguments[] = {record, frame, context, scratch};
        uint32_t answer = 0;
        if (!guest_try(c, M32(frame + 4), arguments, 4, &answer)) return false;
        if (answer == 0) {
            if (M32(record + 4) & NOT_CONTINUABLE) guest_stop("a handler carried on after %s, which does not allow it", describe(record).c_str());
            return true;
        }
    }
    uint32_t pointers = room(c, 16);
    M32(pointers) = record, M32(pointers + 4) = context;
    if (unhandled(pointers) == LIST_END) return true; // EXCEPTION_CONTINUE_EXECUTION
    guest_stop("nothing handled %s", describe(record).c_str());
}

static void bridge_RaiseException(Cpu *c)
{
    const Cpu before = *c;
    uint32_t count = std::min<uint32_t>(argument(&before, 2), 15), from = argument(&before, 3), record = room(c, RECORD_SIZE);
    M32(record) = argument(&before, 0), M32(record + 4) = argument(&before, 1) & NOT_CONTINUABLE, M32(record + 12) = M32(before.esp);
    M32(record + 16) = from ? count : 0;
    for (uint32_t i = 0; from && i < count; ++i) M32(record + 20 + i * 4) = M32(from + i * 4);
    if (!dispatch(c, record, before)) return;
    *c = before;
    finish(c, 0, 4);
}

// Tells every handler inside the target that it is being left, so finally blocks and destructors run.
static void bridge_RtlUnwind(Cpu *c)
{
    const Cpu before = *c;
    uint32_t target = argument(&before, 0), record = argument(&before, 2), value = argument(&before, 3);
    if (!record) {
        record = room(c, RECORD_SIZE);
        M32(record) = 0xc0000027u; // STATUS_UNWIND
    }
    M32(record + 4) |= UNWINDING | (target ? 0 : EXIT_UNWIND);
    uint32_t context = write_context(c, before), scratch = room(c, 16);
    for (uint32_t frame = M32(TEB); frame != LIST_END && frame != target;) {
        const uint32_t arguments[] = {record, frame, context, scratch};
        uint32_t answer = 0;
        if (!guest_try(c, M32(frame + 4), arguments, 4, &answer)) return;
        if (answer == 3) frame = M32(scratch); // it was being unwound already: go on from there
        M32(TEB) = frame = M32(frame);
    }
    *c = before;
    finish(c, value, 4);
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
    guest_stop("it ended itself (reason %u), because nothing handled %s", why, left_over.c_str());
}

void guest_fault(Cpu *c, uint32_t code)
{
    Cpu before = *c;
    uint32_t record = room(c, RECORD_SIZE);
    M32(record) = code;
    if (dispatch(c, record, before)) guest_stop("it carried on after %s, which the converter cannot do", describe(record).c_str());
}

// A bad pointer in converted code. Its registers are lost inside the C function, but handlers only need the stack:
// the C function is made to return as if it had finished, and its caller sees where the exception went.
static void on_bad_memory(int, siginfo_t *info, void *place)
{
    auto &state = static_cast<ucontext_t *>(place)->uc_mcontext;
    auto at = reinterpret_cast<uintptr_t>(info->si_addr) - reinterpret_cast<uintptr_t>(GUEST_MEMORY);
    Dl_info symbol = {};
    bool converted = dladdr(reinterpret_cast<void *>(state->__ss.__pc), &symbol) && symbol.dli_sname && !std::strncmp(symbol.dli_sname, "sub_", 4);
    if (at >> 32) {
        signal(SIGSEGV, SIG_DFL), signal(SIGBUS, SIG_DFL);
        return;
    }
    if (!converted) guest_stop("a Windows call was given a bad pointer, 0x%x (after %s)", static_cast<uint32_t>(at), guest_last_call());
    Cpu *c = guest_cpu();
    const Cpu before = *c;
    uint32_t limit = M32(TEB + 8) + 0x1000, top = std::min(c->esp, M32(TEB)); // below anything the function may keep on the stack
    c->esp = top - std::min<uint32_t>(0x10000, (top - limit) / 2);
    uint32_t record = room(c, RECORD_SIZE);
    M32(record) = 0xc0000005u, M32(record + 16) = 2, M32(record + 20) = state->__es.__esr >> 6 & 1, M32(record + 24) = static_cast<uint32_t>(at);
    if (dispatch(c, record, before)) {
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

// Asks the system instead of touching the memory.
static bool readable(uint32_t address, uint32_t size)
{
    static int ends[2] = {-1, -1};
    if (ends[0] < 0 && pipe(ends)) return true;
    uint64_t last = static_cast<uint64_t>(address) + size;
    for (uint64_t at = address; at < last; at = (at | 0xfff) + 1) {
        char byte;
        if (at >> 32 || write(ends[1], &M8(at), 1) != 1) return false;
        if (read(ends[0], &byte, 1) != 1) return false;
    }
    return true;
}
static void bridge_IsBadReadPtr(Cpu *c) { finish(c, !readable(argument(c, 0), argument(c, 1)), 2); }

BRIDGE_TABLE(guest_bridge_exceptions) {
    OWN(RaiseException), OWN(RtlUnwind), OWN(UnhandledExceptionFilter), OWN(SetUnhandledExceptionFilter), OWN(IsBadReadPtr),
    {"IsBadWritePtr", bridge_IsBadReadPtr}, {"IsBadCodePtr", [](Cpu *c) { finish(c, !readable(argument(c, 0), 1), 1); }}, {nullptr, nullptr},
};
