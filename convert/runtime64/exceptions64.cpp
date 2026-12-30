// Windows exceptions in 64-bit programs. Nothing on the stack announces a handler: each function's entry in .pdata tells how to
// leave it, and who to ask about exceptions. So this walks from caller to caller through the program's own tables, first to find
// who takes the exception, then to leave the functions below. The layouts are those of Microsoft's x64 exception handling documentation.
#include "exceptions64.h"
#include "guest_files.h"
#include "flow64.h"
#include "threads64.h"

#include <cstdio>
#include <cstdlib>

static uint64_t last_resort; // SetUnhandledExceptionFilter
static std::string left_over; // the last exception that no handler took

uint64_t room64(Cpu64 *c, uint64_t size)
{
    c->rsp = (c->rsp - size) & ~15ull;
    std::memset(reinterpret_cast<void *>(c->rsp), 0, size);
    return c->rsp;
}

void write_context64(Context64 *out, const Cpu64 &at)
{
    static const uint16_t segments[] = {0x33, 0x2b, 0x2b, 0x53, 0x2b, 0x2b};
    const uint32_t parity = !(__builtin_popcount(at.pr & 0xff) & 1);
    std::memset(out, 0, sizeof *out);
    out->flags = 0x10001f, out->mxcsr = at.mxcsr;
    std::memcpy(out->segments, segments, sizeof segments);
    out->eflags = at.cf | 2 | parity << 2 | at.zf << 6 | at.sf << 7 | 0x200 | at.df << 10 | at.of << 11 | at.kept_flags;
    std::memcpy(out->r, &at.rax, sizeof out->r);
    out->rip = at.rip;
    guest_fxsave64(&at, number(out->floats), 1);
}
void read_context64(Cpu64 *c, const Context64 *from)
{
    guest_fxrstor64(c, number(from->floats));
    c->mxcsr = from->mxcsr;
    std::memcpy(&c->rax, from->r, sizeof from->r);
    c->rip = from->rip;
    const uint32_t flags = from->eflags;
    c->cf = flags & 1, c->pr = !(flags >> 2 & 1), c->zf = flags >> 6 & 1, c->sf = flags >> 7 & 1, c->df = flags >> 10 & 1, c->of = flags >> 11 & 1, c->kept_flags = flags & 0x240000;
}

// -- The tables of the program --------------------------------------------------------

struct Entry { uint32_t begin, end, unwind; }; // of .pdata
enum : uint32_t { HANDLES = 1, CLEANS_UP = 2, CHAINED = 4 };

static const Entry *entry_of(uint64_t pc, uint64_t *image)
{
    int module = guest_module_at64(pc);
    if (module < 0) return nullptr;
    const uint64_t base = *image = guest_base64(static_cast<size_t>(module)), header = base + M32(base + 0x3c) + 24;
    const uint32_t at = M32(header + 112 + 3 * 8), count = M32(header + 112 + 3 * 8 + 4) / static_cast<uint32_t>(sizeof(Entry));
    const auto *all = at_place<Entry>(base + at), *found = std::upper_bound(all, all + count, static_cast<uint32_t>(pc - base),
        [](uint32_t rva, const Entry &e) { return rva < e.begin; });
    if (!at || found == all || pc - base >= found[-1].end) return nullptr;
    --found;
    return found->unwind & 1 ? at_place<Entry>(base + (found->unwind & ~1u)) : found;
}
static const Entry *continued(uint64_t image, const Entry *e) // the entry that this one is a part of
{
    const uint64_t info = image + e->unwind;
    return M8(info) >> 3 & CHAINED ? at_place<Entry>(info + 4 + 2ull * ((M8(info + 2) + 1u) & ~1u)) : nullptr;
}
uint64_t primary_entry64(uint64_t image, uint64_t entry)
{
    const auto *e = at_place<const Entry>(entry);
    while (const Entry *next = continued(image, e)) e = next;
    return image + e->begin;
}

// Undoes what a function's first instructions did, as its unwind codes say. *c becomes the caller's state. Returns the function
// to ask about exceptions when it wants to hear of this `kind`, or 0.
static uint64_t leave(uint64_t image, uint64_t pc, const Entry *e, Context64 *c, uint64_t *data, uint64_t *frame, uint32_t kind)
{
    const uint64_t first = image + e->unwind;
    const uint32_t offset = static_cast<uint32_t>(pc - image) - e->begin;
    const uint8_t pointer = M8(first + 3) & 15;
    uint64_t base = c->r[RSP], handler = 0;
    bool set = pointer && offset >= M8(first + 1);
    for (uint32_t i = 0; pointer && !set && i < M8(first + 2); ++i) set = (M8(first + 5 + 2 * i) & 15) == 3 && offset >= M8(first + 4 + 2 * i);
    if (set) base = c->r[pointer] - (M8(first + 3) >> 4) * 16u;
    *frame = base;
    bool interrupted = false;
    for (const Entry *part = e; part; part = continued(image, part)) {
        const uint64_t info = image + part->unwind, codes = info + 4;
        const uint32_t flags = M8(info) >> 3, count = M8(info + 2);
        const bool whole = part != e || offset >= M8(info + 1);
        for (uint32_t i = 0; i < count;) {
            const uint32_t op = M8(codes + 2 * i + 1) & 15, value = M8(codes + 2 * i + 1) >> 4;
            const bool done = whole || offset >= M8(codes + 2 * i); // it had come this far
            const uint32_t next = i + 1 < count ? M16(codes + 2 * i + 2) : 0, wide = i + 2 < count ? M32(codes + 2 * i + 2) : 0;
            uint64_t &sp = c->r[RSP];
            switch (op) {
            case 0: if (done) c->r[value] = M64(sp), sp += 8; ++i; break;
            case 1: if (done) sp += value ? wide : next * 8ull; i += value ? 3 : 2; break;
            case 2: if (done) sp += value * 8 + 8; ++i; break;
            case 3: if (done) sp = c->r[M8(info + 3) & 15] - (M8(info + 3) >> 4) * 16u; ++i; break;
            case 4: if (done) c->r[value] = M64(base + next * 8ull); i += 2; break;
            case 5: if (done) c->r[value] = M64(base + wide); i += 3; break;
            case 6: i += 2; break; // describes how it ends
            case 7: i += 3; break;
            case 8: if (done) c->x(static_cast<int>(value)) = MX(base + next * 16ull); i += 2; break;
            case 9: if (done) c->x(static_cast<int>(value)) = MX(base + wide); i += 3; break;
            case 10: if (done) sp += value * 8, c->rip = M64(sp), sp = M64(sp + 24), interrupted = true; ++i; break;
            default: guest_stop64("the unwind codes at 0x%x are of an unknown kind", part->unwind);
            }
        }
        if (flags & kind && !(flags & CHAINED) && whole) {
            const uint64_t after = codes + 2ull * ((count + 1) & ~1u);
            handler = image + M32(after), *data = after + 4;
        }
    }
    if (!interrupted) c->rip = M64(c->r[RSP]), c->r[RSP] += 8;
    return handler;
}

// Goes from caller to caller.
struct Walk {
    Context64 now, before; // of the caller that comes next, and of the frame that step() found
    uint64_t image = 0, frame = 0, handler = 0, data = 0;
    const Entry *entry = nullptr;
    uint32_t scope = 0;

    explicit Walk(const Cpu64 &from, bool exact) { start(from, exact); }
    void start(const Cpu64 &from, bool exact)
    {
        write_context64(&now, from);
        if (!exact) now.rip = M64(now.r[RSP]), now.r[RSP] += 8;
    }
    bool step(uint32_t kind) // false at the end of the stack
    {
        const uint64_t block = guest_cpu64()->teb;
        for (scope = 0;;) {
            const uint64_t sp = now.r[RSP], back = now.rip - number(guest_return_here64);
            if (sp < M64(block + 0x10) || sp >= M64(block + 8) || sp & 7) return false;
            if (back < sizeof guest_return_here64) { // Windows called the program here
                const auto *crossing = at_place<const Crossing64>(M64(sp + back * 8));
                if (kind == CLEANS_UP && crossing->unwinding) { // a handler that was cleaning up is left itself: go on after it
                    const auto *d = at_place<Dispatcher64>(crossing->unwinding);
                    now = *at_place<Context64>(d->context), scope = d->scope;
                } else start(*crossing->from, crossing->exact);
                continue;
            }
            const bool written = guest_module_at64(now.rip) < 0; // code that the program wrote while it ran, which has no tables
            if (written && !guest_may_step64(now.rip)) return false;
            before = now;
            entry = written ? nullptr : entry_of(now.rip, &image);
            handler = 0;
            if (entry) handler = leave(image, before.rip, entry, &now, &data, &frame, kind);
            else frame = sp, now.rip = M64(sp), now.r[RSP] = sp + 8; // a function without a stack of its own
            return true;
        }
    }
};

// -- Asking the handlers ---------------------------------------------------------------

std::string describe64(const Record64 *r)
{
    char text[300];
    if (r->code == CPP_EXCEPTION && r->count >= 4 && r->info[2]) {
        const uint64_t image = r->info[3], types = image + M32(r->info[2] + 12), type = image + M32(image + M32(types + 4) + 4);
        std::snprintf(text, sizeof text, "a C++ exception of type %s", at_place<char>(type + 16));
    } else if (r->code == STACK_OVERFLOW) std::snprintf(text, sizeof text, "it used up its stack");
    else if (r->code == GUARD_PAGE) std::snprintf(text, sizeof text, "it touched a guard page at 0x%llx", static_cast<unsigned long long>(r->info[1]));
    else if (r->code == BAD_ACCESS)
        std::snprintf(text, sizeof text, "it %s memory at 0x%llx, which it does not have", r->info[0] ? "wrote to" : "read", static_cast<unsigned long long>(r->info[1]));
    else std::snprintf(text, sizeof text, "exception 0x%x", r->code);
    int module = guest_module_at64(r->address);
    if (module >= 0) {
        std::string where = text;
        std::snprintf(text, sizeof text, "%s (near 0x%llx%s%s)", where.c_str(), static_cast<unsigned long long>(r->address - guest_base64(static_cast<size_t>(module))),
                      module ? " in " : "", module ? guest_modules64[module].name : "");
    }
    return text;
}

struct Pointers { Record64 *record; Context64 *context; };
GUEST_NORETURN void guest_end64(uint32_t why)
{
    if (left_over.empty()) guest_stop64("it ended itself (reason %u)", why);
    kit_process_says_code(0xc0000409); // STATUS_STACK_BUFFER_OVERRUN, whatever the reason
    guest_stop64("it ended itself (reason %u), because nothing handled this: %s", why, left_over.c_str());
}
static LONG unhandled(Pointers *pointers)
{
    left_over = describe64(pointers->record);
    if (last_resort) {
        const uint64_t arguments[] = {number(pointers)};
        auto answer = static_cast<LONG>(guest_callback64(last_resort, arguments, 1).whole);
        if (answer) return answer;
    }
    std::fprintf(stderr, "converted program: nothing handled this: %s\n", left_over.c_str());
    guest_stopped_at64(pointers->record->address);
    return 1; // EXCEPTION_EXECUTE_HANDLER: the program's start-up code ends it
}

// AddVectoredExceptionHandler's: asked before the ones on the stack. Those of the second list hear when the program carries on.
static std::vector<uint64_t *> vectored[2];
static bool ask_vectored(Cpu64 *c, int list, Pointers *pointers, bool *carry_on) // false when one left for elsewhere
{
    *carry_on = false;
    const auto all = vectored[list]; // they may add and remove others
    for (const uint64_t *handler : all) {
        const uint64_t arguments[] = {number(pointers)};
        GuestResult64 answer;
        if (!guest_try64(c, *handler, arguments, 1, &answer)) return false;
        if (static_cast<LONG>(answer.whole) == -1) return *carry_on = true; // EXCEPTION_CONTINUE_EXECUTION
    }
    return true;
}

Next dispatch64(Cpu64 *c, Record64 *record, const Cpu64 &at)
{
    auto *context = room<Context64>(c);
    auto *d = room<Dispatcher64>(c);
    auto *pointers = room<Pointers>(c);
    write_context64(context, at);
    const Context64 before = *context;
    *pointers = {record, context};
    const Crossing64 crossing = {&at, true, 0};
    bool carry_on = false, ignored;
    guest_crossing64 = &crossing;
    if (!ask_vectored(c, 0, pointers, &carry_on)) return Next::LEFT;
    for (Walk walk(at, true); !carry_on && walk.step(HANDLES);) {
        if (!walk.handler) continue;
        *d = {walk.before.rip, walk.image, number(walk.entry), walk.frame, 0, number(context), walk.handler, walk.data, 0, walk.scope, 0};
        const uint64_t arguments[] = {number(record), walk.frame, number(context), number(d)};
        GuestResult64 answer;
        guest_crossing64 = &crossing;
        if (!guest_try64(c, walk.handler, arguments, 4, &answer)) return Next::LEFT;
        carry_on = static_cast<int>(answer.whole) == CARRY_ON;
    }
    guest_crossing64 = nullptr;
    if (!carry_on && unhandled(pointers) != -1) kit_process_says_code(record->code), guest_stop64("nothing handled this: %s", describe64(record).c_str());
    if (record->flags & NOT_CONTINUABLE) {
        if (record->code == CANNOT_CONTINUE) guest_stop64("a handler carried on after %s, which does not allow it", describe64(at_place<Record64>(record->next)).c_str());
        auto *second = room<Record64>(c);
        second->code = CANNOT_CONTINUE, second->flags = NOT_CONTINUABLE, second->next = number(record), second->address = record->address;
        return dispatch64(c, second, at);
    }
    if (!ask_vectored(c, 1, pointers, &ignored)) return Next::LEFT;
    if (!std::memcmp(&before, context, sizeof before)) return Next::SAME;
    read_context64(c, context);
    return Next::CHANGED;
}

bool raise64(Cpu64 *c, uint32_t code, uint32_t flags, const uint64_t *info, uint32_t count)
{
    const Cpu64 before = *c;
    Cpu64 at = before; // as it is when the call has returned
    at.rip = M64(at.rsp), at.rsp += 8;
    auto *record = room<Record64>(c);
    record->code = code, record->flags = flags, record->address = at.rip, record->count = count;
    for (uint32_t i = 0; i < count; ++i) record->info[i] = info[i];
    if (dispatch64(c, record, at) != Next::SAME) return true;
    *c = before;
    return false;
}
static void raw_RaiseException(Cpu64 *c)
{
    uint64_t info[15] = {};
    const auto count = c->r9 ? std::min<uint32_t>(static_cast<uint32_t>(c->r8), 15) : 0;
    if (count) std::memcpy(info, at_place<void>(c->r9), count * 8);
    if (static_cast<uint32_t>(c->rcx) == NAMES_A_THREAD && count >= 3 && static_cast<uint32_t>(info[0]) == 0x1000 && info[1]) thread_named(static_cast<uint32_t>(info[2]), at_place<char>(info[1]));
    if (!raise64(c, static_cast<uint32_t>(c->rcx), static_cast<uint32_t>(c->rdx) & NOT_CONTINUABLE, info, count)) finish64(c, 0);
}

// -- Leaving functions -------------------------------------------------------------------

// A frame is `frame`, or for longjmp the one whose part of the stack holds it.
// `from`: the program as it called Windows, with the return address on the stack.
static bool leave_all(Cpu64 *c, const Cpu64 &from, uint64_t frame, uint64_t target, Record64 *record, uint64_t original, Context64 *out)
{
    auto *local = room<Context64>(c);
    auto *d = room<Dispatcher64>(c);
    const bool jump = record->code == LONG_JUMP;
    record->flags |= UNWINDING | (frame ? 0 : EXIT_UNWIND);
    for (Walk walk(from, false); walk.step(CLEANS_UP);) {
        const bool last = frame && (jump ? walk.before.r[RSP] <= frame && frame < walk.now.r[RSP] : walk.frame == frame);
        if (frame && !last && walk.frame > frame) guest_stop64("%s leads to a function that is no longer running", describe64(record).c_str());
        if (last) record->flags |= TARGET_UNWIND;
        if (walk.handler) {
            *local = walk.before;
            *d = {walk.before.rip, walk.image, number(walk.entry), walk.frame, target, number(local), walk.handler, walk.data, 0, walk.scope, 0};
            const Crossing64 crossing = {&from, false, number(d)};
            const uint64_t arguments[] = {number(record), walk.frame, original ? original : number(local), number(d)};
            GuestResult64 answer;
            guest_crossing64 = &crossing;
            if (!guest_try64(c, walk.handler, arguments, 4, &answer)) return false;
            if (last) return *out = *local, true; // with what the handler changed: GCC and Clang tell the landing place in rdx what it is to catch
        }
        if (last) return *out = walk.before, true;
    }
    if (frame) guest_stop64("%s leads to a function that is not running", describe64(record).c_str());
    guest_stop64("%s ended every function of a thread", describe64(record).c_str());
}
bool unwind64(Cpu64 *c, const Cpu64 &from, uint64_t frame, uint64_t target, Record64 *record, uint64_t original, Context64 *at)
{
    return leave_all(c, from, frame, target, record, original, at);
}

static void go_to(Cpu64 *c, const Context64 &to)
{
    forget_frames64(c->rsp, to.r[RSP]);
    read_context64(c, &to);
}
static void restore(Cpu64 *c, Context64 *to, Record64 *record)
{
    if (record && record->code == CONSOLIDATE && record->count) { // a C++ library of the program's own: its catch block runs before the stack is given up
        Cpu64 at = *c;
        read_context64(&at, to);
        const Crossing64 crossing = {&at, true, 0};
        const uint64_t arguments[] = {number(record)};
        GuestResult64 answer;
        guest_crossing64 = &crossing;
        if (!guest_try64(c, record->info[0], arguments, 1, &answer)) return;
        to->rip = answer.whole;
    }
    go_to(c, *to);
}
static void raw_RtlRestoreContext(Cpu64 *c)
{
    Context64 to = *at_place<Context64>(c->rcx);
    auto *record = at_place<Record64>(c->rdx);
    if (record && record->code == LONG_JUMP) {
        const uint64_t buffer = record->info[0];
        c->rcx = buffer, c->rdx = to.r[0];
        M64(buffer) = 0; // the frames are gone already
        KnownCall64 jump;
        if (bridge_known64(bridge_address64("longjmp"), &jump)) return jump.call(c, 0);
    }
    restore(c, &to, record);
}
// target frame, target address, record, value, context, history
static void raw_RtlUnwindEx(Cpu64 *c)
{
    const uint64_t frame = c->rcx, target = c->rdx, value = c->r9, context = argument64(c, 4);
    auto *record = at_place<Record64>(c->r8);
    const Cpu64 before = *c;
    if (!record) {
        record = room<Record64>(c);
        record->code = UNWIND, record->address = M64(before.rsp);
    }
    Context64 out;
    if (!leave_all(c, before, frame, target, record, context, &out)) return;
    out.r[0] = value;
    if (record->code != CONSOLIDATE) out.rip = target;
    restore(c, &out, record);
}
static void raw_RtlUnwind(Cpu64 *c)
{
    M64(c->rsp + 0x28) = 0;
    raw_RtlUnwindEx(c);
}

// -- __try, __except and __finally ----------------------------------------------------------

struct Scope { uint32_t begin, end, filter, target; };
// record, frame, context, dispatcher
static void raw___C_specific_handler(Cpu64 *c)
{
    const Cpu64 from = *c;
    auto *record = at_place<Record64>(c->rcx);
    const uint64_t frame = c->rdx, context = c->r8;
    auto *d = at_place<Dispatcher64>(c->r9);
    const auto *scopes = at_place<const Scope>(d->data + 4);
    const uint32_t count = M32(d->data), pc = static_cast<uint32_t>(d->pc - d->image), target = static_cast<uint32_t>(d->target - d->image);
    const Crossing64 crossing = {&from, false, record->flags & ANY_UNWIND ? number(d) : 0};
    for (uint32_t i = d->scope; i < count; ++i) {
        const Scope &s = scopes[i];
        if (pc < s.begin || pc >= s.end) continue;
        GuestResult64 answer;
        if (!(record->flags & ANY_UNWIND)) {
            if (!s.target) continue; // a __finally
            LONG says = 1;
            if (s.filter != 1) {
                auto *pointers = room<Pointers>(c);
                *pointers = {record, at_place<Context64>(context)};
                const uint64_t arguments[] = {number(pointers), frame};
                guest_crossing64 = &crossing;
                if (!guest_try64(c, d->image + s.filter, arguments, 2, &answer)) return;
                says = static_cast<LONG>(answer.whole);
                c->rsp = from.rsp;
            }
            if (says < 0) return finish64(c, CARRY_ON);
            if (!says) continue;
            Context64 out;
            const uint32_t code = record->code;
            if (!leave_all(c, from, frame, d->image + s.target, record, context, &out)) return;
            out.r[0] = code, out.rip = d->image + s.target;
            return go_to(c, out);
        }
        if (record->flags & TARGET_UNWIND) { // it stays in this function: is it still inside this __try?
            if (target >= s.begin && target < s.end) break;
            if (s.target && target == s.target) break;
        }
        if (s.target) continue;
        d->scope = i + 1; // an exception in there goes on after it
        const uint64_t arguments[] = {1, frame};
        guest_crossing64 = &crossing;
        if (!guest_try64(c, d->image + s.filter, arguments, 2, &answer)) return;
    }
    finish64(c, KEEP_LOOKING);
}

// -- setjmp and longjmp ------------------------------------------------------------------------

struct JumpBuffer { uint64_t frame, rbx, rsp, rbp, rsi, rdi, r12, r13, r14, r15, rip; uint32_t mxcsr; uint16_t fcw, spare; Xmm x[10]; };
static_assert(sizeof(JumpBuffer) == 256);
static void raw__setjmp(Cpu64 *c)
{
    auto *b = at_place<JumpBuffer>(c->rcx);
    *b = {c->rdx, c->rbx, c->rsp + 8, c->rbp, c->rsi, c->rdi, c->r12, c->r13, c->r14, c->r15, M64(c->rsp), c->mxcsr, static_cast<uint16_t>(c->fcw), 0, {}};
    std::memcpy(b->x, &c->x[6], sizeof b->x);
    finish64(c, 0);
}
static void raw_longjmp(Cpu64 *c)
{
    const JumpBuffer b = *at_place<JumpBuffer>(c->rcx);
    const auto value = static_cast<uint32_t>(c->rdx);
    if (b.frame) { // it was made where the compiler knew of __finally and destructors
        const Cpu64 before = *c;
        Record64 record = {};
        record.code = LONG_JUMP, record.count = 1, record.info[0] = before.rcx;
        Context64 out;
        if (!leave_all(c, before, b.rsp, b.rip, &record, 0, &out)) return;
    }
    forget_frames64(c->rsp, b.rsp);
    c->rbx = b.rbx, c->rsp = b.rsp, c->rbp = b.rbp, c->rsi = b.rsi, c->rdi = b.rdi, c->r12 = b.r12, c->r13 = b.r13, c->r14 = b.r14, c->r15 = b.r15;
    std::memcpy(&c->x[6], b.x, sizeof b.x);
    c->mxcsr = b.mxcsr, c->fcw = b.fcw;
    c->rip = b.rip, c->rax = value ? value : 1;
}

// -- What programs ask themselves ----------------------------------------------------------------

static void raw_RtlCaptureContext(Cpu64 *c)
{
    Cpu64 at = *c;
    at.rip = M64(at.rsp), at.rsp += 8;
    write_context64(at_place<Context64>(c->rcx), at);
    finish64(c, 0);
}
static uint64_t own_RtlLookupFunctionEntry(uint64_t pc, uint64_t *image, void *)
{
    const Entry *found = entry_of(pc, image);
    if (!found) *image = guest_module_at64(pc) < 0 ? 0 : *image;
    return number(found);
}
static uint64_t own_RtlVirtualUnwind(DWORD kind, uint64_t image, uint64_t pc, const Entry *entry, Context64 *context, uint64_t *data, uint64_t *frame, void *)
    { return leave(image, pc, entry, context, data, frame, kind); }
static uint64_t own_RtlPcToFileHeader(uint64_t pc, uint64_t *image)
{
    int module = guest_module_at64(pc);
    return *image = module < 0 ? 0 : guest_base64(static_cast<size_t>(module));
}
static BOOLEAN own_RtlAddFunctionTable(void *, DWORD, uint64_t) { return TRUE; } // for code made while it runs, which cannot run here anyway
static BOOLEAN own_RtlDeleteFunctionTable(void *) { return TRUE; }
static void raw_RtlCaptureStackBackTrace(Cpu64 *c)
{
    uint32_t skip = static_cast<uint32_t>(c->rcx), count = static_cast<uint32_t>(c->rdx), n = 0;
    auto *out = at_place<uint64_t>(c->r8);
    for (Walk walk(*c, false); n < count && walk.step(0);) if (!skip || !skip--) out[n++] = walk.before.rip;
    if (c->r9) {
        uint32_t sum = 0;
        for (uint32_t i = 0; i < n; ++i) sum += static_cast<uint32_t>(out[i]);
        M32(c->r9) = sum;
    }
    finish64(c, n);
}
static LONG own_UnhandledExceptionFilter(Pointers *pointers) { return unhandled(pointers); }
static uint64_t own_SetUnhandledExceptionFilter(uint64_t filter) { return std::exchange(last_resort, filter); }
template <int List> static void *add_vectored(ULONG first, uint64_t handler)
{
    auto &list = vectored[List];
    return *list.insert(first ? list.begin() : list.end(), new uint64_t(handler));
}
template <int List> static ULONG remove_vectored(void *handler)
{
    auto &list = vectored[List];
    auto found = std::find(list.begin(), list.end(), handler);
    if (found == list.end()) return 0;
    delete *found;
    list.erase(found);
    return 1;
}

BRIDGE_TABLE64(guest_exceptions64) {
    RAW64(RaiseException), RAW64(RtlUnwindEx), RAW64(RtlUnwind), RAW64(RtlRestoreContext), RAW64(RtlCaptureContext), RAW64(__C_specific_handler), RAW64(_setjmp),
    {"_setjmpex", raw64<&raw__setjmp>, reinterpret_cast<const void *>(&raw__setjmp)}, {"setjmp", raw64<&raw__setjmp>, reinterpret_cast<const void *>(&raw__setjmp)},
    {"__intrinsic_setjmp", raw64<&raw__setjmp>, reinterpret_cast<const void *>(&raw__setjmp)}, {"__intrinsic_setjmpex", raw64<&raw__setjmp>, reinterpret_cast<const void *>(&raw__setjmp)},
    RAW64(longjmp), OWN64(RtlLookupFunctionEntry), OWN64(RtlVirtualUnwind), OWN64(RtlPcToFileHeader), OWN64(RtlAddFunctionTable), OWN64(RtlDeleteFunctionTable),
    RAW64(RtlCaptureStackBackTrace), {"CaptureStackBackTrace", raw64<&raw_RtlCaptureStackBackTrace>, reinterpret_cast<const void *>(&raw_RtlCaptureStackBackTrace)},
    OWN64(UnhandledExceptionFilter), OWN64(SetUnhandledExceptionFilter),
    {"AddVectoredExceptionHandler", automatic64<&add_vectored<0>>, reinterpret_cast<const void *>(&add_vectored<0>)}, {"RemoveVectoredExceptionHandler", automatic64<&remove_vectored<0>>, reinterpret_cast<const void *>(&remove_vectored<0>)},
    {"AddVectoredContinueHandler", automatic64<&add_vectored<1>>, reinterpret_cast<const void *>(&add_vectored<1>)}, {"RemoveVectoredContinueHandler", automatic64<&remove_vectored<1>>, reinterpret_cast<const void *>(&remove_vectored<1>)}, {nullptr, nullptr, nullptr},
};
