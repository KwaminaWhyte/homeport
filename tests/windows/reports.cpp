#include "report.h"
typedef u32 size_type;
#define MACHINE 0x14c
#define keep_frame() (void)*(void *volatile *)__builtin_frame_address(0) // or the compiler leaves ebp to others, and nobody finds the caller
static void begin_walk(unsigned long long *frame, const unsigned char *context)
{
    const auto word = [&](u32 at) { return *(const u32 *)(context + at); };
    frame[0] = word(0xb8), frame[4] = word(0xb4), frame[6] = word(0xc4), ((u32 *)frame)[3] = ((u32 *)frame)[11] = ((u32 *)frame)[15] = 3;
}
#include "reports.h"
