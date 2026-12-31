#include "report.h"
typedef u64 size_type;
#define MACHINE 0x8664
#define keep_frame() __asm__ volatile("") // no jump in place of the last call
static void begin_walk(unsigned long long *, const unsigned char *) {} // the context says all of it
#include "../windows/reports.h"
