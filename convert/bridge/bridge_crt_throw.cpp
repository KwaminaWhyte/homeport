// What Microsoft's C library does for __try, throw and catch, setjmp and types, for 32-bit programs that import it from msvcrt.dll.
// Each function with such blocks puts a frame into the list of handlers while it runs: the next frame, the handler, and a number
// for the place it has come to. The compiler describes in tables what belongs to each number. ebp is behind the frame. The stack
// pointer to go on with is below it. The compiler writes blocks as small functions of their own, which use that ebp.
#include "bridge_crt.h"

#include <cstring>

enum : uint32_t { CPP_EXCEPTION = 0xe06d7363, MAGIC = 0x19930520, NOT_CONTINUABLE = 1, ANY_UNWIND = 6, NO_FRAME = 0xffffffff };
enum : uint32_t { IS_CONST = 1, IS_VOLATILE = 2, IS_UNALIGNED = 4, REFERENCE = 8, ANYTHING = 0x40, SIMPLE = 1, ONLY_BY_REFERENCE = 2, VIRTUAL_BASE = 4 };
enum { KEEP_LOOKING = 1 };
struct Record { uint32_t code, flags, next, address, count, info[15]; };

void crt_terminate();
static bool leave_catching(Cpu *c, uint32_t frame, uint32_t low, uint32_t now);
static bool same_type(uint32_t a, uint32_t b) { return a == b || !std::strcmp(crt_place<char>(a + 8), crt_place<char>(b + 8)); }

// One of the program's blocks, or a method with its object in ecx. False when something in it left for elsewhere.
static bool run_block(Cpu *c, uint32_t code, uint32_t ebp, uint32_t *result)
{
    const uint32_t own = c->ebp;
    c->ebp = ebp;
    if (!guest_try(c, code, nullptr, 0, result)) return false;
    return c->ebp = own, true;
}
static bool run_method(Cpu *c, uint32_t code, uint32_t object, const uint32_t *arguments = nullptr, int count = 0)
{
    const uint32_t own = c->ecx;
    uint32_t ignored;
    c->ecx = object;
    if (!guest_try(c, code, arguments, count, &ignored)) return false;
    return c->ecx = own, true;
}

// -- __try, __except and __finally --------------------------------------------------------------------------------------

struct Scopes { // of both kinds of frame. The newer one hides the table with a number, and has four numbers before the blocks.
    uint32_t frame, table, end;
    guest_u32 &now() const { return M32(frame + 12); }
    uint32_t outer(uint32_t i) const { return M32(table + i * 12); }
    uint32_t filter(uint32_t i) const { return M32(table + i * 12 + 4); }
    uint32_t block(uint32_t i) const { return M32(table + i * 12 + 8); }
    uint32_t ebp() const { return frame + 16; }
};
static Scopes scopes3(uint32_t frame) { return {frame, M32(frame + 8), ~0u}; }
static Scopes scopes4(uint32_t frame, uint32_t cookie) { return {frame, (M32(frame + 8) ^ M32(cookie)) + 16, ~1u}; }

static int leaving_blocks; // __finally blocks that run because something left theirs
static bool leave_scopes(Cpu *c, const Scopes &s, uint32_t until)
{
    while (s.now() != s.end && s.now() != until) {
        const uint32_t i = s.now();
        s.now() = s.outer(i);
        if (s.filter(i)) continue;
        uint32_t ignored;
        ++leaving_blocks;
        const bool ended = run_block(c, s.block(i), s.ebp(), &ignored);
        --leaving_blocks;
        if (!ended) return false;
    }
    return true;
}
static void except_handler(Cpu *c, const Scopes &s, uint32_t record, uint32_t context)
{
    if (M32(record + 4) & ANY_UNWIND) {
        if (leave_scopes(c, s, s.end)) crt_finish(c, KEEP_LOOKING);
        return;
    }
    const Cpu before = *c;
    const uint32_t pointers = c->esp -= 8; // what GetExceptionInformation gives
    M32(pointers) = record, M32(pointers + 4) = context, M32(s.frame - 4) = pointers;
    for (uint32_t i = s.now(); i != s.end; i = s.outer(i)) {
        if (!s.filter(i)) continue;
        uint32_t answer;
        if (!run_block(c, s.filter(i), s.ebp(), &answer)) return;
        if (static_cast<int>(answer) < 0) return *c = before, crt_finish(c, 0); // carry on
        if (!answer) continue;
        if (!guest_unwind(c, s.frame, record) || !leave_scopes(c, s, i) || !leave_catching(c, s.frame - 1, 0, 0)) return;
        s.now() = s.outer(i);
        c->eax = answer, c->ebp = s.ebp(), c->esp = M32(s.frame - 8), c->eip = s.block(i);
        return;
    }
    *c = before;
    crt_finish(c, KEEP_LOOKING);
}
static void raw__except_handler3(Cpu *c) { except_handler(c, scopes3(argument(c, 1)), argument(c, 0), argument(c, 2)); }
static void raw__except_handler4_common(Cpu *c) { except_handler(c, scopes4(argument(c, 3), argument(c, 0)), argument(c, 2), argument(c, 4)); }
static void raw__local_unwind2(Cpu *c) { if (leave_scopes(c, scopes3(argument(c, 0)), argument(c, 1))) c->esp += 4; }
static void raw__local_unwind4(Cpu *c) { if (leave_scopes(c, scopes4(argument(c, 1), argument(c, 0)), argument(c, 2))) c->esp += 4; }
static void raw__global_unwind2(Cpu *c) { if (guest_unwind(c, argument(c, 0), 0)) c->esp += 4; }
static int own__abnormal_termination() { return leaving_blocks > 0; }

// A function calls this first of all, with its handler in eax, and gets a frame with number -1 and an ebp.
void guest_make_frame(Cpu *c)
{
    const uint32_t top = c->esp, back = M32(top);
    M32(top) = c->ebp, M32(top - 4) = ~0u, M32(top - 8) = c->eax, M32(top - 12) = M32(TEB);
    M32(TEB) = c->esp = top - 12;
    c->ebp = top, c->eax = back;
}

// -- catch --------------------------------------------------------------------------------------------------------------------------

struct Catching { uint32_t stack, frame, kept, high, catch_high, count, info[3]; bool shared; };
// A catch block that runs, and what it caught. Shared: it was thrown again inside the block that caught it, which goes on after this one.
static std::vector<Catching> catching; // of every thread, so the last is not always the own one
static int &uncaught() { return crt_own<int, struct Uncaught>(); }
static uint32_t &translator() { return crt_own<uint32_t, struct Translator>(); } // _set_se_translator

static bool same_stack(uint32_t a)
{
    const Cpu *c = guest_cpu();
    return a >= M32(TEB + 8) - STACK_SPARE && a < M32(TEB + 4);
}
static Catching *caught_now()
{
    for (size_t i = catching.size(); i--;) if (same_stack(catching[i].stack)) return &catching[i];
    return nullptr;
}
static bool destroy(Cpu *c, const uint32_t *info) // the object that was thrown
    { return !info[1] || !info[2] || !M32(info[2] + 4) || run_method(c, M32(info[2] + 4), info[1]); }

// The program goes on in this frame, so the catch blocks that run for functions it called are left, and what they caught goes,
// unless it is what is caught now. The same for blocks of this function, but for one that has the new try block, which
// begins at the number `low`, inside it.
static bool leave_catching(Cpu *c, uint32_t frame, uint32_t low, uint32_t now)
{
    for (size_t i = catching.size(); i--;) {
        Catching &one = catching[i];
        if (!same_stack(one.stack) || one.frame > frame || (one.frame == frame && static_cast<int>(low) > static_cast<int>(one.high) && static_cast<int>(low) <= static_cast<int>(one.catch_high))) continue;
        if (one.frame == frame) M32(frame - 4) = one.kept; // a catch block puts its own stack pointer there
        const Catching left = one;
        one.count = 0;
        if (left.count && !left.shared && left.info[1] != now && !destroy(c, left.info)) return false;
    }
    return true;
}

static uint32_t base_part(uint32_t object, uint32_t how) // the part of an object that is of a base class
{
    const uint32_t table = M32(how + 4);
    if (static_cast<int>(table) < 0) return object + M32(how);
    return object + M32(how) + table + M32(M32(object + table) + M32(how + 8));
}
struct Tables {
    uint32_t info;
    uint32_t steps() const { return M32(info + 4); }
    uint32_t outer(uint32_t state) const { return M32(M32(info + 8) + state * 8); }
    uint32_t action(uint32_t state) const { return M32(M32(info + 8) + state * 8 + 4); }
    uint32_t flags() const { return (M32(info) & 0x1fffffff) >= MAGIC + 2 ? M32(info + 32) : 0; } // 1: catch (...) takes only C++ exceptions
};
static bool leave_states(Cpu *c, const Tables &t, uint32_t frame, uint32_t until)
{
    guest_u32 &state = M32(frame + 8);
    while (state != until && state < t.steps()) {
        const uint32_t action = t.action(state);
        state = t.outer(state); // first: what it calls may end up here again
        uint32_t ignored;
        if (action && !run_block(c, action, frame + 12, &ignored)) return false;
    }
    return true;
}
// The way in which the exception fits a catch block: a CatchableType, 1 for a block that takes anything, 0 when it does not fit.
static uint32_t fits(uint32_t block, const Record *record)
{
    const uint32_t adjectives = M32(block), wanted = M32(block + 4);
    if (adjectives & ANYTHING || !wanted || !M8(wanted + 8)) return 1;
    if (record->code != CPP_EXCEPTION || !record->info[2]) return 0;
    const uint32_t thrown = record->info[2], types = M32(thrown + 12), missing = M32(thrown) & ~adjectives & (IS_CONST | IS_VOLATILE | IS_UNALIGNED);
    for (uint32_t i = 0; i < M32(types) && !missing; ++i) {
        const uint32_t type = M32(types + 4 + i * 4);
        if (same_type(M32(type + 4), wanted) && (!(M32(type) & ONLY_BY_REFERENCE) || adjectives & REFERENCE)) return type;
    }
    return 0;
}
static bool hand_over(Cpu *c, uint32_t block, uint32_t type, uint32_t frame, const Record *record) // to where the block looks for it
{
    const uint32_t place = M32(block + 8);
    if (type <= 1 || !place) return true;
    const uint32_t to = frame + 12 + place, object = record->info[1], how = M32(type), size = M32(type + 20), copy = M32(type + 24);
    if (M32(block) & REFERENCE) M32(to) = base_part(object, type + 8);
    else if (how & SIMPLE) {
        std::memmove(&M8(to), &M8(object), size);
        if (size == 4 && M32(to)) M32(to) = base_part(M32(to), type + 8);
    } else if (!copy) std::memmove(&M8(to), &M8(base_part(object, type + 8)), size);
    else {
        const uint32_t arguments[] = {base_part(object, type + 8), 1}; // the last: it makes its virtual bases too
        return run_method(c, copy, to, arguments, how & VIRTUAL_BASE ? 2 : 1);
    }
    return true;
}
static void run_catch(Cpu *c, const Tables &t, uint32_t frame, uint32_t one, uint32_t block, uint32_t type, uint32_t record)
{
    const auto *r = crt_place<Record>(record);
    Catching now = {0, frame, 0, M32(one + 4), M32(one + 8), r->code == CPP_EXCEPTION ? 3u : 0, {}, false};
    if (now.count) std::memcpy(now.info, r->info, sizeof now.info);
    if (!hand_over(c, block, type, frame, r) || !guest_unwind(c, frame, record) || !leave_states(c, t, frame, M32(one))) return;
    if (now.count && uncaught()) --uncaught();
    if (!leave_catching(c, frame, M32(one), now.info[1])) return;
    for (const Catching &other : catching) now.shared |= other.count && other.info[1] == now.info[1] && same_stack(other.stack);
    now.kept = M32(frame - 4);
    M32(frame + 8) = M32(one + 4) + 1;
    const uint32_t stack = now.stack = c->esp;
    catching.push_back(now);
    uint32_t next = 0;
    const bool ended = run_block(c, M32(block + 12), frame + 12, &next);
    for (size_t i = catching.size(); i--;) {
        if (catching[i].stack != stack || catching[i].frame != frame) continue;
        now = catching[i];
        catching.erase(catching.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
    const Cpu left = *c;
    c->esp = stack;
    if (now.count && !now.shared && !destroy(c, now.info)) return;
    *c = left;
    if (!ended) return; // something else was thrown in it
    M32(frame - 4) = c->esp = now.kept;
    c->ebp = frame + 12, c->eip = next;
}
// The compiler writes a few instructions for each function, which put the address of its tables into eax and come here.
static void raw___CxxFrameHandler(Cpu *c)
{
    const Tables t = {c->eax};
    const uint32_t record = argument(c, 0), frame = argument(c, 1), code = M32(record), state = M32(frame + 8);
    if ((M32(t.info) & 0x1fffffff) < MAGIC || (M32(t.info) & 0x1fffffff) > MAGIC + 2) guest_stop("the tables for catch blocks at 0x%x are of a kind that is not known", t.info);
    if (code != CPP_EXCEPTION && t.flags() & 1) return crt_finish(c, KEEP_LOOKING);
    if (M32(record + 4) & ANY_UNWIND) {
        if (leave_states(c, t, frame, ~0u)) crt_finish(c, KEEP_LOOKING);
        return;
    }
    const uint32_t count = M32(t.info + 12), tries = M32(t.info + 16);
    const auto within = [&](uint32_t one) { return static_cast<int>(state) >= static_cast<int>(M32(one)) && static_cast<int>(state) <= static_cast<int>(M32(one + 4)); };
    if (code != CPP_EXCEPTION && translator()) { // it may throw a C++ exception instead
        bool any = false;
        for (uint32_t i = 0; i < count; ++i) any |= within(tries + i * 20);
        const uint32_t pointers = c->esp - 8, arguments[] = {code, pointers};
        uint32_t ignored;
        if (any) {
            const uint32_t stack = c->esp;
            c->esp = pointers;
            M32(pointers) = record, M32(pointers + 4) = argument(c, 2 + 2);
            if (!guest_try(c, translator(), arguments, 2, &ignored)) return;
            c->esp = stack;
        }
    }
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t one = tries + i * 20;
        for (uint32_t k = 0; within(one) && k < M32(one + 12); ++k) {
            const uint32_t block = M32(one + 16) + k * 16;
            if (const uint32_t type = fits(block, crt_place<Record>(record))) return run_catch(c, t, frame, one, block, type, record);
        }
    }
    crt_finish(c, KEEP_LOOKING);
}
static void raw__CxxThrowException(Cpu *c) // object, its types. Without them the one that was caught last goes on.
{
    uint32_t info[3] = {MAGIC, argument(c, 0), argument(c, 1)};
    if (!info[1] && !info[2]) {
        const Catching *last = caught_now();
        if (!last || !last->count) crt_terminate();
        std::memcpy(info, last->info, sizeof info);
    }
    ++uncaught();
    guest_raise(c, CPP_EXCEPTION, NOT_CONTINUABLE, info, 3, 2);
}
static GuestCall own__set_se_translator(GuestCall function) { return {std::exchange(translator(), function.address)}; }
static uint8_t own___uncaught_exception() { return uncaught() > 0; }
static int own___uncaught_exceptions() { return uncaught(); }

// The exception whose catch block runs, where std::current_exception of the newer library looks for it.
struct Current { uint32_t record, context; Record caught; };
static uint32_t own___current_exception()
{
    Current &own = crt_own<Current, struct Caught>();
    const Catching *last = caught_now();
    if (!last || !last->count) return own.record = 0, guest_address(&own.record);
    own.caught = {CPP_EXCEPTION, NOT_CONTINUABLE, 0, 0, last->count, {}};
    std::memcpy(own.caught.info, last->info, sizeof last->info);
    own.record = guest_address(&own.caught);
    return guest_address(&own.record);
}
static uint32_t own___current_exception_context() { return guest_address(&crt_own<Current, struct Caught>().context); }

// No compiler calls unexpected() by itself, but a program may. Each thread has its own function for it, which may throw. If it
// returns, the program ends.
static uint32_t &unexpected_handler() { return crt_own<uint32_t, struct Unexpected>(); }
static GuestCall own_set_unexpected(GuestCall function) { return {std::exchange(unexpected_handler(), function.address)}; }
static void raw_unexpected(Cpu *c)
{
    uint32_t ignored;
    if (unexpected_handler() && !guest_try(c, unexpected_handler(), nullptr, 0, &ignored)) return;
    crt_terminate();
}

// -- setjmp and longjmp ---------------------------------------------------------------------------------------------------

struct JumpBuffer { uint32_t ebp, ebx, edi, esi, esp, eip, frame, state, cookie, leave, data[6]; }; // _JUMP_BUFFER of setjmp.h
enum : uint32_t { JUMP_COOKIE = 0x56433230 };
static JumpBuffer *remember(Cpu *c)
{
    auto *b = crt_place<JumpBuffer>(argument(c, 0));
    b->ebp = c->ebp, b->ebx = c->ebx, b->edi = c->edi, b->esi = c->esi, b->esp = c->esp, b->eip = M32(c->esp), b->frame = M32(TEB);
    return b;
}
static void raw__setjmp(Cpu *c)
{
    JumpBuffer *b = remember(c);
    b->state = b->frame == NO_FRAME ? ~0u : M32(b->frame + 12);
    crt_finish(c, 0);
}
static void raw__setjmp3(Cpu *c) // buffer, how many more, what leaves the frame's blocks, the number of the place, and what that function needs
{
    JumpBuffer *b = remember(c);
    const uint32_t count = argument(c, 1);
    b->cookie = JUMP_COOKIE, b->leave = count ? argument(c, 2) : 0;
    b->state = count > 1 ? argument(c, 3) : b->frame == NO_FRAME ? ~0u : M32(b->frame + 12);
    for (uint32_t i = 2; i < count && i < 8; ++i) b->data[i - 2] = argument(c, 2 + i);
    crt_finish(c, 0);
}
static void raw_longjmp(Cpu *c)
{
    const uint32_t buffer = argument(c, 0), value = argument(c, 1);
    const JumpBuffer b = *crt_place<JumpBuffer>(buffer);
    if (b.frame != M32(TEB) && !guest_unwind(c, b.frame == NO_FRAME ? 0 : b.frame, 0)) return;
    if (!leave_catching(c, b.frame - 1, 0, 0)) return;
    if (b.frame != NO_FRAME) {
        uint32_t ignored;
        if (b.cookie != JUMP_COOKIE) {
            if (!leave_scopes(c, scopes3(b.frame), b.state)) return;
        } else if (b.leave && !guest_try(c, b.leave, &buffer, 1, &ignored)) return;
    }
    c->ebp = b.ebp, c->ebx = b.ebx, c->edi = b.edi, c->esi = b.esi, c->esp = b.esp + 4, c->eip = b.eip;
    c->eax = value ? value : 1;
}
static void raw___CxxLongjmpUnwind(Cpu *c)
{
    const auto *b = crt_place<JumpBuffer>(argument(c, 0));
    if (leave_states(c, {b->data[0]}, b->frame, b->state)) finish(c, 0, 1);
}
static void raw__seh_longjmp_unwind(Cpu *c)
{
    const auto *b = crt_place<JumpBuffer>(argument(c, 0));
    if (leave_scopes(c, scopes3(b->frame), b->state)) finish(c, 0, 1);
}

// -- The library's own classes: exception, bad_cast, bad_typeid and __non_rtti_object, which add nothing to it, and type_info --------

struct Exception { uint32_t methods, what, owned; };
static uint32_t methods_of(const char *kind);
static uint32_t type_of(const std::string &name) // what typeid gives
{
    std::string data(8, 0);
    const uint32_t table = methods_of("type_info");
    std::memcpy(data.data(), &table, 4);
    data += ".?AV" + name + "@@";
    return crt_constant(data.c_str(), data.size() + 1);
}
static uint32_t locator_of(const std::string &name) // what lies before the table of a class: its type, and what it comes from
{
    const std::string first = name.find('@') == std::string::npos ? "exception" : "exception@std";
    const auto base = [](const std::string &one, uint32_t more) {
        const uint32_t words[] = {type_of(one), more, 0, ~0u, 0, 0};
        return crt_constant(words, sizeof words);
    };
    const uint32_t count = name == first ? 1 : 2, bases[] = {base(name, count - 1), base(first, 0)};
    const uint32_t hierarchy[] = {0, 0, count, crt_constant(bases, 4 * count)};
    const uint32_t words[] = {0, 0, 0, type_of(name), crt_constant(hierarchy, sizeof hierarchy)};
    return crt_constant(words, sizeof words);
}
static uint32_t methods_of(const char *kind) // the table of a class: how to destroy it, and its what()
{
    const std::string name = kind, own = name == "type_info" ? "" : "?what@exception@@UBEPBDXZ"; // one for all
    const uint32_t table[] = {own.empty() ? 0 : locator_of(name), bridge_address(("??_E" + name + "@@UAEPAXI@Z").c_str()), own.empty() ? 0 : bridge_address(own.c_str())};
    return crt_constant(table, sizeof table) + 4;
}
uint32_t crt_class_table(const std::string &symbol) // ??_7exception@@6B@
{
    for (const char *kind : {"exception", "bad_cast", "bad_typeid", "__non_rtti_object", "type_info", "exception@std", "bad_cast@std", "bad_typeid@std", "__non_rtti_object@std", "bad_exception@std"})
        if (symbol == std::string("??_7") + kind + "@@6B@") return methods_of(kind);
    return 0;
}
static uint32_t copied_text(uint32_t text) { return text ? guest_copy(&M8(text), std::strlen(crt_place<char>(text)) + 1) : 0; }
struct ExceptionKind { static constexpr const char *name = "exception"; };
struct BadCast { static constexpr const char *name = "bad_cast"; };
struct BadTypeid { static constexpr const char *name = "bad_typeid"; };
struct NoTypes { static constexpr const char *name = "__non_rtti_object"; };
// Since msvcr80 they are in the namespace std, and there is one more.
struct StdExceptionKind { static constexpr const char *name = "exception@std"; };
struct StdBadCast { static constexpr const char *name = "bad_cast@std"; };
struct StdBadTypeid { static constexpr const char *name = "bad_typeid@std"; };
struct StdNoTypes { static constexpr const char *name = "__non_rtti_object@std"; };
struct StdBadException { static constexpr const char *name = "bad_exception@std"; };
template <class Kind, bool Pointer, bool Owned = true> static void make_exception(Cpu *c) // from a text, or the address of a pointer to one
{
    const uint32_t text = Pointer ? M32(argument(c, 0)) : argument(c, 0);
    *crt_place<Exception>(c->ecx) = {methods_of(Kind::name), Owned ? copied_text(text) : text, Owned};
    finish(c, c->ecx, Owned ? 1 : 2);
}
template <class Kind> static void make_plain(Cpu *c) { *crt_place<Exception>(c->ecx) = {methods_of(Kind::name), 0, 0}, finish(c, c->ecx, 0); }
template <class Kind> static void copy_exception(Cpu *c)
{
    const Exception from = *crt_place<Exception>(argument(c, 0));
    *crt_place<Exception>(c->ecx) = {methods_of(Kind::name), from.owned ? copied_text(from.what) : from.what, from.owned};
    finish(c, c->ecx, 1);
}
static void let_go(uint32_t object)
{
    auto *e = crt_place<Exception>(object);
    if (e->owned && e->what) guest_free(e->what);
    e->what = e->owned = 0;
}
template <class Kind> static void assign_exception(Cpu *c)
{
    if (c->ecx == argument(c, 0)) return finish(c, c->ecx, 1);
    return let_go(c->ecx), copy_exception<Kind>(c);
}
static void end_exception(Cpu *c) { let_go(c->ecx), finish(c, 0, 0); }
static void delete_exception(Cpu *c) // 1: its memory too
{
    const uint32_t object = c->ecx;
    let_go(object);
    if (argument(c, 0) & 1) guest_free(object);
    finish(c, object, 1);
}
static void exception_what(Cpu *c)
{
    const uint32_t what = crt_place<Exception>(c->ecx)->what;
    finish(c, what ? what : crt_constant("Unknown exception", 18), 0);
}
static void end_type(Cpu *c) { finish(c, 0, 0); }
static void delete_type(Cpu *c) { finish(c, c->ecx, 1); }
template <bool Same> static void compare_types(Cpu *c) { finish(c, same_type(c->ecx, argument(c, 0)) == Same, 1); }
static void type_before(Cpu *c) { finish(c, std::strcmp(crt_place<char>(c->ecx + 9), crt_place<char>(argument(c, 0) + 9)) < 0, 1); }
static uint32_t plain_name(const char *mangled)
{
    const std::string name = type_name64(mangled);
    return crt_constant(name.c_str(), name.size() + 1);
}
static void type_name(Cpu *c) { finish(c, plain_name(crt_place<char>(c->ecx + 8)), 0); }
static void type_name_kept(Cpu *c) { finish(c, plain_name(crt_place<char>(c->ecx + 8)), 1); }
static void type_raw_name(Cpu *c) { finish(c, c->ecx + 8, 0); }
static void raw___unDName(Cpu *c) // where to, or null; name, room, malloc, free, flags. Types are made readable, and other names stay as they are.
{
    const char *name = crt_place<char>(argument(c, 1));
    const std::string text = name[0] == '?' && name[1] == 'A' ? type_name64(("." + std::string(name)).c_str()) : name;
    uint32_t out = argument(c, 0), room = argument(c, 2);
    const uint32_t size = static_cast<uint32_t>(text.size()) + 1;
    if (!out && !guest_try(c, argument(c, 3), &size, 1, &out)) return;
    if (!argument(c, 0)) room = size;
    if (out && room) {
        const uint32_t n = std::min(room, size) - 1;
        std::memcpy(&M8(out), text.data(), n), M8(out + n) = 0;
    }
    crt_finish(c, out);
}

template <class Kind> static void throw_own(Cpu *c, const char *what)
{
    const std::string kind = Kind::name;
    const auto method = [&](const std::string &name) { return bridge_address(name.c_str()); };
    const auto type = [&](const std::string &name) {
        const uint32_t how[] = {0, type_of(name), 0, ~0u, 0, sizeof(Exception), method("??0" + name + (name.find('@') == std::string::npos ? "@@QAE@ABV0@@Z" : "@@QAE@ABV01@@Z"))};
        return crt_constant(how, sizeof how);
    };
    // A program finds it by the name that its own headers have, with std or without.
    const uint32_t types[] = {4, type(kind + "@std"), type("exception@std"), type(kind), type("exception")}, end = method("??1" + kind + "@@UAE@XZ");
    const uint32_t thrown[] = {0, end, 0, crt_constant(types, sizeof types)};
    const uint32_t object = c->esp -= sizeof(Exception);
    // typeid tells the name with std, which it has had since msvcr80.
    *crt_place<Exception>(object) = {methods_of((kind + "@std").c_str()), crt_constant(what, std::strlen(what) + 1), 0};
    const uint32_t info[] = {MAGIC, object, crt_constant(thrown, sizeof thrown)};
    ++uncaught();
    M32(c->esp -= 4) = M32(object + sizeof(Exception)); // the place that it was thrown from
    guest_raise(c, CPP_EXCEPTION, NOT_CONTINUABLE, info, 3, 0);
}

// What a compiler writes about a class with virtual methods.
struct Object {
    uint32_t whole, locator; // locator: signature, offset, where the offset during construction is, type, hierarchy
    explicit Object(uint32_t place)
    {
        locator = M32(M32(place) - 4);
        whole = place - M32(locator + 4) - (M32(locator + 8) ? M32(place - M32(locator + 8)) : 0);
    }
    uint32_t type() const { return M32(locator + 12); }
};
static void raw___RTDynamicCast(Cpu *c) // object, unused, the type it is known as, the wanted one, whether it is for a reference
{
    const uint32_t place = argument(c, 0), from = argument(c, 2), to = argument(c, 3);
    if (!place) return crt_finish(c, 0);
    const Object object(place);
    const uint32_t hierarchy = M32(object.locator + 16), count = M32(hierarchy + 8), bases = M32(hierarchy + 12);
    const auto base = [&](uint32_t i) { return M32(bases + 4 * i); }; // type, how many it has itself, member, table, inside, attributes
    const auto place_of = [&](uint32_t i) { return base_part(object.whole, base(i) + 8); };
    uint32_t beside = 0;
    int found = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (!same_type(M32(base(i)), to) || M32(base(i) + 20) & 3) continue; // private, or not the only one
        const uint32_t at = place_of(i);
        for (uint32_t k = i; k <= i + M32(base(i) + 4) && k < count; ++k) if (same_type(M32(base(k)), from) && place_of(k) == place) return crt_finish(c, at);
        found += at != beside, beside = at;
    }
    if (found == 1) return crt_finish(c, beside);
    if (argument(c, 4)) return throw_own<BadCast>(c, "Bad dynamic_cast!");
    crt_finish(c, 0);
}
static void raw___RTtypeid(Cpu *c)
{
    const uint32_t place = argument(c, 0);
    if (!place) return throw_own<BadTypeid>(c, "Attempted a typeid of NULL pointer!");
    crt_finish(c, Object(place).type());
}
static void raw___RTCastToVoid(Cpu *c) { crt_finish(c, argument(c, 0) ? Object(argument(c, 0)).whole : 0); }

#define CRT_RAW(name) {#name, raw_##name}
BRIDGE_TABLE(guest_bridge_crt_throw) {
    CRT_RAW(_except_handler3), CRT_RAW(_except_handler4_common), CRT_RAW(_local_unwind2), CRT_RAW(_local_unwind4), CRT_RAW(_global_unwind2), CRT(_abnormal_termination),
    {"_EH_prolog", guest_make_frame}, CRT_RAW(__CxxFrameHandler), {"__CxxFrameHandler2", raw___CxxFrameHandler}, {"__CxxFrameHandler3", raw___CxxFrameHandler}, CRT_RAW(_CxxThrowException),
    CRT_AS("?_set_se_translator@@YAP6AXIPAU_EXCEPTION_POINTERS@@@ZP6AXI0@Z@Z", own__set_se_translator), CRT(_set_se_translator), CRT(__uncaught_exception), CRT(__uncaught_exceptions), CRT_AS("?uncaught_exception@@YA_NXZ", own___uncaught_exception),
    CRT(__current_exception), CRT(__current_exception_context), CRT_RAW(unexpected), {"?unexpected@@YAXXZ", raw_unexpected}, CRT(set_unexpected),
    CRT_AS("?set_unexpected@@YAP6AXXZP6AXXZ@Z", own_set_unexpected), CRT_RAW(_setjmp), CRT_RAW(_setjmp3), CRT_RAW(longjmp), CRT_RAW(__CxxLongjmpUnwind), CRT_RAW(_seh_longjmp_unwind),
    {"??0exception@@QAE@ABQBD@Z", make_exception<ExceptionKind, true>}, {"??0exception@@QAE@ABQBDH@Z", make_exception<ExceptionKind, true, false>}, {"??0exception@@QAE@XZ", make_plain<ExceptionKind>},
    {"??0exception@@QAE@ABV0@@Z", copy_exception<ExceptionKind>}, {"??4exception@@QAEAAV0@ABV0@@Z", assign_exception<ExceptionKind>}, {"??1exception@@UAE@XZ", end_exception},
    {"??_Eexception@@UAEPAXI@Z", delete_exception}, {"??_Gexception@@UAEPAXI@Z", delete_exception}, {"?what@exception@@UBEPBDXZ", exception_what},
    {"??0bad_cast@@QAE@ABQBD@Z", make_exception<BadCast, true>}, {"??0bad_cast@@AAE@PBQBD@Z", make_exception<BadCast, true>}, {"??0bad_cast@@QAE@PBD@Z", make_exception<BadCast, false>},
    {"??0bad_cast@@QAE@ABV0@@Z", copy_exception<BadCast>}, {"??4bad_cast@@QAEAAV0@ABV0@@Z", assign_exception<BadCast>}, {"??1bad_cast@@UAE@XZ", end_exception},
    {"??_Ebad_cast@@UAEPAXI@Z", delete_exception}, {"??_Gbad_cast@@UAEPAXI@Z", delete_exception},
    {"??0bad_typeid@@QAE@PBD@Z", make_exception<BadTypeid, false>}, {"??0bad_typeid@@QAE@ABV0@@Z", copy_exception<BadTypeid>}, {"??4bad_typeid@@QAEAAV0@ABV0@@Z", assign_exception<BadTypeid>},
    {"??1bad_typeid@@UAE@XZ", end_exception}, {"??_Ebad_typeid@@UAEPAXI@Z", delete_exception}, {"??_Gbad_typeid@@UAEPAXI@Z", delete_exception},
    {"??0__non_rtti_object@@QAE@PBD@Z", make_exception<NoTypes, false>}, {"??0__non_rtti_object@@QAE@ABV0@@Z", copy_exception<NoTypes>},
    {"??4__non_rtti_object@@QAEAAV0@ABV0@@Z", assign_exception<NoTypes>}, {"??1__non_rtti_object@@UAE@XZ", end_exception},
    {"??_E__non_rtti_object@@UAEPAXI@Z", delete_exception}, {"??_G__non_rtti_object@@UAEPAXI@Z", delete_exception},
    {"??1type_info@@UAE@XZ", end_type}, {"??_Etype_info@@UAEPAXI@Z", delete_type}, {"??8type_info@@QBEHABV0@@Z", compare_types<true>}, {"??9type_info@@QBEHABV0@@Z", compare_types<false>},
    {"?before@type_info@@QBEHABV1@@Z", type_before}, {"?name@type_info@@QBEPBDXZ", type_name}, {"?raw_name@type_info@@QBEPBDXZ", type_raw_name}, CRT_RAW(__unDName),
#define CRT_CLASS(name, Kind) {"??0" name "@std@@QAE@ABV01@@Z", copy_exception<Kind>}, {"??4" name "@std@@QAEAAV01@ABV01@@Z", assign_exception<Kind>}, {"??1" name "@std@@UAE@XZ", end_exception}, \
    {"??_E" name "@std@@UAEPAXI@Z", delete_exception}, {"??_G" name "@std@@UAEPAXI@Z", delete_exception}, {"??0" name "@std@@QAE@PBD@Z", make_exception<Kind, false>}
    CRT_CLASS("exception", StdExceptionKind), CRT_CLASS("bad_cast", StdBadCast), CRT_CLASS("bad_typeid", StdBadTypeid), CRT_CLASS("__non_rtti_object", StdNoTypes), CRT_CLASS("bad_exception", StdBadException),
    {"??0exception@std@@QAE@ABQBD@Z", make_exception<StdExceptionKind, true>}, {"??0exception@std@@QAE@ABQBDH@Z", make_exception<StdExceptionKind, true, false>},
    {"??0exception@std@@QAE@XZ", make_plain<StdExceptionKind>}, {"?what@exception@std@@UBEPBDXZ", exception_what}, {"??_Fbad_cast@std@@QAEXXZ", make_plain<StdBadCast>},
    // type_info of msvcr80 and later, which keeps the names it makes in a list of the program's.
    {"?_type_info_dtor_internal_method@type_info@@QAEXXZ", end_type}, {"?name@type_info@@QBEPBDPAU__type_info_node@@@Z", type_name_kept},
    {"?_name_internal_method@type_info@@QBEPBDPAU__type_info_node@@@Z", type_name_kept}, {"??8type_info@@QBE_NABV0@@Z", compare_types<true>}, {"??9type_info@@QBE_NABV0@@Z", compare_types<false>},
    {"?before@type_info@@QBE_NABV1@@Z", type_before},
    CRT_RAW(__RTDynamicCast), CRT_RAW(__RTtypeid), CRT_RAW(__RTCastToVoid), {nullptr, nullptr},
};
