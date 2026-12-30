/* Runs small pieces of code that a program writes while it runs, one instruction after another, until they reach converted code
 * again: the thunks that Delphi, C++Builder and ATL make for the procedures of their windows, GCC's trampolines for functions
 * inside functions, and the like. It knows the plain instructions for whole numbers, those of the x87, MMX and SSE, which copied
 * sound mixers are made of. Anything else ends the program with the place, the bytes and the instruction.
 *
 * Each instruction is read from memory when its turn comes, so code may change as often as it likes. Registers and flags stay in
 * c all the time, so an exception finds them as they are. interpret64.c includes this file for 64-bit programs.
 *
 * It behaves as one converted function: see ENTRY and what follows it in guest.h. */
#ifndef CONVERT_GUEST64_H
#include "runtime.h"

typedef uint32_t Word;
enum { WORD_SIZE = 4, WIDE = 0 };
#define FIRST c->eax
#define AT c->eip
#define TOP c->esp
#define THREAD c->teb /* what fs points to */
#define OTHER_SEGMENT 0x64
#define PLACE "0x%x"
#define SHOW(a) (a)
#define STOP guest_stop
#define CALL call_guest
#define RESUME guest_resume
#define GIVE_WAY guest_slice
#define FAULT_AT guest_fault_at
#define CAN_CALL guest_can_call
#define MAY_STEP guest_may_step
#define INTERPRET guest_interpret
#define IS_COPY guest_is_copy /* of a converted function, which runs instead */
#define STEPPING guest_is_stepping
#endif

#include <stdio.h>
#include <string.h>

typedef struct Step {
    Word at;             /* the next byte */
    Word segment;        /* added to an address in memory */
    int size;            /* of a number: 1, 2, 4 or 8 bytes */
    bool rex, short_address;
    uint8_t r, x, b;     /* REX's additions to the numbers of registers */
} Step;
typedef struct Place { int number; Word at; } Place; /* a register, or with a number below 0 a place in memory */

#define INLINE static inline __attribute__((always_inline))
INLINE Word *registers(Cpu *c) { return &FIRST; }

INLINE uint64_t load(Word at, int size)
{
    switch (size) {
    case 1: return M8(at);
    case 2: return M16(at);
    case 4: return M32(at);
    default: return M64(at);
    }
}
INLINE void store(Word at, int size, uint64_t value)
{
    switch (size) {
    case 1: M8(at) = (uint8_t)value; break;
    case 2: M16(at) = (uint16_t)value; break;
    case 4: M32(at) = (uint32_t)value; break;
    default: M64(at) = value;
    }
}
INLINE uint64_t signed_(uint64_t value, int size) /* with its sign in the bits above */
{
    switch (size) {
    case 1: return (uint64_t)(int8_t)value;
    case 2: return (uint64_t)(int16_t)value;
    case 4: return (uint64_t)(int32_t)value;
    default: return value;
    }
}
INLINE uint64_t get(Cpu *c, const Step *s, Place place, int size)
{
    if (place.number < 0) return load(place.at, size);
    if (size == 1 && !s->rex && place.number > 3) return (uint8_t)(registers(c)[place.number - 4] >> 8); /* ah, ch, dh, bh */
    const uint64_t value = registers(c)[place.number];
    return size == 1 ? (uint8_t)value : size == 2 ? (uint16_t)value : size == 4 ? (uint32_t)value : value;
}
INLINE void put(Cpu *c, const Step *s, Place place, int size, uint64_t value)
{
    if (place.number < 0) {
        store(place.at, size, value);
        return;
    }
    Word *r = &registers(c)[place.number];
    if (size == 1 && !s->rex && place.number > 3) r -= 4, *r = (Word)((*r & ~(Word)0xff00) | (uint8_t)value << 8);
    else if (size == 1) *r = (Word)((*r & ~(Word)0xff) | (uint8_t)value);
    else if (size == 2) *r = (Word)((*r & ~(Word)0xffff) | (uint16_t)value);
    else if (size == 4) *r = (uint32_t)value; /* which clears the upper half */
    else *r = (Word)value;
}
INLINE uint64_t next(Step *s, int size) /* a number in the instruction itself, with its sign */
{
    const uint64_t value = signed_(load(s->at, size), size);
    s->at += (Word)size;
    return value;
}

/* What the byte after the instruction names. behind: how many bytes still follow it and its address, because x64 counts some
 * addresses from the end of the instruction. */
INLINE Place operand(Cpu *c, Step *s, uint8_t byte, int behind)
{
    const int mode = byte >> 6, low = byte & 7;
    if (mode == 3) return (Place){low | s->b, 0};
    Word at = 0;
    bool from_end = false;
    int distance = mode == 1 ? 1 : mode == 2 ? 4 : 0;
    if (low == 4) {
        const uint8_t more = M8(s->at++);
        const int index = (more >> 3 & 7) | s->x, base = more & 7;
        if (index != 4) at += registers(c)[index] << (more >> 6);
        if (base == 5 && !mode) distance = 4;
        else at += registers(c)[base | s->b];
    } else if (low == 5 && !mode) {
        distance = 4, from_end = WIDE;
    } else {
        at += registers(c)[low | s->b];
    }
    if (distance) at += (Word)next(s, distance);
    if (from_end) at += s->at + (Word)behind;
    if (s->short_address) at = (uint32_t)at;
    return (Place){-1, at + s->segment};
}
INLINE Place middle(const Step *s, uint8_t byte) { return (Place){(byte >> 3 & 7) | s->r, 0}; }

/* The machine's operations are written for registers and flags in variables of these names. */
#define cf c->cf
#define zf c->zf
#define sf c->sf
#define of c->of
#define pr c->pr
#define df c->df
#if defined CONVERT_GUEST64_H
#define rax c->rax
#define rdx c->rdx
#define rbx c->rbx
#define rcx c->rcx
#define BIG(op, ...) (uint64_t)op(64, __VA_ARGS__)
#else
#define eax c->eax
#define edx c->edx
#define ebx c->ebx
#define ecx c->ecx
#define BIG(op, ...) 0
#endif
#define SIZED(op, size, ...) ((size) == 1 ? (uint64_t)op(8, __VA_ARGS__) : (size) == 2 ? (uint64_t)op(16, __VA_ARGS__) : (size) == 4 ? (uint64_t)op(32, __VA_ARGS__) : BIG(op, __VA_ARGS__))

INLINE uint64_t work(Cpu *c, int which, int size, uint64_t a, uint64_t b) /* add or adc sbb and sub xor cmp */
{
    switch (which) {
    case 0: return SIZED(ADD, size, a, b);
    case 1: return SIZED(OR, size, a, b);
    case 2: return SIZED(ADC, size, a, b);
    case 3: return SIZED(SBB, size, a, b);
    case 4: return SIZED(AND, size, a, b);
    case 6: return SIZED(XOR, size, a, b);
    default: return SIZED(SUB, size, a, b);
    }
}
INLINE uint64_t shift(Cpu *c, int which, int size, uint64_t a, uint32_t n)
{
    switch (which) {
    case 0: return SIZED(ROL, size, a, n);
    case 1: return SIZED(ROR, size, a, n);
    case 2: return SIZED(RCL, size, a, n);
    case 3: return SIZED(RCR, size, a, n);
    case 5: return SIZED(SHR, size, a, n);
    case 7: return SIZED(SAR, size, a, n);
    default: return SIZED(SHL, size, a, n);
    }
}
INLINE bool holds(const Cpu *c, int condition)
{
    bool yes;
    switch (condition >> 1) {
    case 0: yes = of; break;
    case 1: yes = cf; break;
    case 2: yes = zf; break;
    case 3: yes = cf | zf; break;
    case 4: yes = sf; break;
    case 5: yes = PF; break;
    case 6: yes = sf != of; break;
    default: yes = zf | (sf != of);
    }
    return yes != (condition & 1);
}
INLINE void push(Cpu *c, int size, uint64_t value)
{
    store(TOP - (Word)size, size, value); /* first, because it may fault */
    TOP -= (Word)size;
}
INLINE uint64_t pop(Cpu *c, int size)
{
    const uint64_t value = load(TOP, size);
    TOP += (Word)size;
    return value;
}
INLINE void set_flags(Cpu *c, uint32_t v) { cf = v & 1, pr = !(v >> 2 & 1), zf = v >> 6 & 1, sf = v >> 7 & 1, df = v >> 10 & 1, of = v >> 11 & 1; }

/* The end, for an instruction that is not known here. */
static const char *name_of(const uint8_t *code)
{
    static const struct { uint8_t byte; const char *name; } names[] = {
        {0x27, "daa"}, {0x2f, "das"}, {0x37, "aaa"}, {0x3f, "aas"}, {0x62, "bound"}, {0x63, "arpl"}, {0x6c, "insb"}, {0x6d, "insd"}, {0x6e, "outsb"},
        {0x6f, "outsd"}, {0x8c, "mov from a segment register"}, {0x8e, "mov to a segment register"}, {0x9a, "far call"}, {0xc4, "les"}, {0xc5, "lds"},
        {0xca, "far return"}, {0xcb, "far return"}, {0xcd, "int"}, {0xce, "into"}, {0xcf, "iret"}, {0xd4, "aam"}, {0xd5, "aad"}, {0xe4, "in"},
        {0xe5, "in"}, {0xe6, "out"}, {0xe7, "out"}, {0xea, "far jump"}, {0xec, "in"}, {0xed, "in"}, {0xee, "out"}, {0xef, "out"}, {0xf4, "hlt"},
        {0xfa, "cli"}, {0xfb, "sti"}};
    int i = 0;
    while (i < 14 && (code[i] == 0x66 || code[i] == 0x67 || code[i] == 0xf0 || code[i] == 0xf2 || code[i] == 0xf3 || code[i] == 0x64 || code[i] == 0x65 ||
                      code[i] == 0x26 || code[i] == 0x2e || code[i] == 0x36 || code[i] == 0x3e || (WIDE && code[i] >> 4 == 4))) ++i;
    if (code[i] == 0x0f) return code[i + 1] < 0x10 || (code[i + 1] & 0xf8) == 0x30 ? "a system instruction" : "an MMX or SSE instruction";
    if (code[i] >= 0xd8 && code[i] <= 0xdf) return "an x87 instruction";
    if (WIDE && (code[i] == 0xc4 || code[i] == 0xc5 || code[i] == 0x62)) return "an AVX instruction";
    for (size_t n = 0; n < sizeof names / sizeof *names; ++n) if (names[n].byte == code[i]) return names[n].name;
    return "not an instruction";
}
GUEST_NORETURN static __attribute__((noinline)) void unknown(Word at)
{
    char bytes[16 * 3 + 1] = "";
    uint8_t code[16] = {0};
    for (Word i = 0; i < 16; ++i) {
        if (i && !((at + i) & 0xfff) && !MAY_STEP(at + i)) break;
        code[i] = M8(at + i);
        snprintf(bytes + i * 3, 4, " %02x", code[i]);
    }
    STOP("the code at " PLACE " was not converted, and has an instruction that does not run step by step: %s (bytes%s)", SHOW(at), name_of(code), bytes);
}

/* Which place of the Mac's code this is in tells a fault that it happened here. */
extern const char stepping_begins __asm("section$start$__TEXT$__stepping"), stepping_ends __asm("section$end$__TEXT$__stepping");
bool STEPPING(uint64_t place) { return place - (uint64_t)&stepping_begins < (uint64_t)&stepping_ends - (uint64_t)&stepping_begins; }

#undef FAULT
#define FAULT(code) { FAULT_AT(c, code, begin); RESUME(c, entry, 0, 0); return; }
#define UNKNOWN unknown(begin)

/* MMX and SSE, as the converter has them: the cases are made from its own text by interpret_cases.py. False for one that is not
 * there. Like the rest it keeps nothing outside c, and lies where STEPPING looks for a fault. */
__attribute__((noinline, flatten, section("__TEXT,__stepping,regular,pure_instructions"))) static bool packed(Cpu *c, Step *s, uint8_t code, int before)
{
    int map = 0;
    if (code == 0x38 || code == 0x3a) map = code == 0x38 ? 1 : 2, code = M8(s->at++);
    const uint8_t m = M8(s->at++);
    const bool numbered = map == 2 || (!map && ((code >= 0x70 && code <= 0x73) || code == 0xc2 || (code >= 0xc4 && code <= 0xc6)));
    const Place place = operand(c, s, m, numbered);
    const int one = (m >> 3 & 7) | s->r, two = place.number;
    const Word at = place.at;
    const uint32_t number = numbered ? (uint8_t)next(s, 1) : 0;
    if (!map && code == 0xae && m >= 0xe8) return !before; /* lfence, mfence and sfence */
    switch (map << 10 | before << 8 | code) {
#ifdef CONVERT_GUEST64_H
#include "interpret_packed64.inc"
#else
#include "interpret_packed.inc"
#endif
    default: return false;
    }
    return true;
}
__attribute__((noinline, flatten, section("__TEXT,__stepping,regular,pure_instructions"))) static bool x87(Cpu *c, Step *s, uint8_t code) /* in the same way */
{
    const uint8_t m = M8(s->at++);
    const Place place = operand(c, s, m, 0);
    const int two = place.number < 0 ? place.number : place.number & 7;
    const Word at = place.at;
    switch ((code & 7) << 3 | (m >> 3 & 7)) {
#include "interpret_x87.inc"
    default: return false;
    }
    return true;
}
#define STEPS(target) (MAY_STEP(target) && !CAN_CALL(target))
#define FAR(target) ((Word)((target) - begin + 256) >= 512) /* a jump nearby is a loop or the like, not worth a look */
/* A jump: on in here, or into converted code, which then returns for this. Where nothing can be called it may be the return: the
 * stack is looked at only then, as the program itself does not read it in a jump. */
#define LEAP(target) do { const Word to_ = (Word)(target); if (STEPS(to_) && !(FAR(to_) && IS_COPY(to_))) { at = to_; if (to_ <= begin && --c->budget < 0) GIVE_WAY(c); } \
    else { if (TOP > entry || (!CAN_CALL(to_) && to_ == (Word)load(entry, WORD_SIZE))) AT = to_; else { c->frame = entry; CALL(c, to_); } return; } } while (0)

__attribute__((noinline, flatten, section("__TEXT,__stepping,regular,pure_instructions"))) void INTERPRET(Cpu *c, Word start)
{
    const Word entry = c->frame ? c->frame : TOP;
    Word slot = 0; /* where a call put its return address */
    c->frame = 0;
    for (Word at = start;;) {
        const Word begin = AT = at;
        Step s = {.at = at, .size = 4};
        int repeat = 0;
        bool narrow = false;
        uint8_t code;
        for (;; ) {
            code = M8(s.at++);
            if (code == 0x66) narrow = true;
            else if (code == 0x67 && WIDE) s.short_address = true;
            else if (code == 0xf2 || code == 0xf3) repeat = code;
            else if (code == OTHER_SEGMENT) s.segment = THREAD;
            else if (code != 0xf0 && code != 0x2e && code != 0x36 && code != 0x3e && code != 0x26) break;
            if (s.at - begin > 14) UNKNOWN;
        }
        if (WIDE && code >> 4 == 4) {
            s.rex = true, s.r = code << 1 & 8, s.x = code << 2 & 8, s.b = code << 3 & 8;
            if (code & 8) s.size = 8;
            code = M8(s.at++);
        }
        const int before = repeat == 0xf3 ? 3 : repeat ? 2 : narrow; /* which of its up to four meanings an MMX or SSE instruction has */
        narrow = narrow && s.size == 4;
        if (narrow) s.size = 2;
        const int size = s.size, stack = narrow ? 2 : WORD_SIZE, number = size == 8 ? 4 : size; /* of a register, a push, and a number in the instruction */
        const int part = code & 1 ? size : 1;                                              /* most instructions have a form for bytes, one below */
        const Place accumulator = {0, 0}, low = {(code & 7) | s.b, 0};
        uint8_t m;
        Place to;
        switch (code) {
        case 0x00: case 0x01: case 0x02: case 0x03: case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x20: case 0x21: case 0x22: case 0x23: case 0x28: case 0x29: case 0x2a: case 0x2b:
        case 0x30: case 0x31: case 0x32: case 0x33: case 0x38: case 0x39: case 0x3a: case 0x3b: {
            m = M8(s.at++);
            to = operand(c, &s, m, 0);
            Place from = middle(&s, m);
            if (code & 2) from = to, to = middle(&s, m);
            const uint64_t r = work(c, code >> 3, part, get(c, &s, to, part), get(c, &s, from, part));
            if (code >> 3 != 7) put(c, &s, to, part, r);
            break;
        }
        case 0x04: case 0x05: case 0x0c: case 0x0d: case 0x14: case 0x15: case 0x1c: case 0x1d: case 0x24: case 0x25: case 0x2c: case 0x2d:
        case 0x34: case 0x35: case 0x3c: case 0x3d: {
            const uint64_t r = work(c, code >> 3, part, get(c, &s, accumulator, part), next(&s, part == 1 ? 1 : number));
            if (code >> 3 != 7) put(c, &s, accumulator, part, r);
            break;
        }
#ifndef CONVERT_GUEST64_H
        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: {
            const uint32_t keep = cf;
            const uint64_t r = work(c, code & 8 ? 5 : 0, size, get(c, &s, low, size), 1);
            cf = keep;
            put(c, &s, low, size, r);
            break;
        }
        case 0x60: {
            const uint32_t old = TOP;
            if (size != 4) UNKNOWN;
            for (int i = 0; i < 8; ++i) M32(old - 4 - 4 * (uint32_t)i) = registers(c)[i];
            TOP = old - 32;
            break;
        }
        case 0x61: {
            const uint32_t old = TOP;
            if (size != 4) UNKNOWN;
            for (int i = 0; i < 8; ++i) if (i != 4) registers(c)[i] = M32(old + 28 - 4 * (uint32_t)i);
            TOP = old + 32;
            break;
        }
#else
        case 0x63: {
            m = M8(s.at++);
            const Place from = operand(c, &s, m, 0);
            put(c, &s, middle(&s, m), size, signed_(get(c, &s, from, 4), 4));
            break;
        }
#endif
        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: push(c, stack, get(c, &s, low, stack)); break;
        case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: {
            const uint64_t v = pop(c, stack);
            put(c, &s, low, stack, v);
            break;
        }
        case 0x68: push(c, stack, next(&s, narrow ? 2 : 4)); break;
        case 0x6a: push(c, stack, next(&s, 1)); break;
        case 0x69: case 0x6b: {
            const int bytes = code == 0x6b ? 1 : number;
            m = M8(s.at++);
            const Place from = operand(c, &s, m, bytes);
            const __int128 r = (__int128)(int64_t)signed_(get(c, &s, from, size), size) * (int64_t)next(&s, bytes);
            cf = of = r != (int64_t)signed_((uint64_t)r, size);
            put(c, &s, middle(&s, m), size, (uint64_t)r);
            break;
        }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: {
            const uint64_t by = next(&s, 1);
            if (!holds(c, code & 15)) break;
            LEAP(s.at + (Word)by);
            continue;
        }
        case 0x80: case 0x81: case 0x82: case 0x83: { /* 82 is 80 over again */
            const int bytes = code == 0x81 ? number : 1;
            m = M8(s.at++);
            to = operand(c, &s, m, bytes);
            const uint64_t r = work(c, m >> 3 & 7, part, get(c, &s, to, part), next(&s, bytes));
            if ((m >> 3 & 7) != 7) put(c, &s, to, part, r);
            break;
        }
        case 0x84: case 0x85:
            m = M8(s.at++);
            to = operand(c, &s, m, 0);
            work(c, 4, part, get(c, &s, to, part), get(c, &s, middle(&s, m), part));
            break;
        case 0x86: case 0x87: {
            m = M8(s.at++);
            to = operand(c, &s, m, 0);
            const uint64_t a = get(c, &s, to, part), b = get(c, &s, middle(&s, m), part);
            put(c, &s, to, part, b);
            put(c, &s, middle(&s, m), part, a);
            break;
        }
        case 0x88: case 0x89:
            m = M8(s.at++);
            to = operand(c, &s, m, 0);
            put(c, &s, to, part, get(c, &s, middle(&s, m), part));
            break;
        case 0x8a: case 0x8b: {
            m = M8(s.at++);
            const Place from = operand(c, &s, m, 0);
            put(c, &s, middle(&s, m), part, get(c, &s, from, part));
            break;
        }
        case 0x8d:
            m = M8(s.at++);
            s.segment = 0;
            to = operand(c, &s, m, 0);
            if (to.number >= 0) UNKNOWN;
            put(c, &s, middle(&s, m), size, to.at);
            break;
        case 0x8f: {
            m = M8(s.at++);
            const uint64_t v = load(TOP, stack);
            TOP += (Word)stack; /* an address with the stack pointer in it is worked out after the pop */
            to = operand(c, &s, m, 0);
            put(c, &s, to, stack, v);
            break;
        }
        case 0x90: if (!s.b) break; /* nop and pause; fall through */
        case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
            const uint64_t a = get(c, &s, accumulator, size), b = get(c, &s, low, size);
            put(c, &s, accumulator, size, b);
            put(c, &s, low, size, a);
            break;
        }
        case 0x98: put(c, &s, accumulator, size, signed_(get(c, &s, accumulator, size / 2), size / 2)); break;
        case 0x99: put(c, &s, (Place){2, 0}, size, signed_(get(c, &s, accumulator, size), size) >> 63 ? ~0ull : 0); break;
        case 0x9b: break;
        case 0x9c: push(c, stack, FLAGS); break;
        case 0x9d: {
            const uint32_t v = (uint32_t)pop(c, stack);
            set_flags(c, v);
            if (!narrow) c->kept_flags = v & 0x240000;
            break;
        }
        case 0x9e: {
            const uint32_t v = (uint32_t)(registers(c)[0] >> 8), old = of, down = df;
            set_flags(c, v);
            of = old, df = down;
            break;
        }
        case 0x9f: registers(c)[0] = (Word)((registers(c)[0] & ~(Word)0xff00) | (FLAGS & 0xd7u) << 8); break;
        case 0xa0: case 0xa1: case 0xa2: case 0xa3: {
            const Word where = (Word)load(s.at, WORD_SIZE) + s.segment;
            if (s.short_address) UNKNOWN;
            s.at += WORD_SIZE;
            if (code & 2) store(where, part, get(c, &s, accumulator, part));
            else put(c, &s, accumulator, part, load(where, part));
            break;
        }
        case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: {
            Word *r = registers(c);
            const Word by = df ? (Word)-part : (Word)part;
            const int kind = code & 0xfe;
            if (s.short_address) UNKNOWN;
            while (!repeat || r[1]) {
                const uint64_t from = kind == 0xaa || kind == 0xae ? get(c, &s, accumulator, part) : load(r[6] + s.segment, part);
                if (kind == 0xa4 || kind == 0xaa) store(r[7], part, from);
                else if (kind == 0xac) put(c, &s, accumulator, part, from);
                else work(c, 7, part, from, load(r[7], part));
                if (kind != 0xaa && kind != 0xae) r[6] += by;
                if (kind != 0xac) r[7] += by;
                if (!repeat) break;
                --r[1];
                if ((kind == 0xa6 || kind == 0xae) && zf != (repeat == 0xf3)) break;
            }
            break;
        }
        case 0xa8: case 0xa9: work(c, 4, part, get(c, &s, accumulator, part), next(&s, part == 1 ? 1 : number)); break;
        case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: put(c, &s, low, 1, next(&s, 1)); break;
        case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: put(c, &s, low, size, next(&s, size)); break;
        case 0xc0: case 0xc1: case 0xd0: case 0xd1: case 0xd2: case 0xd3: {
            m = M8(s.at++);
            to = operand(c, &s, m, code < 0xd0);
            const uint32_t n = code < 0xd0 ? (uint8_t)next(&s, 1) : code < 0xd2 ? 1 : (uint8_t)registers(c)[1];
            put(c, &s, to, part, shift(c, m >> 3 & 7, part, get(c, &s, to, part), n));
            break;
        }
        case 0xc2: case 0xc3: {
            const Word more = code == 0xc2 ? (uint16_t)next(&s, 2) : 0;
            if (narrow) UNKNOWN;
            const Word back = (Word)load(TOP, WORD_SIZE);
            TOP += WORD_SIZE + more;
            if (TOP > entry || !STEPS(back)) { /* who called this sees where it went */
                AT = back;
                return;
            }
            at = back;
            continue;
        }
        case 0xc6: case 0xc7: {
            const int bytes = part == 1 ? 1 : number;
            m = M8(s.at++);
            if (m >> 3 & 7) UNKNOWN;
            to = operand(c, &s, m, bytes);
            put(c, &s, to, part, next(&s, bytes));
            break;
        }
        case 0xc8: {
            const Word room = (uint16_t)next(&s, 2);
            if (next(&s, 1) || narrow) UNKNOWN;
            push(c, WORD_SIZE, registers(c)[5]);
            registers(c)[5] = TOP;
            TOP -= room;
            break;
        }
        case 0xc9: {
            const Word old = registers(c)[5], v = (Word)load(old, WORD_SIZE);
            if (narrow) UNKNOWN;
            registers(c)[5] = v, TOP = old + WORD_SIZE;
            break;
        }
        case 0xcc: FAULT(0x80000003u);
#ifndef CONVERT_GUEST64_H
        case 0xd7: put(c, &s, accumulator, 1, M8(registers(c)[3] + s.segment + (uint8_t)registers(c)[0])); break;
#endif
        case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf:
            if (code == 0xdf && M8(s.at) == 0xe0) ++s.at, put(c, &s, accumulator, 2, FSW);
            else if (!x87(c, &s, code)) UNKNOWN;
            break;
        case 0xe0: case 0xe1: case 0xe2: case 0xe3: {
            const uint64_t by = next(&s, 1);
            Word *count = &registers(c)[1];
            if (s.short_address) UNKNOWN;
            if (code == 0xe3 ? *count != 0 : (--*count == 0 || (code != 0xe2 && zf != (code & 1)))) break;
            LEAP(s.at + (Word)by);
            continue;
        }
        case 0xe8: {
            const Word by = (Word)next(&s, 4), target = s.at + by;
            if (narrow) UNKNOWN;
            push(c, WORD_SIZE, s.at);
            if (STEPS(target) && !IS_COPY(target)) {
                at = target;
                continue;
            }
            slot = TOP;
            CALL(c, target);
            goto called;
        }
        case 0xe9: case 0xeb: {
            const Word by = (Word)next(&s, code == 0xe9 ? 4 : 1);
            if (narrow) UNKNOWN;
            LEAP(s.at + by);
            continue;
        }
        case 0xf5: cf = !cf; break;
        case 0xf6: case 0xf7: {
            m = M8(s.at++);
            const int which = m >> 3 & 7;
            to = operand(c, &s, m, which > 1 ? 0 : part == 1 ? 1 : number);
            const uint64_t v = get(c, &s, to, part);
            if (which < 2) {
                work(c, 4, part, v, next(&s, part == 1 ? 1 : number));
            } else if (which == 2) {
                put(c, &s, to, part, ~v);
            } else if (which == 3) {
                put(c, &s, to, part, work(c, 5, part, 0, v));
            } else {
#ifdef CONVERT_GUEST64_H
                if (part == 8) {
                    if (which == 4) MUL64(v);
                    else if (which == 5) IMUL64(v);
                    else if (which == 6) DIV64(v);
                    else IDIV64(v);
                } else
#endif
                switch (which * 8 + part) {
                case 33: MUL8(v); break;
                case 34: MUL16(v); break;
                case 36: MUL32((uint32_t)v); break;
                case 41: IMUL8(v); break;
                case 42: IMUL16(v); break;
                case 44: IMUL32(v); break;
                case 49: DIV8(v); break;
                case 50: DIV16(v); break;
                case 52: DIV32((uint32_t)v); break;
                case 57: IDIV8(v); break;
                case 58: IDIV16(v); break;
                default: IDIV32(v);
                }
            }
            break;
        }
        case 0xf8: cf = 0; break;
        case 0xf9: cf = 1; break;
        case 0xfc: df = 0; break;
        case 0xfd: df = 1; break;
        case 0xfe: case 0xff: {
            m = M8(s.at++);
            const int which = m >> 3 & 7;
            to = operand(c, &s, m, 0);
            if (which < 2) {
                const uint32_t keep = cf;
                const uint64_t r = work(c, which ? 5 : 0, part, get(c, &s, to, part), 1);
                cf = keep;
                put(c, &s, to, part, r);
            } else if (code == 0xff && which == 6) {
                push(c, stack, get(c, &s, to, stack));
            } else if (code == 0xff && (which == 2 || which == 4) && !narrow) {
                const Word target = (Word)get(c, &s, to, WORD_SIZE);
                if (which == 4) {
                    LEAP(target);
                    continue;
                }
                push(c, WORD_SIZE, s.at);
                if (STEPS(target) && !IS_COPY(target)) {
                    at = target;
                    continue;
                }
                slot = TOP;
                CALL(c, target);
                goto called;
            } else UNKNOWN;
            break;
        }
        case 0x0f: {
            code = M8(s.at++);
            const Place chosen = {(code & 7) | s.b, 0};
            switch (code) {
            case 0x0b: FAULT(0xc000001du);
            case 0x0d: case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f: /* hints */
                m = M8(s.at++);
                operand(c, &s, m, 0);
                break;
            case 0x77: break; /* emms: numbers of the x87 and MMX registers have places of their own here */
            case 0x31: RDTSC(); break;
            case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
            case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: {
                m = M8(s.at++);
                const Place from = operand(c, &s, m, 0);
                const uint64_t v = get(c, &s, from, size);
                put(c, &s, middle(&s, m), size, holds(c, code & 15) ? v : get(c, &s, middle(&s, m), size));
                break;
            }
            case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87:
            case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: {
                const Word by = (Word)next(&s, 4);
                if (narrow) UNKNOWN;
                if (!holds(c, code & 15)) break;
                LEAP(s.at + by);
                continue;
            }
            case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
            case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f:
                m = M8(s.at++);
                to = operand(c, &s, m, 0);
                put(c, &s, to, 1, holds(c, code & 15));
                break;
            case 0xa2: CPUID(); break;
            case 0xa3: case 0xab: case 0xb3: case 0xbb: case 0xba: { /* bt bts btr btc */
                m = M8(s.at++);
                const bool fixed = code == 0xba;
                const int which = fixed ? m >> 3 & 7 : (code >> 3 & 7);
                if (fixed && which < 4) UNKNOWN;
                to = operand(c, &s, m, fixed);
                const int64_t n = fixed ? (int64_t)(uint8_t)next(&s, 1) : (int64_t)signed_(get(c, &s, middle(&s, m), size), size);
                if (to.number < 0 && !fixed) to.at += (Word)((n >> (size == 8 ? 6 : size == 4 ? 5 : 4)) * size); /* it may lie further on */
                const uint64_t v = get(c, &s, to, size), bit = 1ull << (n & (size * 8 - 1));
                cf = (v & bit) != 0;
                if (which & 3) put(c, &s, to, size, (which & 3) == 1 ? v | bit : (which & 3) == 2 ? v & ~bit : v ^ bit);
                break;
            }
            case 0xa4: case 0xa5: case 0xac: case 0xad: {
                m = M8(s.at++);
                to = operand(c, &s, m, !(code & 1));
                const uint32_t n = code & 1 ? (uint8_t)registers(c)[1] : (uint8_t)next(&s, 1);
                const uint64_t a = get(c, &s, to, size), b = get(c, &s, middle(&s, m), size);
                if (size == 2) UNKNOWN;
#ifdef CONVERT_GUEST64_H
                put(c, &s, to, size, size == 8 ? (code & 8 ? SHRD(64, a, b, n) : SHLD(64, a, b, n)) : code & 8 ? SHRD(32, a, b, n) : SHLD(32, a, b, n));
#else
                put(c, &s, to, size, code & 8 ? SHRD((uint32_t)a, (uint32_t)b, n) : SHLD((uint32_t)a, (uint32_t)b, n));
#endif
                break;
            }
            case 0xaf: {
                m = M8(s.at++);
                const Place from = operand(c, &s, m, 0);
                const __int128 r = (__int128)(int64_t)signed_(get(c, &s, from, size), size) * (int64_t)signed_(get(c, &s, middle(&s, m), size), size);
                cf = of = r != (int64_t)signed_((uint64_t)r, size);
                put(c, &s, middle(&s, m), size, (uint64_t)r);
                break;
            }
            case 0xb0: case 0xb1: {
                const int bytes = code & 1 ? size : 1;
                m = M8(s.at++);
                to = operand(c, &s, m, 0);
                const uint64_t v = get(c, &s, to, bytes), n = get(c, &s, middle(&s, m), bytes);
                work(c, 7, bytes, get(c, &s, accumulator, bytes), v);
                if (zf) put(c, &s, to, bytes, n);
                else {
                    if (to.number >= 0) put(c, &s, to, bytes, v); /* written either way, so its upper half is cleared */
                    put(c, &s, accumulator, bytes, v);
                }
                break;
            }
            case 0xb6: case 0xb7: case 0xbe: case 0xbf: {
                const int bytes = code & 1 ? 2 : 1;
                m = M8(s.at++);
                const Place from = operand(c, &s, m, 0);
                const uint64_t v = get(c, &s, from, bytes);
                put(c, &s, middle(&s, m), size, code & 8 ? signed_(v, bytes) : v);
                break;
            }
            case 0xb8: case 0xbc: case 0xbd: {
                if (repeat == 0xf2 || (code == 0xb8 && !repeat) || (code == 0xbd && repeat && !WIDE)) UNKNOWN; /* cpuid tells of lzcnt only in 64 bits */
                m = M8(s.at++);
                const Place from = operand(c, &s, m, 0);
                const uint64_t v = get(c, &s, from, size);
                if (repeat) { /* popcnt, tzcnt and lzcnt */
                    const uint32_t bits = (uint32_t)size * 8;
                    const uint32_t n = code == 0xb8 ? (uint32_t)__builtin_popcountll(v) : !v ? bits
                        : code == 0xbc ? (uint32_t)__builtin_ctzll(v) : (uint32_t)__builtin_clzll(v) - (64 - bits);
                    put(c, &s, middle(&s, m), size, n);
                    if (code == 0xb8) cf = of = sf = 0, pr = 1, zf = !v;
                    else cf = !v, zf = !n;
                    break;
                }
                zf = !v;
                if (v) put(c, &s, middle(&s, m), size, code & 1 ? 63u - (uint32_t)__builtin_clzll(v) : (uint32_t)__builtin_ctzll(v));
                break;
            }
            case 0xc0: case 0xc1: {
                const int bytes = code & 1 ? size : 1;
                m = M8(s.at++);
                to = operand(c, &s, m, 0);
                const uint64_t a = get(c, &s, to, bytes), b = get(c, &s, middle(&s, m), bytes), r = work(c, 0, bytes, a, b);
                if (to.number < 0) put(c, &s, to, bytes, r); /* memory first: the register may be part of its address */
                put(c, &s, middle(&s, m), bytes, a);
                if (to.number >= 0) put(c, &s, to, bytes, r);
                break;
            }
            case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: {
                const uint64_t v = get(c, &s, chosen, size);
                put(c, &s, chosen, size, size == 8 ? __builtin_bswap64(v) : __builtin_bswap32((uint32_t)v));
                break;
            }
            default:
                if (!packed(c, &s, code, before)) UNKNOWN;
            }
            break;
        }
        default: UNKNOWN;
        }
        at = s.at;
        continue;
called:
        if (AT != s.at || TOP > entry) {
            RESUME(c, entry, s.at, slot);
            if (AT != s.at || TOP > entry) return;
        }
        at = s.at;
    }
}
