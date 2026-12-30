// The Direct3D 12 program of the 32-bit tests, built for 64 bits: structures as results, pointers in structures, fences and frames.
#include "report.h"
typedef u64 uptr;
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API HANDLE CreateEventA(void *, int, int, const char *);
API u32 WaitForSingleObject(HANDLE, u32);
enum : u32 { TIMED_OUT = 258 };
#include "../windows/d3d12.cpp"
