// Per-DLL TLS directory for the module test, like tests/windows/tiny_runtime.cpp, with a callback.
#pragma once
typedef unsigned int u32;
extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved);
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) char module_tls_first = 0;
__declspec(allocate(".tls$ZZZ")) char module_tls_last = 0;
extern "C" u32 _tls_index;
extern "C" u32 _tls_index = 0;
struct ModuleTlsDirectory { void *first, *last; u32 *index; void **callbacks; u32 zeros, flags; };
static void *module_tls_callbacks[] = {(void *)&ModuleTlsCallback, 0};
extern "C" const ModuleTlsDirectory _tls_used = {&module_tls_first, &module_tls_last, &_tls_index, module_tls_callbacks, 0, 0};
#pragma comment(linker, "/include:__tls_used")
__asm__(".globl __tls_array\n__tls_array = 0x2c\n");
