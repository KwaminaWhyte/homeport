// D3DX 9's meshes from a 32-bit program. What they do is checked in the headers, which the 64-bit program shares.
#include "report.h"
typedef unsigned short u16;
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct Rect { int left, top, right, bottom; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API void *__stdcall Direct3DCreate9(u32);
template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }
#define CONSTANTS_API(type) __declspec(dllimport) type __stdcall
#include "shader_constants.h"
#include "drawing_objects.h"
#define OWN_CALL __stdcall
API void *__stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(void *, const char *);
#include "shader_texts.h"
#include "meshes.h"
#include "x_meshes.h"
#include "moves.h"
#include "text_meshes.h"

extern "C" void start()
{
    const WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "meshes"};
    RegisterClassA(&kind);
    HANDLE window = CreateWindowExA(0, "meshes", "meshes", 0x80000000u, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    void *d3d = Direct3DCreate9(32), *device = nullptr;
    Present present = {64, 64, 22, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, 0x80000000u};
    say("a device", d3d && call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device) == 0 && device);
    if (!device) ExitProcess(1);
    meshes::check(device), x_meshes::check(device), moves::check(device), text_meshes::check(device);
    call<2, u32>(device);
    say("everything is let go", call<2, u32>(d3d) == 0);
    ExitProcess(failures);
}
