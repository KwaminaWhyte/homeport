#include "report.h"
typedef unsigned char u8;
typedef u32 size_type;
enum { BLOCK_PROCESS = 0x20, BLOCK_THREAD = 0x24, BLOCK_ERROR = 0x34 };
__declspec(noinline) static u32 block_word(u32 at) { u32 value; __asm { mov ecx, at } __asm { mov eax, fs:[ecx] } __asm { mov value, eax } return value; }
__declspec(noinline) static void set_block_word(u32 at, u32 value) { __asm { mov ecx, at } __asm { mov eax, value } __asm { mov fs:[ecx], eax } }
#include "environment.h"
