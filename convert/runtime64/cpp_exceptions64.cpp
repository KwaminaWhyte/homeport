// C++ exceptions of 64-bit programs that use Microsoft's library for them: throw, catch, throw again, and the destructors between.
// The compiler describes each function in tables: which objects there are to destroy at each place (a state for each), and which
// catch blocks belong to which states. __CxxFrameHandler4 has the same tables as 3, packed. Destructors and catch blocks are small
// functions of their own, which get the frame of the function that they belong to.
#include "exceptions64.h"

#include <map>
#include <memory>
#include <unordered_map>

enum : uint32_t { MAGIC = 0x19930520, IS_CONST = 1, IS_VOLATILE = 2, IS_UNALIGNED = 4, REFERENCE = 8, ANYTHING = 0x40, SIMPLE = 1, ONLY_BY_REFERENCE = 2, VIRTUAL_BASE = 4 };

struct Handler { uint32_t adjectives, type; int object; uint32_t block, frame; std::vector<uint32_t> next; };
struct Try { int low, high, catch_high; std::vector<Handler> handlers; };
struct Step { int to; uint32_t action; int kind, object; }; // kind: 1 a destructor of the object there, 2 of the one it points to, 3 a function of the frame
struct Tables {
    std::vector<Step> steps; // by state
    std::vector<Try> tries;
    std::vector<std::pair<uint32_t, int>> states; // from which place on
    bool only_cpp = false, never = false, block = false; // never: noexcept. block: for a catch block alone
    int frame = 0;

    int state_at(uint32_t rva) const
    {
        auto after = std::upper_bound(states.begin(), states.end(), rva, [](uint32_t v, const auto &s) { return v < s.first; });
        return after == states.begin() ? -1 : after[-1].second;
    }
};

struct Reader { // the packed numbers: the low bits of the first byte tell how many bytes there are
    uint64_t at;
    uint32_t byte() { return M8(at++); }
    uint32_t rva() { return at += 4, M32(at - 4); }
    uint32_t packed()
    {
        const uint32_t first = M8(at);
        for (uint32_t n = 1; n <= 4; ++n) {
            if ((first & ((1u << n) - 1)) != (1u << (n - 1)) - 1) continue;
            uint32_t value = 0;
            for (uint32_t i = 0; i < n; ++i) value |= static_cast<uint32_t>(M8(at + i)) << (8 * i);
            at += n;
            return value >> n;
        }
        return at += 5, M32(at - 4);
    }
};

static Tables read_plain(uint64_t image, uint64_t info)
{
    Tables t;
    const uint32_t flags = (M32(info) & 0x1fffffff) > MAGIC + 1 ? M32(info + 36) : 0;
    t.only_cpp = flags & 1, t.never = flags & 4;
    const uint64_t steps = image + M32(info + 8), tries = image + M32(info + 16), states = image + M32(info + 24);
    for (uint32_t i = 0; i < M32(info + 4); ++i) {
        const uint32_t action = M32(steps + i * 8 + 4);
        t.steps.push_back({static_cast<int>(M32(steps + i * 8)), action, action ? 3 : 0, 0});
    }
    for (uint32_t i = 0; i < M32(info + 12); ++i) {
        const uint64_t at = tries + i * 20, handlers = image + M32(at + 16);
        Try one = {static_cast<int>(M32(at)), static_cast<int>(M32(at + 4)), static_cast<int>(M32(at + 8)), {}};
        for (uint32_t k = 0; k < M32(at + 12); ++k) {
            const uint64_t h = handlers + k * 20;
            one.handlers.push_back({M32(h), M32(h + 4), static_cast<int>(M32(h + 8)), M32(h + 12), M32(h + 16), {}});
        }
        t.tries.push_back(std::move(one));
    }
    for (uint32_t i = 0; i < M32(info + 20); ++i) t.states.push_back({static_cast<uint32_t>(M32(states + i * 8)), static_cast<int>(M32(states + i * 8 + 4))});
    return t;
}

static Tables read_packed(uint64_t image, uint64_t info, uint32_t begin)
{
    Tables t;
    Reader r = {info};
    const uint32_t header = r.byte();
    t.block = header & 1, t.only_cpp = header & 0x20, t.never = header & 0x40;
    if (header & 4) r.packed();
    const uint32_t steps = header & 8 ? r.rva() : 0, tries = header & 16 ? r.rva() : 0;
    uint32_t states = r.rva();
    if (t.block) t.frame = static_cast<int>(r.packed());
    if (header & 2) { // a function in several parts has a list of states for each
        Reader parts = {image + states};
        states = 0;
        for (uint32_t n = parts.packed(); n--;) {
            const uint32_t part = parts.rva(), list = parts.rva();
            if (part == begin) states = list;
        }
    }
    if (steps) {
        Reader s = {image + steps};
        std::map<uint64_t, int> number_at;
        for (uint32_t n = s.packed(), i = 0; i < n; ++i) {
            const uint64_t here = s.at;
            const uint32_t first = s.packed();
            Step step = {-1, 0, static_cast<int>(first & 3), 0};
            if (auto before = number_at.find(here - (first >> 2)); first >> 2 && before != number_at.end()) step.to = before->second;
            if (step.kind) step.action = s.rva();
            if (step.kind == 1 || step.kind == 2) step.object = static_cast<int>(s.packed());
            number_at[here] = static_cast<int>(i);
            t.steps.push_back(step);
        }
    }
    if (tries) {
        Reader b = {image + tries};
        for (uint32_t n = b.packed(); n--;) {
            Try one = {static_cast<int>(b.packed()), static_cast<int>(b.packed()), static_cast<int>(b.packed()), {}};
            Reader h = {image + b.rva()};
            for (uint32_t k = h.packed(); k--;) {
                const uint32_t has = h.byte();
                Handler handler = {};
                if (has & 1) handler.adjectives = h.packed();
                if (has & 2) handler.type = h.rva();
                if (has & 4) handler.object = static_cast<int>(h.packed());
                handler.block = h.rva();
                for (uint32_t next = has >> 4 & 3; next--;) handler.next.push_back(has & 8 ? h.rva() : begin + h.packed());
                one.handlers.push_back(std::move(handler));
            }
            t.tries.push_back(std::move(one));
        }
    }
    if (states) {
        Reader s = {image + states};
        uint32_t place = begin;
        for (uint32_t n = s.packed(); n--;) {
            place += s.packed();
            const int state = static_cast<int>(s.packed()) - 1;
            t.states.push_back({place, state});
        }
    }
    return t;
}

static const Tables &tables_of(const Dispatcher64 *d, bool packed)
{
    static std::unordered_map<uint64_t, std::unique_ptr<Tables>> known;
    const uint64_t info = d->image + M32(d->data), begin = M32(d->entry);
    auto &t = known[info ^ (packed ? begin << 32 : 0)];
    if (!t) t = std::make_unique<Tables>(packed ? read_packed(d->image, info, static_cast<uint32_t>(begin)) : read_plain(d->image, info));
    return *t;
}

// -- What is going on ------------------------------------------------------------------

// A state that a frame is in, which its place no longer tells: it is being left, or one of its catch blocks runs.
static std::map<uint64_t, int> states;
struct Catching { uint64_t stack, frame; uint32_t count; uint64_t info[4]; bool again; }; // a catch block that runs, and what it caught
static std::vector<Catching> catching; // of every thread, so the last is not always the own one
static int &uncaught() { return thread_own64<int, struct Uncaught>(); } // exceptions on their way to a catch block

static uint64_t &translator() { return thread_own64<uint64_t, struct Translator>(); } // _set_se_translator

static bool same_stack(uint64_t a) // as the one that runs now
{
    const uint64_t block = guest_cpu64()->teb;
    return a >= M64(block + 0x10) - STACK_SPARE64 && a < M64(block + 8);
}
void forget_frames64(uint64_t stack, uint64_t below)
{
    (void)stack;
    for (auto i = states.begin(); i != states.end();) i = same_stack(i->first) && i->first <= below ? states.erase(i) : std::next(i);
}
static Catching *caught_now()
{
    for (size_t i = catching.size(); i--;) if (same_stack(catching[i].stack)) return &catching[i];
    return nullptr;
}

static void destroy(const uint64_t *info) // the object that was thrown
{
    if (!info[1] || !info[2] || !M32(info[2] + 4)) return;
    guest_callback64(info[3] + M32(info[2] + 4), &info[1], 1);
}

// To the part of an object that is of a base class.
static uint64_t base_part(uint64_t object, uint64_t how)
{
    const int own = static_cast<int>(M32(how)), table = static_cast<int>(M32(how + 4)), in_table = static_cast<int>(M32(how + 8));
    uint64_t out = object + static_cast<uint64_t>(static_cast<int64_t>(own));
    if (table >= 0) out += static_cast<uint64_t>(static_cast<int64_t>(table + static_cast<int>(M32(M64(object + static_cast<uint32_t>(table)) + static_cast<uint32_t>(in_table)))));
    return out;
}

// The way in which the exception fits a catch block: a CatchableType, 1 for one that takes anything, 0 when it does not fit.
static uint64_t fits(const Dispatcher64 *d, const Handler &h, const Record64 *record)
{
    if (h.adjectives & ANYTHING || !h.type || !M8(d->image + h.type + 16)) return 1;
    if (record->code != CPP_EXCEPTION || !record->info[2]) return 0;
    const uint64_t image = record->info[3], thrown = record->info[2], types = image + M32(thrown + 12), wanted = d->image + h.type;
    const uint32_t missing = M32(thrown) & ~h.adjectives & (IS_CONST | IS_VOLATILE | IS_UNALIGNED);
    for (uint32_t i = 0; i < M32(types); ++i) {
        const uint64_t type = image + M32(types + 4 + i * 4), is = image + M32(type + 4);
        if (is != wanted && std::strcmp(at_place<char>(is + 16), at_place<char>(wanted + 16))) continue;
        if (M32(type) & ONLY_BY_REFERENCE && !(h.adjectives & REFERENCE)) continue;
        if (!missing) return type;
    }
    return 0;
}

// Puts what was thrown where the catch block looks for it.
static void hand_over(const Handler &h, uint64_t type, uint64_t frame, const Record64 *record)
{
    if (type <= 1 || !h.object) return;
    const uint64_t to = frame + static_cast<uint64_t>(static_cast<int64_t>(h.object)), object = record->info[1], part = base_part(object, type + 8);
    const uint32_t how = M32(type), size = M32(type + 20), copy = M32(type + 24);
    if (h.adjectives & REFERENCE) M64(to) = part;
    else if (how & SIMPLE) {
        std::memmove(at_place<void>(to), at_place<void>(object), size);
        if (size == 8 && M64(to)) M64(to) = base_part(M64(to), type + 8);
    } else if (!copy) std::memmove(at_place<void>(to), at_place<void>(part), size);
    else {
        const uint64_t arguments[] = {to, part, 1}; // the last: it makes its virtual bases too
        guest_callback64(record->info[3] + copy, arguments, how & VIRTUAL_BASE ? 3 : 2);
    }
}

// -- The handler of every function with catch blocks or destructors ------------------------------

// record, frame, context, dispatcher
template <bool Packed> static void frame_handler(Cpu64 *c)
{
    const Cpu64 from = *c;
    auto *record = at_place<Record64>(c->rcx);
    const uint64_t visited = c->rdx, context = c->r8;
    auto *d = at_place<Dispatcher64>(c->r9);
    const Tables &t = tables_of(d, Packed);
    if (t.only_cpp && record->code != CPP_EXCEPTION && record->code != CONSOLIDATE && record->code != LONG_JUMP) return finish64(c, KEEP_LOOKING);

    // A catch block shares the tables of its function, unless they are packed. Only what lies inside it is its own.
    uint64_t frame = visited;
    const Try *inside = nullptr;
    if (t.block) frame = M64(visited + static_cast<uint32_t>(t.frame));
    else if (!Packed) {
        const auto begin = static_cast<uint32_t>(primary_entry64(d->image, d->entry) - d->image);
        for (const Try &one : t.tries) for (const Handler &h : one.handlers) if (h.block == begin) inside = &one, frame = M64(visited + h.frame);
    }
    auto kept = states.find(visited);
    int state = kept != states.end() ? kept->second : t.state_at(static_cast<uint32_t>(d->pc - d->image));

    if (record->flags & ANY_UNWIND) {
        int until = inside ? inside->high : -1;
        if (record->flags & TARGET_UNWIND) {
            if (record->code == CONSOLIDATE) until = static_cast<int>(record->info[3]);
            else if (record->code == LONG_JUMP) until = t.state_at(static_cast<uint32_t>(d->target - d->image));
        }
        const Crossing64 crossing = {&from, false, number(d)};
        while (state > until && static_cast<size_t>(state) < t.steps.size()) {
            const Step &step = t.steps[static_cast<size_t>(state)];
            states[visited] = state = step.to; // first: what it calls may end up here again
            if (!step.kind) continue;
            const uint64_t object = frame + static_cast<uint64_t>(static_cast<int64_t>(step.object));
            const uint64_t arguments[] = {step.kind == 3 ? 0 : step.kind == 2 ? M64(object) : object, frame};
            GuestResult64 answer;
            guest_crossing64 = &crossing;
            if (!guest_try64(c, d->image + step.action, arguments, 2, &answer)) return;
        }
        return finish64(c, KEEP_LOOKING);
    }

    const auto within = [&](const Try &one) { return state >= one.low && state <= one.high && !(inside && (one.low <= inside->high || one.high > inside->catch_high)); };
    if (record->code != CPP_EXCEPTION && translator() && std::any_of(t.tries.begin(), t.tries.end(), within)) { // it may throw a C++ exception instead
        const uint64_t stack = c->rsp;
        auto *pointers = room<uint64_t[2]>(c);
        (*pointers)[0] = number(record), (*pointers)[1] = context;
        const uint64_t arguments[] = {record->code, number(pointers)};
        const Crossing64 crossing = {&from, false, 0};
        GuestResult64 ignored;
        guest_crossing64 = &crossing;
        if (!guest_try64(c, translator(), arguments, 2, &ignored)) return;
        c->rsp = stack;
    }
    for (const Try &one : t.tries) {
        if (!within(one)) continue;
        for (const Handler &h : one.handlers) {
            const uint64_t type = fits(d, h, record);
            if (!type) continue;
            hand_over(h, type, frame, record);
            Catching now = {0, visited, record->code == CPP_EXCEPTION ? record->count : 0, {}, false};
            if (now.count) std::memcpy(now.info, record->info, sizeof now.info);
            if (record->code == CPP_EXCEPTION && uncaught()) --uncaught();
            if (Catching *last = caught_now(); last && last->info[1] == now.info[1]) last->again = true; // thrown again: this block destroys it

            auto *leaving = room<Record64>(c);
            leaving->code = CONSOLIDATE, leaving->flags = NOT_CONTINUABLE, leaving->next = number(record), leaving->address = record->address;
            leaving->count = 15, leaving->info[3] = static_cast<uint32_t>(one.low);
            Context64 out;
            if (!unwind64(c, from, visited, 0, leaving, context, &out)) return;

            states[visited] = static_cast<size_t>(one.low) < t.steps.size() ? t.steps[static_cast<size_t>(one.low)].to : -1;
            Cpu64 at = *c;
            read_context64(&at, &out);
            const Crossing64 crossing = {&at, true, 0};
            const uint64_t arguments[] = {0, frame}, stack = now.stack = c->rsp;
            catching.push_back(now);
            GuestResult64 next;
            guest_crossing64 = &crossing;
            const bool ended = guest_try64(c, d->image + h.block, arguments, 2, &next);
            for (size_t i = catching.size(); i--;) {
                if (catching[i].stack != stack || catching[i].frame != visited) continue;
                now = catching[i];
                catching.erase(catching.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
            const Cpu64 left = *c;
            if (!now.again) c->rsp = stack, destroy(now.info);
            if (!ended) {
                *c = left; // something else was thrown in it
                return;
            }
            out.rip = h.next.empty() ? next.whole : d->image + h.next[std::min<size_t>(static_cast<size_t>(next.whole), h.next.size() - 1)];
            forget_frames64(c->rsp, out.r[RSP]);
            states.erase(visited);
            return read_context64(c, &out);
        }
    }
    if (t.never) guest_stop64("%s left a function that promised to throw none", describe64(record).c_str());
    finish64(c, KEEP_LOOKING);
}
static void raw___CxxFrameHandler3(Cpu64 *c) { frame_handler<false>(c); }
static void raw___CxxFrameHandler4(Cpu64 *c) { frame_handler<true>(c); }

static void raw__CxxThrowException(Cpu64 *c) // object, its types. Without them the one that was caught last goes on.
{
    uint64_t info[4] = {MAGIC, c->rcx, c->rdx, 0};
    if (!c->rdx) {
        const Catching *last = caught_now();
        if (!last || !last->count) guest_stop64("it threw the last exception again, and there is none");
        std::memcpy(info, last->info, sizeof info);
    } else if (int module = guest_module_at64(c->rdx); module >= 0) info[3] = guest_base64(static_cast<size_t>(module));
    ++uncaught();
    raise64(c, CPP_EXCEPTION, NOT_CONTINUABLE, info, 4);
}
void throw64(Cpu64 *c, uint64_t object, uint64_t thrown, uint64_t image)
{
    const uint64_t info[4] = {MAGIC, object, thrown, image};
    ++uncaught();
    raise64(c, CPP_EXCEPTION, NOT_CONTINUABLE, info, 4);
}
static uint64_t own__set_se_translator(uint64_t function) { return std::exchange(translator(), function); }

// No compiler calls unexpected() by itself, but a program may. Its function for it may throw. If it returns, the program ends.
static uint64_t &unexpected_handler() { return thread_own64<uint64_t, struct Unexpected>(); }
static uint64_t own_set_unexpected(uint64_t function) { return std::exchange(unexpected_handler(), function); }
static void raw_unexpected(Cpu64 *c)
{
    const Cpu64 from = *c;
    const Crossing64 crossing = {&from, false, 0};
    GuestResult64 ignored;
    guest_crossing64 = &crossing;
    if (unexpected_handler() && !guest_try64(c, unexpected_handler(), nullptr, 0, &ignored)) return;
    if (KnownCall64 end; bridge_known64(bridge_address64("terminate"), &end)) end.call(c, 0);
}
// The exception whose catch block runs, where std::current_exception looks for it.
static Record64 **own___current_exception()
{
    static thread_local Record64 record, *place;
    const Catching *last = caught_now();
    if (!last || !last->count) return place = nullptr, &place;
    record = {CPP_EXCEPTION, NOT_CONTINUABLE, 0, 0, last->count, 0, {}};
    std::memcpy(record.info, last->info, sizeof last->info);
    return place = &record, &place;
}
static void **own___current_exception_context() { static thread_local void *none; return &(none = nullptr); }
static int *own___processing_throw() { return &uncaught(); }
static uint64_t own___AdjustPointer(uint64_t object, uint64_t how) { return base_part(object, how); }
static int own___uncaught_exceptions() { return uncaught(); }
static bool own___uncaught_exception() { return uncaught() > 0; }

BRIDGE_TABLE64(guest_cpp_exceptions64) {
    RAW64(__CxxFrameHandler3), RAW64(__CxxFrameHandler4), RAW64(_CxxThrowException), OWN64(__uncaught_exceptions), OWN64(__current_exception), OWN64(__current_exception_context), OWN64(__processing_throw), OWN64(__AdjustPointer),
    OWN64(__uncaught_exception), OWN64(_set_se_translator), OWN64(set_unexpected), RAW64(unexpected),
    {"?_set_se_translator@@YAP6AXIPEAU_EXCEPTION_POINTERS@@@ZP6AXI0@Z@Z", automatic64<&own__set_se_translator>, reinterpret_cast<const void *>(&own__set_se_translator)},
    {"?set_unexpected@@YAP6AXXZP6AXXZ@Z", automatic64<&own_set_unexpected>, reinterpret_cast<const void *>(&own_set_unexpected)},
    {"?unexpected@@YAXXZ", raw64<&raw_unexpected>, reinterpret_cast<const void *>(&raw_unexpected)},
    {"__CxxFrameHandler", raw64<&raw___CxxFrameHandler3>, reinterpret_cast<const void *>(&raw___CxxFrameHandler3)}, {nullptr, nullptr, nullptr},
};
