// A DLL that the program needs from the start.
#define IN_MODULE
#include "module.h"
static int events;
__declspec(thread) static int count = 100;
extern "C" {
int module_value = 42;
int *module_error;
int DllMain(void *, u32 why, void *)
{
    if (!why && module_error) { // the end: the C library is still there, and so is what it kept for this thread
        int *place = error_place();
        OutputDebugStringA(place == module_error && *place == 77 ? "ok      a DLL as the program ends\n" : "FAILED  a DLL as the program ends\n");
    }
    return events = events * 10 + (int)why, 1;
}
int module_events() { return events; }
int module_count() { return ++count; }
int module_calls(Callback back, void *context, int times)
{
    int sum = 0;
    for (int i = 1; i <= times; ++i) sum += back(i, context);
    return sum;
}
Big module_big(int a, double b) { return {(u64)a, (u64)(b * 2), 3}; }
int module_catches(void (*back)())
{
    try { back(); }
    catch (int value) { return value; }
    return -1;
}
}
struct Square : Shape {
    double side;
    double area(double by) override { return side * side * by; }
    void end() override { side = 0; }
};
static Square square;
extern "C" Shape *module_shape(double side) { return square.side = side, &square; }
