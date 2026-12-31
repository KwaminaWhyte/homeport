/* The converted 64-bit program's machine: its registers and the operations its code uses. Its addresses are the Mac's own.
 * The 64-bit twin of guest.h: the two are never included together, and a name both have means the same in both. */
#ifndef CONVERT_GUEST64_H
#define CONVERT_GUEST64_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#define GUEST_NORETURN [[noreturn]]
#else
#define GUEST_NORETURN _Noreturn
#endif

#define LANES(type, count) type __attribute__((vector_size(sizeof(type) * count)))
#define LANES16(type) type __attribute__((vector_size(16)))
/* newer_to_c.py takes this for 32-bit programs too, up to "so far". Comments do not count for the layout number.
 * A number of any width in 16 bytes. Its members are vectors, so a register is one value to the compiler and stays in a Mac
 * register. A lane reads and writes as in an array, but has no address. */
typedef union Xmm {
    LANES16(uint8_t) b;
    LANES16(uint16_t) w;
    LANES16(uint32_t) d;
    LANES16(uint64_t) q;
    LANES16(int8_t) sb;
    LANES16(int16_t) sw;
    LANES16(int32_t) sd;
    LANES16(int64_t) sq;
    LANES16(float) f;
    LANES16(double) g;
} Xmm;
typedef uint64_t V2Q __attribute__((vector_size(16)));
/* so far */
typedef struct Cpu64 {
    uint64_t rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8, r9, r10, r11, r12, r13, r14, r15; /* as the processor numbers them */
    uint32_t cf, zf, sf, of, pr, df;
    /* x87: a ring of eight numbers, kept as double, the precision Microsoft's C library sets. */
    uint32_t top, fcw, fsw, mxcsr;
    uint32_t kept_flags; /* AC and ID, bits 18 and 21. That they can be changed tells a program which processor it has. */
    double st[8];
    uint64_t mm[8];     /* MMX registers */
    Xmm x[16], up[16];  /* up: the upper halves of the 32-byte AVX registers */
    uint64_t rip;       /* where the last return went, or where an exception or longjmp goes */
    uint64_t teb;       /* the thread's own block, what gs points to */
    uint64_t frame;     /* set for code entered halfway into a function: the entry of the function it belongs to */
    uint64_t resumed;
    int32_t budget;
    uint32_t pauses;
    uint64_t looked_from, looked_with[16], paused_at; /* waiting by going round and round */
} Cpu64;

typedef uint8_t __attribute__((may_alias)) guest_u8;
typedef uint16_t __attribute__((may_alias, aligned(1))) guest_u16;
typedef uint32_t __attribute__((may_alias, aligned(1))) guest_u32;
typedef uint64_t __attribute__((may_alias, aligned(1))) guest_u64;
typedef float __attribute__((may_alias, aligned(1))) guest_f32;
typedef double __attribute__((may_alias, aligned(1))) guest_f64;
typedef Xmm __attribute__((may_alias, aligned(1))) guest_xmm;
#define M8(a) (*(guest_u8 *)(uint64_t)(a))
#define M16(a) (*(guest_u16 *)(uint64_t)(a))
#define M32(a) (*(guest_u32 *)(uint64_t)(a))
#define M64(a) (*(guest_u64 *)(uint64_t)(a))
#define MF32(a) (*(guest_f32 *)(uint64_t)(a))
#define MF64(a) (*(guest_f64 *)(uint64_t)(a))
#define MX(a) (*(guest_xmm *)(uint64_t)(a))

/* Written by the runtime. */
void call_guest64(Cpu64 *c, uint64_t target);
void missing64(Cpu64 *c, uint64_t target); /* code that was not converted */
GUEST_NORETURN void unsupported64(uint64_t address, const char *what);
void guest_fault64(Cpu64 *c, uint32_t code);

/* processor64.c, with processor.c inside. The shared code says fpu_int; the names that are linked end in 64. */
#define fpu_round_slowly fpu_round_slowly64
#define fpu_load80 fpu_load80_64
#define fpu_store80 fpu_store80_64
#define fpu_load_bcd fpu_load_bcd64
#define fpu_store_bcd fpu_store_bcd64
#define fpu_load_env fpu_load_env64
#define fpu_store_env fpu_store_env64
#define fpu_save fpu_save64
#define fpu_restore fpu_restore64
double fpu_round_slowly(const Cpu64 *c, double value);
double sse_round_slowly64(const Cpu64 *c, double value);
double fpu_load80(uint64_t address);
void fpu_store80(uint64_t address, double value);
double fpu_load_bcd(uint64_t address);
void fpu_store_bcd(const Cpu64 *c, uint64_t address, double value);
void fpu_load_env(Cpu64 *c, uint64_t address);
void fpu_store_env(const Cpu64 *c, uint64_t address);
void fpu_save(Cpu64 *c, uint64_t address); /* and starts afresh, as fnsave does */
void fpu_restore(Cpu64 *c, uint64_t address);
void guest_fxsave64(const Cpu64 *c, uint64_t address, int wide); /* wide: with REX.W, whole addresses */
void guest_fxrstor64(Cpu64 *c, uint64_t address);
void guest_xsave64(const Cpu64 *c, uint64_t address, uint32_t parts, int compact);
void guest_xrstor64(Cpu64 *c, uint64_t address, uint32_t parts);
void guest_cpuid64(uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx);
uint64_t guest_ticks64(void);
uint64_t guest_random64(void);
/* 128 bits divided by 64. They answer 0 when the quotient does not fit. */
int guest_div128(uint64_t high, uint64_t low, uint64_t by, uint64_t *quotient, uint64_t *rest);
int guest_idiv128(uint64_t high, uint64_t low, uint64_t by, uint64_t *quotient, uint64_t *rest);

/* As the x87 control word asks. Nearly every program keeps to the nearest whole number. */
static inline double fpu_round(const Cpu64 *c, double value)
{
    return __builtin_expect(c->fcw & 0xc00u, 0) ? fpu_round_slowly(c, value) : __builtin_roundeven(value);
}
static inline double sse_round(const Cpu64 *c, double value) /* and as the SSE one asks */
{
    return __builtin_expect(c->mxcsr & 0x6000u, 0) ? sse_round_slowly64(c, value) : __builtin_roundeven(value);
}
/* See guest.h: rounds to the short number the control word asks for. */
#define SHORTEN(v) do { (v) = (double)(float)(v); __asm__("" : "+w"(v)); } while (0)
static inline double fpu_precision(const Cpu64 *c, double value)
{
    if (__builtin_expect(!(c->fcw & 0x300u), 0)) SHORTEN(value);
    return value;
}
/* The two quick estimates count numbers too small for the usual form as 0, coming and going. */
#define TINY(v) (__builtin_fabsf(v) < 0x1p-126f)
static inline float sse_rcp(float v)
{
    float r = 1.0f / v;
    return TINY(v) ? __builtin_copysignf(__builtin_inff(), v) : TINY(r) ? __builtin_copysignf(0, v) : r;
}
static inline float sse_rsqrt(float v) { return TINY(v) ? __builtin_copysignf(__builtin_inff(), v) : 1.0f / __builtin_sqrtf(v); }
/* Out of range gives the lowest number, as the processor does. So does what is exactly the lowest, so its size is enough to look at. */
static inline int64_t fpu_int(double value, int bits)
{
    if (bits == 32) return __builtin_fabs(value) < 0x1p31 ? (int32_t)value : INT32_MIN;
    if (bits == 16) return __builtin_fabs(value) < 0x1p15 ? (int16_t)value : INT16_MIN;
    return __builtin_fabs(value) < 0x1p63 ? (int64_t)value : INT64_MIN;
}
/* newer_to_c.py takes this too, up to "so far".
 * Packed conversions to whole numbers: cut off, or rounded as mxcsr asks. */
static inline Xmm sse_in_range(Xmm whole, Xmm from)
{
    const LANES16(uint32_t) good = (LANES16(uint32_t))(__builtin_elementwise_abs(from.f) < 0x1p31f);
    whole.d = (whole.d & good) | (0x80000000u & ~good);
    return whole;
}
static inline Xmm sse_cut(Xmm v)
{
    Xmm out;
    __asm__("fcvtzs %0.4s, %1.4s" : "=w"(out.sd) : "w"(v.f));
    return sse_in_range(out, v);
}
static inline Xmm sse_ints(const Cpu64 *c, Xmm v)
{
    if (__builtin_expect(c->mxcsr & 0x6000u, 0)) for (int i = 0; i < 4; ++i) v.f[i] = (float)sse_round_slowly64(c, v.f[i]);
    else v.f = __builtin_elementwise_roundeven(v.f);
    return sse_cut(v);
}
static inline Xmm sse_rcp4(Xmm v) /* sse_rcp, four times */
{
    Xmm r;
    r.f = 1.0f / v.f;
    const LANES16(uint32_t) sign = v.d & 0x80000000u, huge = (LANES16(uint32_t))(__builtin_elementwise_abs(v.f) < 0x1p-126f),
        none = (LANES16(uint32_t))(__builtin_elementwise_abs(r.f) < 0x1p-126f);
    r.d = (r.d & ~huge & ~none) | (sign & (huge | none)) | (0x7f800000u & huge);
    return r;
}
static inline Xmm sse_rsqrt4(Xmm v)
{
    Xmm r;
    r.f = 1.0f / __builtin_elementwise_sqrt(v.f);
    const LANES16(uint32_t) huge = (LANES16(uint32_t))(__builtin_elementwise_abs(v.f) < 0x1p-126f);
    r.d = (r.d & ~huge) | (((v.d & 0x80000000u) | 0x7f800000u) & huge);
    return r;
}
static inline Xmm sse_shuffle(Xmm v, Xmm places) /* pshufb: a place with its highest bit set gives 0, as one past the end does here */
{
    Xmm out;
    places.b &= 0x8f;
    __asm__("tbl %0.16b, {%1.16b}, %2.16b" : "=w"(out.b) : "w"(v.b), "w"(places.b));
    return out;
}
/* Numbers of 16 bits. how is the number in the instruction: a way to round, or 4 for mxcsr's. */
Xmm guest_halves(const Cpu64 *c, Xmm low, Xmm high, uint32_t how);
static inline float guest_half(uint16_t v)
{
    __fp16 half;
    __builtin_memcpy(&half, &v, 2);
    return (float)half;
}
/* A bit for each byte with its highest bit set. */
static inline uint32_t sse_movmsk(Xmm v)
{
    const LANES16(uint8_t) bits = {1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128};
    Xmm set;
    set.b = (LANES16(uint8_t))(v.sb < 0) & bits;
    set.b = __builtin_shufflevector(set.b, set.b, 0, 8, 1, 9, 2, 10, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15);
    return (uint16_t)__builtin_reduce_add(set.w);
}
uint64_t guest_pdep(uint64_t value, uint64_t places);
uint64_t guest_pext(uint64_t value, uint64_t places);

/* SSE4.2's string comparisons: how much of each text counts, then a bit for each place, as the number in the instruction asks. */
uint32_t guest_strings(Xmm a, Xmm b, uint32_t length_a, uint32_t length_b, uint32_t how);
static inline uint32_t guest_length(int64_t n, uint32_t most)
{
    const uint64_t size = n < 0 ? -(uint64_t)n : (uint64_t)n;
    return size < most ? (uint32_t)size : most;
}
static inline uint32_t guest_end_b(Xmm v)
{
    Xmm zeros;
    zeros.b = (LANES16(uint8_t))(v.b == 0);
    if (zeros.q[0]) return (uint32_t)__builtin_ctzll(zeros.q[0]) / 8;
    return zeros.q[1] ? 8 + (uint32_t)__builtin_ctzll(zeros.q[1]) / 8 : 16;
}
static inline uint32_t guest_end_w(Xmm v)
{
    Xmm zeros;
    zeros.w = (LANES16(uint16_t))(v.w == 0);
    if (zeros.q[0]) return (uint32_t)__builtin_ctzll(zeros.q[0]) / 16;
    return zeros.q[1] ? 4 + (uint32_t)__builtin_ctzll(zeros.q[1]) / 16 : 8;
}
/* The Mac's own instructions for AES differ in when the key is added. */
#define AES_STEP(name, code) static inline Xmm guest_##name(Xmm v, Xmm key) \
    { const Xmm zero = {{0}}; __asm__(code : "+w"(v.b) : "w"(zero.b)); v.q ^= key.q; return v; }
AES_STEP(aesenc, "aese %0.16b, %1.16b\n aesmc %0.16b, %0.16b")
AES_STEP(aesenclast, "aese %0.16b, %1.16b")
AES_STEP(aesdec, "aesd %0.16b, %1.16b\n aesimc %0.16b, %0.16b")
AES_STEP(aesdeclast, "aesd %0.16b, %1.16b")
static inline Xmm guest_aesimc(Xmm v) { __asm__("aesimc %0.16b, %0.16b" : "+w"(v.b)); return v; }
static inline Xmm guest_aeskeygenassist(Xmm v, uint32_t round)
{
    Xmm out, none = {{0}};
    for (int i = 0; i < 4; i += 2) {
        Xmm word;
        for (int j = 0; j < 4; ++j) word.d[j] = v.d[i + 1]; /* four times the same, so moving the rows changes nothing */
        word = guest_aesenclast(word, none);
        out.d[i] = word.d[0], out.d[i + 1] = (word.d[0] >> 8 | word.d[0] << 24) ^ round;
    }
    return out;
}
Xmm guest_sha1rnds4(Xmm state, Xmm words, uint32_t which);
Xmm guest_sha1nexte(Xmm state, Xmm words);
Xmm guest_sha1msg1(Xmm a, Xmm b);
Xmm guest_sha1msg2(Xmm a, Xmm b);
Xmm guest_sha256rnds2(Xmm first, Xmm second, Xmm words);
Xmm guest_sha256msg1(Xmm a, Xmm b);
Xmm guest_sha256msg2(Xmm a, Xmm b);
static inline Xmm guest_pclmul(uint64_t a, uint64_t b)
{
    const V2Q x = {a, 0}, y = {b, 0};
    Xmm out;
    __asm__("pmull %0.1q, %1.1d, %2.1d" : "=w"(out.b) : "w"(x), "w"(y));
    return out;
}
/* so far */

#ifdef __cplusplus
}
#endif

/* x64_to_c.py writes these three before each function, with only the registers that the function uses. These are all of them. */
#define LOCALS uint64_t rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8, r9, r10, r11, r12, r13, r14, r15; uint32_t cf, zf, sf, of, pr, df; \
    Xmm xmm0, xmm1, xmm2, xmm3, xmm4, xmm5, xmm6, xmm7, xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15
#define LOAD_REGISTERS (rax=c->rax, rcx=c->rcx, rdx=c->rdx, rbx=c->rbx, rsp=c->rsp, rbp=c->rbp, rsi=c->rsi, rdi=c->rdi, r8=c->r8, r9=c->r9, \
    r10=c->r10, r11=c->r11, r12=c->r12, r13=c->r13, r14=c->r14, r15=c->r15, df=c->df, xmm0=c->x[0], xmm1=c->x[1], xmm2=c->x[2], xmm3=c->x[3], \
    xmm4=c->x[4], xmm5=c->x[5], xmm6=c->x[6], xmm7=c->x[7], xmm8=c->x[8], xmm9=c->x[9], xmm10=c->x[10], xmm11=c->x[11], xmm12=c->x[12], \
    xmm13=c->x[13], xmm14=c->x[14], xmm15=c->x[15])
#define SAVE_REGISTERS (c->rax=rax, c->rcx=rcx, c->rdx=rdx, c->rbx=rbx, c->rsp=rsp, c->rbp=rbp, c->rsi=rsi, c->rdi=rdi, c->r8=r8, c->r9=r9, \
    c->r10=r10, c->r11=r11, c->r12=r12, c->r13=r13, c->r14=r14, c->r15=r15, c->df=df, c->x[0]=xmm0, c->x[1]=xmm1, c->x[2]=xmm2, c->x[3]=xmm3, \
    c->x[4]=xmm4, c->x[5]=xmm5, c->x[6]=xmm6, c->x[7]=xmm7, c->x[8]=xmm8, c->x[9]=xmm9, c->x[10]=xmm10, c->x[11]=xmm11, c->x[12]=xmm12, \
    c->x[13]=xmm13, c->x[14]=xmm14, c->x[15]=xmm15)

#define PUSH(v) do { uint64_t pushed = (v); rsp -= 8; M64(rsp) = pushed; } while (0)
#define POP(r) do { uint64_t popped = M64(rsp); rsp += 8; (r) = popped; } while (0)

/* For a call that wants every register in c, and may change them there. What exceptions know c by stays: see ENTRY in flow64.h. */
#define WHOLE(call) do { const uint64_t was_ = c->rsp; SAVE_REGISTERS; call; LOAD_REGISTERS; c->rsp = was_; } while (0)

/* pr keeps the low byte of the last result: its parity is only worked out when asked for. */
#define PF (!(__builtin_popcount(pr & 0xffu) & 1))
#define FLAGS (cf | 2u | (uint32_t)PF << 2 | zf << 6 | sf << 7 | 0x200u | df << 10 | of << 11 | c->kept_flags)
#define UINT_(bits) uint##bits##_t
#define RESULT(bits, r) (zf = !(UINT_(bits))(r), sf = (uint32_t)((UINT_(bits))(r) >> (bits - 1)), pr = (uint8_t)(r))

#define ADD(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), r_ = (UINT_(bits))(a_ + b_); \
    cf = r_ < a_; of = (uint32_t)((UINT_(bits))((a_ ^ r_) & (b_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define SUB(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), r_ = (UINT_(bits))(a_ - b_); \
    cf = a_ < b_; of = (uint32_t)((UINT_(bits))((a_ ^ b_) & (a_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define ADC(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), t_, r_; \
    uint32_t k_ = __builtin_add_overflow(a_, b_, &t_); k_ |= __builtin_add_overflow(t_, (UINT_(bits))cf, &r_); cf = k_; \
    of = (uint32_t)((UINT_(bits))((a_ ^ r_) & (b_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define SBB(bits, x, y) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y), t_, r_; \
    uint32_t k_ = __builtin_sub_overflow(a_, b_, &t_); k_ |= __builtin_sub_overflow(t_, (UINT_(bits))cf, &r_); cf = k_; \
    of = (uint32_t)((UINT_(bits))((a_ ^ b_) & (a_ ^ r_)) >> (bits - 1)); RESULT(bits, r_); r_; })
#define LOGIC(bits, e) __extension__({ UINT_(bits) r_ = (UINT_(bits))(e); cf = of = 0; RESULT(bits, r_); r_; })
#define AND(bits, x, y) LOGIC(bits, (x) & (y))
#define OR(bits, x, y) LOGIC(bits, (x) | (y))
#define XOR(bits, x, y) LOGIC(bits, (x) ^ (y))

/* Shifts by zero leave every flag alone. Only 64-bit ones count past 31. */
#define COUNT(bits, n) ((uint32_t)(n) & (bits == 64 ? 63u : 31u))
#define SHL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = COUNT(bits, n); if (n_) { \
    cf = (uint32_t)((bits == 64 ? (uint64_t)a_ >> (64 - n_) : (uint64_t)a_ << n_ >> (bits & 63)) & 1); a_ = (UINT_(bits))((uint64_t)a_ << n_); \
    of = cf ^ (uint32_t)(a_ >> (bits - 1)); RESULT(bits, a_); } a_; })
#define SHR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = COUNT(bits, n); if (n_) { \
    of = (uint32_t)(a_ >> (bits - 1)); cf = (uint32_t)((uint64_t)a_ >> (n_ - 1) & 1); a_ = (UINT_(bits))((uint64_t)a_ >> n_); RESULT(bits, a_); } a_; })
#define SAR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = COUNT(bits, n); if (n_) { \
    int64_t w_ = (int##bits##_t)a_; cf = (uint32_t)(w_ >> (n_ - 1) & 1); of = 0; a_ = (UINT_(bits))(w_ >> n_); RESULT(bits, a_); } a_; })
#define ROL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = COUNT(bits, n), k_ = n_ % bits; if (n_) { \
    if (k_) a_ = (UINT_(bits))(a_ << k_ | a_ >> (bits - k_)); cf = a_ & 1; of = cf ^ (uint32_t)(a_ >> (bits - 1)); } a_; })
#define ROR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); uint32_t n_ = COUNT(bits, n), k_ = n_ % bits; if (n_) { \
    if (k_) a_ = (UINT_(bits))(a_ >> k_ | a_ << (bits - k_)); cf = (uint32_t)(a_ >> (bits - 1)); of = cf ^ (uint32_t)(a_ >> (bits - 2) & 1); } a_; })
#define RCL(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); for (uint32_t n_ = COUNT(bits, n) % (bits + 1); n_; --n_) { \
    uint32_t o_ = (uint32_t)(a_ >> (bits - 1)); a_ = (UINT_(bits))(a_ << 1 | cf); cf = o_; of = cf ^ (uint32_t)(a_ >> (bits - 1)); } a_; })
#define RCR(bits, x, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x); for (uint32_t n_ = COUNT(bits, n) % (bits + 1); n_; --n_) { \
    uint32_t o_ = a_ & 1; a_ = (UINT_(bits))(a_ >> 1 | (UINT_(bits))((UINT_(bits))cf << (bits - 1))); cf = o_; \
    of = (uint32_t)(a_ >> (bits - 1) ^ (a_ >> (bits - 2) & 1)); } a_; })
#define SHLD(bits, x, y, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y); uint32_t n_ = COUNT(bits, n); if (n_ > bits) n_ -= bits; if (n_) { \
    cf = (uint32_t)(a_ >> (bits - n_)) & 1; UINT_(bits) r_ = (UINT_(bits))(a_ << n_ | b_ >> (bits - n_)); \
    of = (uint32_t)((UINT_(bits))(a_ ^ r_) >> (bits - 1)); a_ = r_; RESULT(bits, a_); } a_; })
#define SHRD(bits, x, y, n) __extension__({ UINT_(bits) a_ = (UINT_(bits))(x), b_ = (UINT_(bits))(y); uint32_t n_ = COUNT(bits, n); if (n_ > bits) n_ -= bits; if (n_) { \
    cf = (uint32_t)(a_ >> (n_ - 1)) & 1; UINT_(bits) r_ = (UINT_(bits))(a_ >> n_ | b_ << (bits - n_)); \
    of = (uint32_t)((UINT_(bits))(a_ ^ r_) >> (bits - 1)); a_ = r_; RESULT(bits, a_); } a_; })
#define IMUL(bits, x, y) __extension__({ int##bits##_t r_; cf = of = __builtin_mul_overflow((int##bits##_t)(x), (int##bits##_t)(y), &r_); (UINT_(bits))r_; })

#define SET8(r, v) ((r) = ((r) & ~0xffull) | (uint8_t)(v))
#define SET16(r, v) ((r) = ((r) & ~0xffffull) | (uint16_t)(v))
#define DIVIDED(d) ((d) ? 0xc0000095u : 0xc0000094u) /* overflow, division by zero */
#define MUL64(v) do { unsigned __int128 p_ = (unsigned __int128)rax * (v); rax = (uint64_t)p_; rdx = (uint64_t)(p_ >> 64); cf = of = rdx != 0; } while (0)
#define IMUL64(v) do { __int128 p_ = (__int128)(int64_t)rax * (int64_t)(v); rax = (uint64_t)p_; rdx = (uint64_t)(p_ >> 64); cf = of = p_ != (int64_t)p_; } while (0)
#define MUL32(v) do { uint64_t p_ = (uint64_t)(uint32_t)rax * (uint32_t)(v); rax = (uint32_t)p_; rdx = p_ >> 32; cf = of = rdx != 0; } while (0)
#define IMUL32(v) do { int64_t p_ = (int64_t)(int32_t)rax * (int32_t)(v); rax = (uint32_t)p_; rdx = (uint64_t)p_ >> 32; cf = of = p_ != (int32_t)p_; } while (0)
#define MUL16(v) do { uint32_t p_ = (uint32_t)(uint16_t)rax * (uint16_t)(v); SET16(rax, p_); SET16(rdx, p_ >> 16); cf = of = p_ >> 16 != 0; } while (0)
#define IMUL16(v) do { int32_t p_ = (int32_t)(int16_t)rax * (int16_t)(v); SET16(rax, p_); SET16(rdx, (uint32_t)p_ >> 16); cf = of = p_ != (int16_t)p_; } while (0)
#define MUL8(v) do { uint32_t p_ = (uint32_t)(uint8_t)rax * (uint8_t)(v); SET16(rax, p_); cf = of = p_ >> 8 != 0; } while (0)
#define IMUL8(v) do { int32_t p_ = (int32_t)(int8_t)rax * (int8_t)(v); SET16(rax, p_); cf = of = p_ != (int8_t)p_; } while (0)
/* Compilers clear the upper half or copy the sign into it, so most divisions are plain 64-bit ones. */
#define DIV64(v) do { uint64_t d_ = (v), q_, m_; if (rdx) { if (!guest_div128(rdx, rax, d_, &q_, &m_)) FAULT(DIVIDED(d_)); } \
    else { if (!d_) FAULT(DIVIDED(d_)); q_ = rax / d_, m_ = rax % d_; } rax = q_; rdx = m_; } while (0)
#define IDIV64(v) do { int64_t d_ = (int64_t)(v); uint64_t q_, m_; if ((int64_t)rdx != (int64_t)rax >> 63 || (d_ == -1 && rax << 1 == 0)) { \
    if (!guest_idiv128(rdx, rax, (uint64_t)d_, &q_, &m_)) FAULT(DIVIDED(d_)); } \
    else { if (!d_) FAULT(DIVIDED(d_)); q_ = (uint64_t)((int64_t)rax / d_), m_ = (uint64_t)((int64_t)rax % d_); } rax = q_; rdx = m_; } while (0)
#define DIV32(v) do { uint32_t d_ = (uint32_t)(v); uint64_t n_ = rdx << 32 | (uint32_t)rax; if (!d_ || n_ / d_ >> 32) FAULT(DIVIDED(d_)); \
    rax = (uint32_t)(n_ / d_); rdx = (uint32_t)(n_ % d_); } while (0)
#define IDIV32(v) do { int64_t d_ = (int32_t)(v), n_ = (int64_t)(rdx << 32 | (uint32_t)rax); if (!d_ || (d_ == -1 && n_ == INT64_MIN) || \
    n_ / d_ != (int32_t)(n_ / d_)) FAULT(DIVIDED(d_)); rax = (uint32_t)(n_ / d_); rdx = (uint32_t)(n_ % d_); } while (0)
#define DIV16(v) do { uint32_t d_ = (uint16_t)(v), n_ = (uint32_t)rdx << 16 | (uint16_t)rax; if (!d_ || n_ / d_ >> 16) FAULT(DIVIDED(d_)); \
    SET16(rax, n_ / d_); SET16(rdx, n_ % d_); } while (0)
#define IDIV16(v) do { int64_t d_ = (int16_t)(v), n_ = (int32_t)((uint32_t)rdx << 16 | (uint16_t)rax); if (!d_ || n_ / d_ != (int16_t)(n_ / d_)) \
    FAULT(DIVIDED(d_)); SET16(rax, n_ / d_); SET16(rdx, n_ % d_); } while (0)
#define DIV8(v) do { uint32_t d_ = (uint8_t)(v), n_ = (uint16_t)rax; if (!d_ || n_ / d_ >> 8) FAULT(DIVIDED(d_)); SET16(rax, n_ % d_ << 8 | n_ / d_); } while (0)
#define IDIV8(v) do { int32_t d_ = (int8_t)(v), n_ = (int16_t)rax; if (!d_ || n_ / d_ != (int8_t)(n_ / d_)) FAULT(DIVIDED(d_)); \
    SET16(rax, (uint32_t)(uint8_t)(n_ % d_) << 8 | (uint8_t)(n_ / d_)); } while (0)

/* rep movs and rep stos. Backwards, or onto bytes that are still to be read, they go one by one as the processor does. */
#define REP_MOVS(bits, to, from, count, down) do { uint64_t n_ = (count) * (bits / 8); if (!(down) && (to) - (from) >= n_) { \
    __builtin_memcpy((void *)(to), (const void *)(from), n_); (to) += n_; (from) += n_; (count) = 0; } \
    else for (const uint64_t s_ = (down) ? -(uint64_t)(bits / 8) : bits / 8; count; --(count), (to) += s_, (from) += s_) M##bits(to) = M##bits(from); } while (0)
#define REP_STOS(bits, to, count, down, v) do { const UINT_(bits) v_ = (v); if (!(down) && (bits == 8 || !v_)) { uint64_t n_ = (count) * (bits / 8); \
    __builtin_memset((void *)(to), (uint8_t)v_, n_); (to) += n_; (count) = 0; } \
    else for (const uint64_t s_ = (down) ? -(uint64_t)(bits / 8) : bits / 8; count; --(count), (to) += s_) M##bits(to) = v_; } while (0)

#define ST(i) c->st[(c->top + (i)) & 7]
#define FPU_PREC(v) fpu_precision(c, (v))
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
#define RDTSC() do { uint64_t t_ = guest_ticks64(); rax = (uint32_t)t_; rdx = t_ >> 32; } while (0)
#define CPUID() do { uint32_t a_ = (uint32_t)rax, b_ = 0, c_ = (uint32_t)rcx, d_ = 0; guest_cpuid64(&a_, &b_, &c_, &d_); \
    rax = a_, rbx = b_, rcx = c_, rdx = d_; } while (0)

#endif
