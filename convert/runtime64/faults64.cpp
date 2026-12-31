// When a 64-bit program touches memory that it may not, or Windows' part of this process runs into the program's own code.
#include "exceptions64.h"
#include "flow64.h"

#include <sanitizer/asan_interface.h>
#include <csignal>
#include <cstdio>
#define _XOPEN_SOURCE_EXTENDED 1
#include <dlfcn.h>
#include <libunwind.h>
#include <sys/mman.h>
#include <sys/ucontext.h>

static bool moved_on(Cpu64 *c, Next next, const Record64 *record, uint64_t place)
{
    if (next == Next::LEFT) return true;
    if (next == Next::CHANGED && c->rip != place) return true;
    if (next == Next::CHANGED) guest_stop64("a handler changed registers and carried on after %s, which the converter cannot do", describe64(record).c_str());
    return false;
}

// An instruction that always raises this, or a division that cannot be done. c has every register as it was.
void guest_fault_at64(Cpu64 *c, uint32_t code, uint64_t place)
{
    Cpu64 at = *c;
    at.rip = place;
    auto *record = room<Record64>(c);
    record->code = code, record->address = place;
    if (!moved_on(c, dispatch64(c, record, at), record, place)) guest_stop64("it carried on after %s, which the converter cannot do", describe64(record).c_str());
}

extern "C" void guest_direct_entry64(); // direct64.cpp
bool guest_shared_data64(mcontext_t state, uint64_t at); // shared_data64.cpp
static const char *caller_name(uint64_t place)
{
    Dl_info symbol = {};
    return dladdr(reinterpret_cast<void *>(place), &symbol) && symbol.dli_sname ? symbol.dli_sname : "?";
}

// -- Bad pointers ---------------------------------------------------------------------------------------------------------

// The converted function that was running: the Mac's own memcpy counts as a part of the one that called it.
static const GuestFunction64 *running(unw_cursor_t *cursor, uint64_t pc, uint64_t *image)
{
    for (int i = 0; i < 4; ++i) {
        if (const GuestFunction64 *f = guest_function_of64(pc, image)) return f;
        Dl_info library = {};
        if (!dladdr(reinterpret_cast<void *>(pc), &library) || !library.dli_fname || std::strncmp(library.dli_fname, "/usr/lib/system/", 16)) return nullptr;
        unw_word_t next = 0;
        if (unw_step(cursor) <= 0 || unw_get_reg(cursor, UNW_REG_IP, &next)) return nullptr;
        pc = next;
    }
    return nullptr;
}

// The program's code is not for this processor: a jump into it goes to the entry that calls it as the program would. False when it was none.
static bool redirected(mcontext_t state, uint64_t at, void (*entry)())
{
    const auto pc = static_cast<uint64_t>(state->__ss.__pc);
    if (pc != at || (guest_module_at64(pc) < 0 && !guest_may_step64(pc))) return false; // the second: a thunk that the program wrote
    state->__ss.__x[16] = pc;
    state->__ss.__pc = reinterpret_cast<uint64_t>(entry);
    return true;
}

// Converted code keeps its registers in C variables, which are lost. c has them as they were when the function last called
// another, or said AT, and then rip says where; or as they were when it began, and rip is 0. That is all that handlers need.
static void on_bad_memory(int, siginfo_t *info, void *place)
{
    auto &state = static_cast<ucontext_t *>(place)->uc_mcontext;
    const auto at = reinterpret_cast<uint64_t>(info->si_addr), pc = static_cast<uint64_t>(state->__ss.__pc);
    if (guest_shared_data64(state, at)) return;
    if (redirected(state, at, guest_direct_entry64)) {
        static std::vector<uint64_t> told;
        if (guest_module_at64(pc) >= 0 && std::find(told.begin(), told.end(), pc) == told.end()) {
            told.push_back(pc);
            std::fprintf(stderr, "converted program: Windows calls its function at 0x%llx directly, from %s (after %s)\n",
                         static_cast<unsigned long long>(pc - guest_base64(static_cast<size_t>(guest_module_at64(pc)))), caller_name(state->__ss.__lr), guest_last_call64());
        }
        return;
    }
    const bool guard = guest_take_guard64(at);
    unw_context_t registers = {};
    std::memcpy(&registers, &state->__ss, 33 * sizeof(uint64_t)); // x0 to x28, fp, lr, sp, pc
    for (int i = 0; i < 32; ++i) std::memcpy(reinterpret_cast<uint64_t *>(&registers) + 34 + i, &state->__ns.__v[i], sizeof(uint64_t));
    unw_cursor_t cursor;
    unw_init_local(&cursor, &registers);
    uint64_t image = 0;
    const GuestFunction64 *function = running(&cursor, pc, &image);
    if (!function && !guest_is_stepping64(pc)) { // the kit itself: what the program protected is no concern of a Windows call
        if (guard || guest_loosen64(at)) return;
        guest_stop64("a Windows call was given a bad pointer, 0x%llx (in %s, after %s)", static_cast<unsigned long long>(at), caller_name(pc), guest_last_call64());
    }
    Cpu64 *c = guest_cpu64();
    const Cpu64 before = *c;
    Cpu64 shown = before;
    if (!shown.rip) shown.rip = image + function->rva;
    const uint64_t floor = M64(c->teb + 0x10), spare = STACK_SPARE64 / 2;
    const bool overflow = at < floor && floor - at <= STACK_SPARE64;
    if (overflow) { // the handlers run in the space kept below the stack
        mprotect(reinterpret_cast<void *>(floor - spare), spare, PROT_READ | PROT_WRITE);
        M64(c->teb + 0x10) = floor - spare;
        c->rsp = floor;
    } else { // below anything that the function may keep on the stack
        const uint64_t limit = floor + 0x1000;
        if (c->rsp > limit) c->rsp -= std::min<uint64_t>(0x10000, (c->rsp - limit) / 2);
    }
    auto *record = room<Record64>(c);
    record->code = guard ? GUARD_PAGE : overflow ? STACK_OVERFLOW : BAD_ACCESS, record->address = shown.rip;
    record->count = 2, record->info[0] = state->__es.__esr >> 6 & 1, record->info[1] = at;
    const bool left = moved_on(c, dispatch64(c, record, shown), record, shown.rip);
    if (overflow) {
        if (!left) guest_stop64("it carried on after %s", describe64(record).c_str());
        M64(c->teb + 0x10) = floor;
        mprotect(reinterpret_cast<void *>(floor - spare), spare, PROT_NONE);
    }
    if (!left) { // the handler made the memory good, so the same instruction runs again
        *c = before;
        return;
    }
    // The C function is made to return as if it had finished, and its caller sees where the exception went.
    if (unw_step(&cursor) <= 0) guest_stop64("%s, and its function cannot be left", describe64(record).c_str());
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

void guest_watch_memory64(void)
{
    struct sigaction action = {};
    action.sa_sigaction = on_bad_memory;
    action.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &action, nullptr);
    sigaction(SIGBUS, &action, nullptr);
}

// -- Beside Mono ----------------------------------------------------------------------------------------------------------

// Mono takes these signals for itself and writes a report of a crash before it passes one on. But managed code calls functions of
// converted DLLs through pointers that the program gave it, as Burst's are. Those are looked at first; the rest goes to Mono as before.
extern "C" void guest_managed_entry64(); // direct64.cpp
static struct sigaction of_mono[NSIG];
static void on_managed_jump(int number, siginfo_t *info, void *place)
{
    if (redirected(static_cast<ucontext_t *>(place)->uc_mcontext, reinterpret_cast<uint64_t>(info->si_addr), guest_managed_entry64)) return;
    const struct sigaction &before = of_mono[number];
    if (before.sa_flags & SA_SIGINFO) before.sa_sigaction(number, info, place);
    else if (before.sa_handler != SIG_DFL && before.sa_handler != SIG_IGN) before.sa_handler(number);
    else signal(number, SIG_DFL); // the instruction runs again and ends the program
}

void guest_watch_managed64() // once Mono has its own handlers
{
    for (const int number : {SIGSEGV, SIGBUS}) {
        struct sigaction action = {};
        if (sigaction(number, nullptr, &action) || ((action.sa_flags & SA_SIGINFO) && action.sa_sigaction == on_managed_jump)) continue;
        of_mono[number] = action;
        action.sa_sigaction = on_managed_jump, action.sa_flags |= SA_SIGINFO;
        sigaction(number, &action, nullptr);
    }
}
