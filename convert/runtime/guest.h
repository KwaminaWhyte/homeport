/* The converted program's machine: its registers, its 4 GB of memory, and the operations its code uses. */
#ifndef CONVERT_GUEST_H
#define CONVERT_GUEST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#define GUEST_NORETURN [[noreturn]]
#else
#define GUEST_NORETURN _Noreturn
#endif

typedef union Xmm {
    uint8_t b[16];
    uint16_t w[8];
    uint32_t d[4];
    uint64_t q[2];
    float f[4];
    double g[2];
} Xmm;
typedef struct Cpu {
    uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi, cf, zf, sf, of, pr, df;
    /* x87: a ring of eight numbers, kept as double, the precision Microsoft's C library sets. */
    uint32_t top, fcw, fsw, mxcsr;
    uint32_t kept_flags; /* AC and ID, bits 18 and 21. That they can be changed tells a program which processor it has. */
    double st[8];
    Xmm x[8];
    uint64_t mm[8];   /* MMX registers */
    uint32_t eip;     /* where the last return went, or where an exception or longjmp goes */
    uint32_t teb;     /* the thread's own block, what fs points to */
    uint32_t frame;   /* set for code entered halfway into a function: the entry of the function it belongs to */
    uint32_t resumed; /* see guest_resume */
    int32_t budget;
    uint32_t pauses, looked_from, looked_with[8]; /* waiting by going round and round: see threads.cpp */
    uint64_t paused_at;
} Cpu;
typedef struct GuestFunction { uint32_t address; void (*run)(Cpu *c); } GuestFunction;
typedef struct GuestImport { uint32_t slot; const char *library, *name; } GuestImport;
/* An import already linked to code or data in a converted DLL, rather than to a kit bridge. */
typedef struct GuestLinkedImport { uint32_t slot, address; } GuestLinkedImport;
/* A DLL converted with its program and mapped at its own preferred base.
 * The TLS fields hold absolute addresses in the mapped image; tls_index is 0 when it has no TLS directory. */
typedef struct GuestModule {
    const char *name;
    uint32_t base;
    const unsigned char *data;
    uint32_t size, entry;
    int startup;
    const uint32_t *deps;
    uint32_t dep_count;
    uint32_t tls_data, tls_size, tls_zeros, tls_index;
    const uint32_t *tls_callbacks; /* null-terminated callback addresses */
} GuestModule;
/* A DLL of the game that is not in here, and what GetLastError says after LoadLibrary for it. */
typedef struct GuestLeftOut { const char *library; uint32_t error; } GuestLeftOut;

extern const GuestLeftOut guest_left_out[]; /* ended by one without a name */
extern const GuestFunction guest_functions[];
extern const uint32_t guest_movable[]; /* see movable.py */
extern const GuestImport guest_imports[];
extern const GuestLinkedImport guest_linked_imports[];
extern const GuestModule guest_modules[];
extern const size_t guest_function_count, guest_import_count, guest_linked_import_count, guest_module_count;
extern const uint32_t guest_base, guest_entry, guest_tls[4], guest_tls_callbacks[];
/* guest_tls_callbacks ends with the synthetic address 1, which calls guest_thread_notifications. */

/* The program's address 0 is here. Its first 64 KB and everything it never asked for stay unmapped,
 * so a bad pointer stops the program as it would on Windows. */
#define GUEST_MEMORY ((uint8_t *)0x200000000000)
#define TEB (c->teb)

typedef uint8_t __attribute__((may_alias)) guest_u8;
typedef uint16_t __attribute__((may_alias, aligned(1))) guest_u16;
typedef uint32_t __attribute__((may_alias, aligned(1))) guest_u32;
#define M8(a) (*(guest_u8 *)(GUEST_MEMORY + (uint32_t)(a)))
#define MV32(a) (*(volatile guest_u32 *)(GUEST_MEMORY + (uint32_t)(a))) /* kept in order, for exception handlers to read */
#define M16(a) (*(guest_u16 *)(GUEST_MEMORY + (uint32_t)(a)))
#define M32(a) (*(guest_u32 *)(GUEST_MEMORY + (uint32_t)(a)))
typedef uint64_t __attribute__((may_alias, aligned(1))) guest_u64;
typedef float __attribute__((may_alias, aligned(1))) guest_f32;
typedef double __attribute__((may_alias, aligned(1))) guest_f64;
typedef Xmm __attribute__((may_alias, aligned(1))) guest_xmm;
#define M64(a) (*(guest_u64 *)(GUEST_MEMORY + (uint32_t)(a)))
/* A far pointer read: 32-bit offset then 16-bit selector; the conversion keeps the offset. */
static inline uint64_t guest_read48(uint32_t a) { uint64_t v = 0; __builtin_memcpy(&v, GUEST_MEMORY + a, 6); return v; }
#define M48(a) guest_read48((uint32_t)(a))
#define MF32(a) (*(guest_f32 *)(GUEST_MEMORY + (uint32_t)(a)))
#define MF64(a) (*(guest_f64 *)(GUEST_MEMORY + (uint32_t)(a)))
#define MX(a) (*(guest_xmm *)(GUEST_MEMORY + (uint32_t)(a)))

void call_guest(Cpu *c, uint32_t address);
void missing(Cpu *c, uint32_t address); /* code that was not converted */
GUEST_NORETURN void unsupported(uint32_t address, const char *what);
void guest_resume(Cpu *c, uint32_t entry, uint32_t expected, uint32_t slot);
void guest_slice(Cpu *c);
void guest_look(Cpu *c, uint32_t loop);
void guest_pause(Cpu *c);
void guest_fault(Cpu *c, uint32_t code);
void guest_end(uint32_t why); /* the instruction that ends a program at once */

double fpu_round_slowly(const Cpu *c, double value);
/* As the x87 control word asks. Nearly every program keeps to the nearest whole number. */
static inline double fpu_round(const Cpu *c, double value)
{
    return __builtin_expect(c->fcw & 0xc00u, 0) ? fpu_round_slowly(c, value) : __builtin_roundeven(value);
}
/* x87 arithmetic rounds its result to the precision the control word selects: 24, 53 or 64 bits. The empty instruction
 * keeps the compiler from working out the short number every time, only to throw it away. */
#define SHORTEN(v) do { (v) = (double)(float)(v); __asm__("" : "+w"(v)); } while (0)
static inline double fpu_precision(const Cpu *c, double value)
{
    if (__builtin_expect(!(c->fcw & 0x300u), 0)) SHORTEN(value);
    return value;
}
double sse_round(const Cpu *c, double value); /* and as the SSE one asks */
/* The two quick estimates count numbers too small for the usual form as 0, coming and going. */
#define TINY(v) (__builtin_fabsf(v) < 0x1p-126f)
static inline float sse_rcp(float v)
{
    float r = 1.0f / v;
    return TINY(v) ? __builtin_copysignf(__builtin_inff(), v) : TINY(r) ? __builtin_copysignf(0, v) : r;
}
static inline float sse_rsqrt(float v) { return TINY(v) ? __builtin_copysignf(__builtin_inff(), v) : 1.0f / __builtin_sqrtf(v); }
int64_t fpu_int(double value, int bits); /* out of range gives the lowest number, as the processor does */
double fpu_load80(uint32_t address);
void fpu_store80(uint32_t address, double value);
double fpu_load_bcd(uint32_t address);
void fpu_store_bcd(const Cpu *c, uint32_t address, double value);
void fpu_load_env(Cpu *c, uint32_t address);
void fpu_store_env(const Cpu *c, uint32_t address);
void fpu_save(Cpu *c, uint32_t address); /* and starts afresh, as fnsave does */
void fpu_restore(Cpu *c, uint32_t address);
void guest_cpuid(uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx);
uint64_t guest_ticks(void);

#ifdef __cplusplus
}
#endif

/* Calls store and load only the flags that flags.py found to be read on the other side, a bit for each in `read`. */
#define LOAD_REGISTERS (eax=c->eax, ecx=c->ecx, edx=c->edx, ebx=c->ebx, esp=c->esp, ebp=c->ebp, esi=c->esi, edi=c->edi, df=c->df)
#define LOAD_BACK(read) (LOAD_REGISTERS, cf = (read) & 1 ? c->cf : 0, zf = (read) & 2 ? c->zf : 0, sf = (read) & 4 ? c->sf : 0, \
    of = (read) & 8 ? c->of : 0, pr = (read) & 16 ? c->pr : 0)
#define LOAD(read) uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi, cf, zf, sf, of, pr, df; LOAD_BACK(read); \
    (void)cf, (void)zf, (void)sf, (void)of, (void)pr, (void)df
#define SAVE_REGISTERS (c->eax=eax, c->ecx=ecx, c->edx=edx, c->ebx=ebx, c->esp=esp, c->ebp=ebp, c->esi=esi, c->edi=edi, c->df=df)
#define SAVE_FOR(read) do { SAVE_REGISTERS; if ((read) & 1) c->cf = cf; if ((read) & 2) c->zf = zf; if ((read) & 4) c->sf = sf; \
    if ((read) & 8) c->of = of; if ((read) & 16) c->pr = pr; } while (0)
#define SAVE SAVE_FOR(31)
/* Every function returns to C's caller and notes where the program itself returned to. When that is not the place
 * the call was made from, an exception, longjmp or a jump by return is on its way to an outer function: each call
 * returns until one owns that part of the stack. entry is the stack pointer a function started with. */
#define ENTRY(read, returned, jumped) enum { RETURNED = returned, JUMPED = jumped }; \
    const uint32_t entry = c->frame ? c->frame : c->esp; c->frame = 0; LOAD(read)
#define RETURN(n) do { c->eip = M32(esp); esp += 4 + (n); SAVE_FOR(RETURNED); return; } while (0)
#define STRAY(r) __builtin_expect((c->eip != (r)) | (c->esp > entry), 0)
#define CALLED(r, read) do { if (STRAY(r)) { guest_resume(c, entry, r, esp); if (STRAY(r)) return; } LOAD_BACK(read); } while (0)
/* A jump out of the function. One to its own return address is its return, also when it leaves the stack lower than it was, as
 * GCC's _alloca does. */
#define JUMP(t) do { uint32_t to_ = (t); SAVE_FOR(JUMPED); if (esp > entry || to_ == M32(entry)) c->eip = to_; else { c->frame = entry; call_guest(c, to_); } return; } while (0)
#define GO(f, read) do { SAVE_FOR(read); c->frame = entry; f(c); return; } while (0)
#define SET_STACK(start, v) do { uint32_t to_ = (v); if (to_ > entry) { esp = to_; c->eip = (start); SAVE; return; } esp = to_; } while (0)
/* The program's threads take turns. A loop gives way after many rounds. */
#define LOOP do { if (__builtin_expect(--c->budget < 0, 0)) { SAVE_REGISTERS; guest_slice(c); LOAD_REGISTERS; } } while (0)
/* The same for a loop that changes no memory and calls nothing. It may be waiting for another thread. */
#define LOOK(loop) do { if (__builtin_expect(--c->budget < 0, 0)) { SAVE_REGISTERS; guest_look(c, loop); LOAD_REGISTERS; } } while (0)
/* The processor's hint that the program waits in a loop. */
#define PAUSE do { if (__builtin_expect(++c->pauses >= 64, 0)) { SAVE_REGISTERS; guest_pause(c); LOAD_REGISTERS; } } while (0)
#define FAULT(code) { SAVE; guest_fault(c, code); guest_resume(c, entry, 0, 0); return; }
#define PUSH(v) do { uint32_t pushed = (v); esp -= 4; M32(esp) = pushed; } while (0)
#define POP(r) do { uint32_t popped = M32(esp); esp += 4; (r) = popped; } while (0)

/* pr keeps the low byte of the last result: its parity is only worked out when asked for. */
#define PF (!(__builtin_popcount(pr & 0xffu) & 1))
#define FLAGS (cf | 2u | (uint32_t)PF << 2 | zf << 6 | sf << 7 | 0x200u | df << 10 | of << 11 | c->kept_flags)
#define UINT_(bits) uint##bits##_t
#define RESULT(bits, r) (zf = !(UINT_(bits))(r), sf = (uint32_t)((UINT_(bits))(r) >> (bits - 1)), pr = (uint8_t)(r))

#define ADD(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), r_ = (UINT_(bits))(a_ + b_); \
    cf = r_ < a_; of = (uint32_t)((UINT_(bits))((a_ ^ r_) & (b_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define SUB(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), r_ = (UINT_(bits))(a_ - b_); \
    cf = a_ < b_; of = (uint32_t)((UINT_(bits))((a_ ^ b_) & (a_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define ADC(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y); uint64_t w_ = (uint64_t)a_ + b_ + cf; \
    UINT_(bits) r_ = (UINT_(bits))w_; cf = (uint32_t)(w_ >> bits & 1); \
    of = (uint32_t)((UINT_(bits))((a_ ^ r_) & (b_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define SBB(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y); uint64_t w_ = (uint64_t)a_ - b_ - cf; \
    UINT_(bits) r_ = (UINT_(bits))w_; cf = (uint32_t)(w_ >> 63); \
    of = (uint32_t)((UINT_(bits))((a_ ^ b_) & (a_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define LOGIC(bits, e) __extension__({ UINT_(bits) r_ = (UINT_(bits))(e); cf = of = 0; RESULT(bits, r_); r_; })
#define AND(bits, x, y) LOGIC(bits, (x) & (y))
#define OR(bits, x, y) LOGIC(bits, (x) | (y))
#define XOR(bits, x, y) LOGIC(bits, (x) ^ (y))

/* Shifts by zero leave every flag alone. */
#define SHL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = (n) & 31; if (n_) { \
    uint64_t w_ = (uint64_t)a_ << n_; a_ = (UINT_(bits))w_; cf = (uint32_t)(w_ >> bits & 1); of = cf ^ (uint32_t)(a_ >> (bits - 1)); RESULT(bits, a_); } a_; })
#define SHR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = (n) & 31; if (n_) { \
    of = (uint32_t)(a_ >> (bits - 1)); cf = (uint32_t)((uint64_t)a_ >> (n_ - 1) & 1); a_ = (UINT_(bits))((uint64_t)a_ >> n_); RESULT(bits, a_); } a_; })
#define SAR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = (n) & 31; if (n_) { \
    int64_t w_ = (int##bits##_t)a_; cf = (uint32_t)(w_ >> (n_ - 1) & 1); of = 0; a_ = (UINT_(bits))(w_ >> n_); RESULT(bits, a_); } a_; })
#define ROL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = (n) & 31, k_ = n_ % bits; if (n_) { \
    if (k_) a_ = (UINT_(bits))(a_ << k_ | a_ >> (bits - k_)); cf = a_ & 1; of = cf ^ (uint32_t)(a_ >> (bits - 1)); } a_; })
#define ROR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = (n) & 31, k_ = n_ % bits; if (n_) { \
    if (k_) a_ = (UINT_(bits))(a_ >> k_ | a_ << (bits - k_)); cf = (uint32_t)(a_ >> (bits - 1)); of = cf ^ (uint32_t)(a_ >> (bits - 2) & 1); } a_; })
#define RCL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); for (uint32_t n_ = ((n) & 31) % (bits + 1); n_; --n_) { \
    uint32_t o_ = (uint32_t)(a_ >> (bits - 1)); a_ = (UINT_(bits))(a_ << 1 | cf); cf = o_; of = cf ^ (uint32_t)(a_ >> (bits - 1)); } a_; })
#define RCR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); for (uint32_t n_ = ((n) & 31) % (bits + 1); n_; --n_) { \
    uint32_t o_ = a_ & 1; a_ = (UINT_(bits))(a_ >> 1 | (UINT_(bits))(cf << (bits - 1))); cf = o_; \
    of = (uint32_t)(a_ >> (bits - 1) ^ (a_ >> (bits - 2) & 1)); } a_; })
#define SHLD(x, y, n) __extension__({ uint32_t a_ = (x), b_ = (y), n_ = (n) & 31; if (n_) { cf = a_ >> (32 - n_) & 1; \
    uint32_t r_ = a_ << n_ | b_ >> (32 - n_); of = (a_ ^ r_) >> 31; a_ = r_; RESULT(32, a_); } a_; })
#define SHRD(x, y, n) __extension__({ uint32_t a_ = (x), b_ = (y), n_ = (n) & 31; if (n_) { cf = a_ >> (n_ - 1) & 1; \
    uint32_t r_ = a_ >> n_ | b_ << (32 - n_); of = (a_ ^ r_) >> 31; a_ = r_; RESULT(32, a_); } a_; })

#define SET16(r, v) ((r) = ((r) & 0xffff0000u) | (uint16_t)(v))
#define DIVIDED(d) ((d) ? 0xc0000095u : 0xc0000094u) /* overflow, division by zero */
#define MUL32(v) do { uint64_t p_ = (uint64_t)eax * (v); eax = (uint32_t)p_; edx = (uint32_t)(p_ >> 32); cf = of = edx != 0; } while (0)
#define IMUL32(v) do { int64_t p_ = (int64_t)(int32_t)eax * (int32_t)(v); eax = (uint32_t)p_; edx = (uint32_t)((uint64_t)p_ >> 32); cf = of = p_ != (int32_t)p_; } while (0)
#define MUL16(v) do { uint32_t p_ = (uint32_t)(uint16_t)eax * (uint16_t)(v); SET16(eax, p_); SET16(edx, p_ >> 16); cf = of = p_ >> 16 != 0; } while (0)
#define IMUL16(v) do { int32_t p_ = (int32_t)(int16_t)eax * (int16_t)(v); SET16(eax, p_); SET16(edx, (uint32_t)p_ >> 16); cf = of = p_ != (int16_t)p_; } while (0)
#define MUL8(v) do { uint32_t p_ = (uint32_t)(uint8_t)eax * (uint8_t)(v); SET16(eax, p_); cf = of = p_ >> 8 != 0; } while (0)
#define IMUL8(v) do { int32_t p_ = (int32_t)(int8_t)eax * (int8_t)(v); SET16(eax, p_); cf = of = p_ != (int8_t)p_; } while (0)
#define DIV32(v) do { uint32_t d_ = (v); uint64_t n_ = (uint64_t)edx << 32 | eax; if (!d_ || n_ / d_ >> 32) FAULT(DIVIDED(d_)); \
    eax = (uint32_t)(n_ / d_); edx = (uint32_t)(n_ % d_); } while (0)
#define IDIV32(v) do { int64_t d_ = (int32_t)(v), n_ = (int64_t)((uint64_t)edx << 32 | eax); if (!d_ || (d_ == -1 && n_ == INT64_MIN) || \
    n_ / d_ != (int32_t)(n_ / d_)) FAULT(DIVIDED(d_)); eax = (uint32_t)(n_ / d_); edx = (uint32_t)(n_ % d_); } while (0)
#define DIV16(v) do { uint32_t d_ = (uint16_t)(v), n_ = edx << 16 | (uint16_t)eax; if (!d_ || n_ / d_ >> 16) FAULT(DIVIDED(d_)); \
    SET16(eax, n_ / d_); SET16(edx, n_ % d_); } while (0)
#define IDIV16(v) do { int64_t d_ = (int16_t)(v), n_ = (int32_t)(edx << 16 | (uint16_t)eax); if (!d_ || n_ / d_ != (int16_t)(n_ / d_)) FAULT(DIVIDED(d_)); \
    SET16(eax, n_ / d_); SET16(edx, n_ % d_); } while (0)
#define DIV8(v) do { uint32_t d_ = (uint8_t)(v), n_ = (uint16_t)eax; if (!d_ || n_ / d_ >> 8) FAULT(DIVIDED(d_)); SET16(eax, n_ % d_ << 8 | n_ / d_); } while (0)
#define IDIV8(v) do { int32_t d_ = (int8_t)(v), n_ = (int16_t)eax; if (!d_ || n_ / d_ != (int8_t)(n_ / d_)) FAULT(DIVIDED(d_)); \
    SET16(eax, (uint32_t)(uint8_t)(n_ % d_) << 8 | (uint8_t)(n_ / d_)); } while (0)

#define ST(i) c->st[(c->top + (i)) & 7]
#define FPU_PREC(v) fpu_precision(c, (v))
#define XPREC(v) __extension__({ double xv_ = (v); if (__builtin_expect(xp, 0)) SHORTEN(xv_); xv_; }) /* where x87_cache.py read the control word */
#define FPUSH(v) do { double pushed_ = (v); c->top = (c->top - 1) & 7; ST(0) = pushed_; } while (0)
#define FDROP() (c->top = (c->top + 1) & 7)
#define FSW ((c->fsw & 0xc7ffu) | c->top << 11)
#define UNORDERED(x, y) __builtin_isunordered(x, y)
#define FCOM(x, y) do { double a_ = (x), b_ = (y); c->fsw &= ~0x4700u; \
    c->fsw |= UNORDERED(a_, b_) ? 0x4500u : a_ < b_ ? 0x100u : a_ == b_ ? 0x4000u : 0; } while (0)
#define FXAM() do { double a_ = ST(0); c->fsw &= ~0x4700u; c->fsw |= (__builtin_signbit(a_) ? 0x200u : 0) | \
    (__builtin_isnan(a_) ? 0x100u : __builtin_isinf(a_) ? 0x500u : a_ == 0 ? 0x4000u : 0x400u); } while (0)
/* What is left of a division, and the last three bits of its quotient. FPREM cuts the quotient off, FPREM1 rounds it. */
#define FPREM_AS(f) do { double a_ = ST(0), b_ = ST(1), r_ = f(a_, b_), q_ = __builtin_fabs(__builtin_roundeven((a_ - r_) / b_)); \
    uint64_t n_ = q_ < 0x1p63 ? (uint64_t)q_ : 0; ST(0) = r_; c->fsw &= ~0x4700u; \
    c->fsw |= (uint32_t)((n_ & 1) << 9 | (n_ >> 1 & 1) << 14 | (n_ >> 2 & 1) << 8); } while (0)
#define FPREM() FPREM_AS(__builtin_fmod)
#define FPREM1() FPREM_AS(__builtin_remainder)
#define CLAMP(v, low, high) ((v) < (low) ? (low) : (v) > (high) ? (high) : (v))
#define RDTSC() do { uint64_t t_ = guest_ticks(); eax = (uint32_t)t_; edx = (uint32_t)(t_ >> 32); } while (0)
#define CPUID() guest_cpuid(&eax, &ebx, &ecx, &edx)

#endif
