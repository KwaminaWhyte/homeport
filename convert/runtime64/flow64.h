/* How converted 64-bit functions begin, call, jump and return: the same way as in guest.h, where it is explained.
 * convert64.py writes LOCALS, LOAD_REGISTERS and SAVE_REGISTERS before each function, with the registers that it uses. */
#ifndef CONVERT_FLOW64_H
#define CONVERT_FLOW64_H

#include "guest64.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Where each module was loaded. It never changes while converted code runs, so the compiler may keep it. */
extern const uint64_t guest_image[] __attribute__((visibility("hidden")));

void call_import64(Cpu64 *c, uint32_t number); /* a Windows function by its place in guest_imports64 */
void guest_resume64(Cpu64 *c, uint64_t entry, uint64_t expected, uint64_t slot);
void guest_slice64(Cpu64 *c);
void guest_look64(Cpu64 *c, uint64_t loop);
void guest_pause64(Cpu64 *c);
GUEST_NORETURN void guest_end64(uint32_t why); /* the instruction that ends a program at once */
void guest_fault_at64(Cpu64 *c, uint32_t code, uint64_t place);
#ifdef __cplusplus
}
#endif

/* For functions with __try: everything they read or write counts, and in its order. */
#define MV8(a) (*(volatile guest_u8 *)(uint64_t)(a))
#define MV16(a) (*(volatile guest_u16 *)(uint64_t)(a))
#define MV32(a) (*(volatile guest_u32 *)(uint64_t)(a))
#define MV64(a) (*(volatile guest_u64 *)(uint64_t)(a))
#define MVF32(a) (*(volatile guest_f32 *)(uint64_t)(a))
#define MVF64(a) (*(volatile guest_f64 *)(uint64_t)(a))
#define MVX(a) (*(volatile guest_xmm *)(uint64_t)(a))

#define LOAD_BACK(read) (LOAD_REGISTERS, cf = (read) & 1 ? c->cf : 0, zf = (read) & 2 ? c->zf : 0, sf = (read) & 4 ? c->sf : 0, \
    of = (read) & 8 ? c->of : 0, pr = (read) & 16 ? c->pr : 0)
#define LOAD(read) LOCALS; LOAD_BACK(read)
#define SAVE_FOR(read) do { SAVE_REGISTERS; if ((read) & 1) c->cf = cf; if ((read) & 2) c->zf = zf; if ((read) & 4) c->sf = sf; \
    if ((read) & 8) c->of = of; if ((read) & 16) c->pr = pr; } while (0)
#define SAVE SAVE_FOR(31)
/* rip is 0 until the function has called another or says AT: then rsp is still what it began with. A bad pointer in the middle
 * of a function is sorted out with this: see exceptions64.cpp. */
#define ENTRY(read, returned, jumped) enum { RETURNED = returned, JUMPED = jumped }; uint32_t place = 0; \
    const uint64_t entry = c->frame ? c->frame : c->rsp; c->frame = 0; c->rip = 0; LOAD(read)
#define AT(rva) do { SAVE_REGISTERS; c->rip = IMAGE + (rva); __asm__ volatile("" ::: "memory"); } while (0)
#define RETURN(n) do { c->rip = M64(rsp); rsp += 8 + (n); SAVE_FOR(RETURNED); return; } while (0)
#define STRAY(r) __builtin_expect((c->rip != IMAGE + (r)) | (c->rsp > entry), 0)
#define CALLED(r, read) do { if (STRAY(r)) { guest_resume64(c, entry, IMAGE + (r), rsp); if (STRAY(r)) return; } LOAD_BACK(read); } while (0)
/* A jump out of the function. One to its own return address is its return, also when it leaves the stack lower than it was, as
 * GCC's _alloca does. */
#define JUMP(t) do { uint64_t to_ = (t); SAVE_FOR(JUMPED); if (rsp > entry || to_ == M64(entry)) c->rip = to_; else { c->frame = entry; call_guest64(c, to_); } return; } while (0)
#define JUMP_IMPORT(number) do { SAVE_FOR(JUMPED); call_import64(c, number); return; } while (0)
#define GO(f, read) do { SAVE_FOR(read); c->frame = entry; f(c); return; } while (0)
#define LOOP do { if (__builtin_expect(--c->budget < 0, 0)) WHOLE(guest_slice64(c)); } while (0)
#define LOOK(loop) do { if (__builtin_expect(--c->budget < 0, 0)) WHOLE(guest_look64(c, IMAGE + (loop))); } while (0)
#define PAUSE do { if (__builtin_expect(++c->pauses >= 64, 0)) WHOLE(guest_pause64(c)); } while (0)
#define FAULT(code) { SAVE; guest_fault_at64(c, code, IMAGE + place); guest_resume64(c, entry, 0, 0); return; }

#endif
