/* The interpreter of interpret.c for 64-bit programs. */
#include "runtime64.h"
#include "flow64.h"

typedef Cpu64 Cpu;
typedef uint64_t Word;
enum { WORD_SIZE = 8, WIDE = 1 };
#define FIRST c->rax
#undef AT
#define AT c->rip
#define TOP c->rsp
#define THREAD c->teb /* what gs points to */
#define OTHER_SEGMENT 0x65
#define PLACE "0x%llx"
#define SHOW(a) ((unsigned long long)(a))
#define STOP guest_stop64
#define CALL call_guest64
#define RESUME guest_resume64
#define GIVE_WAY guest_slice64
#define FAULT_AT guest_fault_at64
#define CAN_CALL guest_can_call64
#define MAY_STEP guest_may_step64
#define INTERPRET guest_interpret64
#define IS_COPY(address) false /* 64-bit code counts its data from where it lies, so a copy is hardly ever the same */
#define STEPPING guest_is_stepping64
#include "interpret.c"
