// What the program with DLLs and its DLLs share.
#pragma once
#include "report.h"
struct Big { u64 a, b, c; };
typedef int (*Callback)(int value, void *context);
struct Shape { virtual double area(double by) = 0; virtual void end() = 0; };
#ifdef IN_MODULE
#define MODULE extern "C"
#else
#define MODULE extern "C" __declspec(dllimport)
#endif
MODULE int module_events();                     // digits: how DllMain was called
MODULE int module_calls(Callback, void *, int); // the sum of what it says
MODULE int module_count();                      // of this thread
MODULE Big module_big(int, double);
MODULE Shape *module_shape(double);
MODULE int module_catches(void (*)());
MODULE int module_value;
MODULE int *module_error; // where the program has its errno; the DLL looks there as the program ends
inline int *error_place() { return ((int *(*)())GetProcAddress(LoadLibraryA("ucrtbase.dll"), "_errno"))(); }
