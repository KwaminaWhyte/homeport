// The few Windows declarations and compiler support functions the test programs need, so they build without Microsoft's kit.
#pragma once
typedef unsigned int u32;
typedef void *HANDLE;
#define API extern "C" __declspec(dllimport)
API HANDLE __stdcall CreateThread(void *, u32, u32(__stdcall *)(void *), void *, u32, u32 *);
API HANDLE __stdcall CreateEventA(void *, int, int, const char *);
API HANDLE __stdcall CreateMutexA(void *, int, const char *);
API HANDLE __stdcall CreateSemaphoreA(void *, int, int, const char *);
API HANDLE __stdcall CreateWaitableTimerA(void *, int, const char *);
API int __stdcall SetWaitableTimer(HANDLE, const long long *, int, void *, void *, int);
API int __stdcall CancelWaitableTimer(HANDLE);
API int __stdcall SetEvent(HANDLE);
API int __stdcall ReleaseMutex(HANDLE);
API int __stdcall ReleaseSemaphore(HANDLE, int, int *);
API int __stdcall CloseHandle(HANDLE);
API u32 __stdcall WaitForSingleObject(HANDLE, u32);
API u32 __stdcall WaitForMultipleObjects(u32, HANDLE *, int, u32);
API u32 __stdcall ResumeThread(HANDLE);
API int __stdcall GetExitCodeThread(HANDLE, u32 *);
API __declspec(noreturn) void __stdcall ExitThread(u32);
API __declspec(noreturn) void __stdcall ExitProcess(u32);
API u32 __stdcall GetCurrentThreadId();
API u32 __stdcall GetTickCount();
API u32 __stdcall GetLastError();
API void __stdcall SetLastError(u32);
API void __stdcall Sleep(u32);
API u32 __stdcall SleepEx(u32, int);
API int __stdcall QueueUserAPC(void (__stdcall *)(u32), HANDLE, u32);
API u32 __stdcall TlsAlloc();
API void *__stdcall TlsGetValue(u32);
API int __stdcall TlsSetValue(u32, void *);
struct Lock { u32 data[6]; };
API void __stdcall InitializeCriticalSection(Lock *);
API void __stdcall EnterCriticalSection(Lock *);
API void __stdcall LeaveCriticalSection(Lock *);
API void __stdcall AcquireSRWLockExclusive(u32 *);
API void __stdcall ReleaseSRWLockExclusive(u32 *);
API int __stdcall SleepConditionVariableSRW(u32 *, u32 *, u32, u32);
API void __stdcall WakeAllConditionVariable(u32 *);
API void __stdcall OutputDebugStringA(const char *);
API void __stdcall RaiseException(u32, u32, u32, const u32 *);
API void __stdcall RtlUnwind(void *, void *, void *, void *);
struct Message { HANDLE window; u32 message, wparam, lparam, time; int x, y; };
API int __stdcall PostThreadMessageA(u32, u32, u32, u32);
API int __stdcall GetMessageA(Message *, HANDLE, u32, u32);
API u32 __stdcall timeSetEvent(u32, u32, void(__stdcall *)(u32, u32, u32, u32, u32), u32, u32);
API u32 __stdcall timeKillEvent(u32);
enum : u32 { FOREVER = 0xffffffffu, WAIT_IO_COMPLETION = 192, TIMED_OUT = 258 };

struct Record { u32 code, flags; Record *next; void *address; u32 count, info[15]; };

extern "C" void *__cdecl memset(void *, int, u32);
extern "C" void *__cdecl memcpy(void *, const void *, u32);
