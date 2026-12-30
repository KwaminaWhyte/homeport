// Direct3D 8, 9 and 11: the wait after a picture when a program has several threads. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct Present8 { u32 width, height, format, count, samples, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct SwapDesc { u32 width, height, rate, per, format, lines, scaling, samples, quality, usage, count; HANDLE window; int windowed; u32 effect, flags; };
enum : u32 { XRGB = 22, RGBA8 = 28, IMMEDIATE = 0x80000000u };
template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }

static HANDLE window;
static void *device;
static bool show() { return call<17>(device, (void *)nullptr, (void *)nullptr, (HANDLE) nullptr, (void *)nullptr) == 0; }
static u32 __stdcall shows(void *) // how many failed
{
    u32 failed = 0;
    for (int i = 0; i < 20; ++i) failed += !show();
    return failed;
}
static u32 result_of(HANDLE thread)
{
    u32 result = 99;
    find<int(__stdcall *)(HANDLE, u32 *)>("kernel32.dll", "GetExitCodeThread")(thread, &result);
    CloseHandle(thread);
    return result;
}
static u32 __stdcall leaves(void *)
{
    Sleep(50);
    say("the program ends while a picture waits", true);
    ExitProcess(failures);
}

static void direct3d9()
{
    void *d3d = find<void *(__stdcall *)(u32)>("d3d9.dll", "Direct3DCreate9")(32);
    Present present = {64, 64, XRGB, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, IMMEDIATE};
    say("a Direct3D 9 device", d3d && call<16>(d3d, 0u, 1u, window, 0x44u, &present, &device) == 0 && device); // 4: for several threads
    if (!device) ExitProcess(1);
    time_is_for_others("Direct3D 9: another thread has the time between pictures", show);

    const u32 start = GetTickCount();
    HANDLE thread = CreateThread(nullptr, 0, shows, nullptr, 0, nullptr);
    const u32 own = shows(nullptr);
    say("it is over", WaitForSingleObject(thread, 20000) == 0);
    say("two threads show pictures, each while the other waits", own == 0 && result_of(thread) == 0);
    say("and together they are no faster", !time_is_real() || GetTickCount() - start >= 250);

    thread = CreateThread(nullptr, 0, shows, nullptr, 0, nullptr);
    u32 looks = 0;
    while (looks < 20000 && WaitForSingleObject(thread, 1) == 258) ++looks;
    say("a thread shows pictures that did not make the window, which has its turns too", result_of(thread) == 0 && (!time_is_real() || looks >= 15));

    Present wrong = present;
    wrong.format = 0x7fffffff;
    say("a device that is lost", call<16>(device, &wrong) != 0 && !show());
    const u32 failing = GetTickCount();
    bool any = false;
    for (int i = 0; i < 60; ++i) any |= show();
    say("a picture that fails has no wait", !any && GetTickCount() - failing < 200);
    say("and it comes back", call<16>(device, &present) == 0 && show());
}
static void direct3d11()
{
    auto create = find<int(__stdcall *)(void *, u32, HANDLE, u32, const u32 *, u32, u32, const SwapDesc *, void **, void **, u32 *, void **)>("d3d11.dll", "D3D11CreateDeviceAndSwapChain");
    static void *chain, *made, *context;
    SwapDesc desc = {64, 64, 0, 0, RGBA8, 0, 0, 1, 0, 0x20, 1, window, 1, 0, 0};
    say("a Direct3D 11 device", create && create(nullptr, 1, nullptr, 0, nullptr, 0, 7, &desc, &chain, &made, nullptr, &context) == 0 && chain);
    if (chain) time_is_for_others("Direct3D 11: another thread has the time between pictures", [] { return call<8>(chain, 0u, 0u) == 0; });
}
static void direct3d8()
{
    if (sizeof(void *) == 8) return; // Windows has none for 64 bits
    static void *made;
    void *d3d = find<void *(__stdcall *)(u32)>("d3d8.dll", "Direct3DCreate8")(220);
    Present8 present = {64, 64, XRGB, 1, 0, 1, window, 1, 0, 0, 0, 0, 0};
    say("a Direct3D 8 device", d3d && call<15>(d3d, 0u, 1u, window, 0x40u, &present, &made) == 0 && made);
    if (made) time_is_for_others("Direct3D 8: another thread has the time between pictures", [] { return call<15>(made, (void *)nullptr, (void *)nullptr, (HANDLE) nullptr, (void *)nullptr) == 0; });
}

extern "C" void __stdcall start()
{
    WindowClass type = {0, find<void *>("user32.dll", "DefWindowProcA"), 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "pictures"};
    find<unsigned short(__stdcall *)(const WindowClass *)>("user32.dll", "RegisterClassA")(&type);
    auto create = find<HANDLE(__stdcall *)(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *)>("user32.dll", "CreateWindowExA");
    window = create(0, "pictures", "pictures", 0x90000000u, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    direct3d8();
    direct3d11();
    direct3d9();
    CreateThread(nullptr, 0, leaves, nullptr, 0, nullptr);
    const bool real = time_is_real();
    for (int i = 0; i < 2000; ++i) {
        show();
        if (!real) Sleep(1);
    }
    say("it did not end", false);
    ExitProcess(failures);
}
