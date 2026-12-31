#include "report.h"
typedef u64 size_type;
static const u32 FOREVER = 0xffffffff;
enum { BLOCK_PROCESS = 0x40, BLOCK_THREAD = 0x48, BLOCK_ERROR = 0x68 };
__declspec(noinline) static u32 block_word(u32 at) { u32 value; __asm__("movl %%gs:(%1), %0" : "=r"(value) : "r"((u64)at)); return value; }
__declspec(noinline) static void set_block_word(u32 at, u32 value) { __asm__("movl %0, %%gs:(%1)" : : "r"(value), "r"((u64)at)); }
#include "../windows/environment.h"
