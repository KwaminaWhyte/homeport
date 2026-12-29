// The few Windows declarations the 64-bit test programs need, so they build without Microsoft's kit.
#pragma once
typedef unsigned int u32;
typedef unsigned long long u64;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *HANDLE;
#define API extern "C" __declspec(dllimport)
API void OutputDebugStringA(const char *);
API __declspec(noreturn) void ExitProcess(u32);
API u32 GetLastError();
API void SetLastError(u32);
API void *GetModuleHandleA(const char *);
API void *GetProcAddress(void *, const char *);
API void *LoadLibraryA(const char *);
API int FreeLibrary(void *);
API void Sleep(u32);
API u32 GetTickCount();
API int CloseHandle(HANDLE);

extern "C" void *memset(void *, int, u64);
extern "C" void *memcpy(void *, const void *, u64);
#define NOINLINE __declspec(noinline)
