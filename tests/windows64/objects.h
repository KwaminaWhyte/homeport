// Calls to the methods of an object by their places in its table, and a window to draw in.
#pragma once
#include "report.h"
struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Rect { int left, top, right, bottom; };
API u16 RegisterClassA(const WindowClass *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u64 DefWindowProcA(HANDLE, u32, u64, u64);

template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*(R(***)(void *, A...))object)[Slot](object, arguments...); }
static u32 release(void *object) { return call<2, u32>(object); }
static HANDLE make_window(int width, int height)
{
    WindowClass type = {0, (void *)DefWindowProcA, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "drawing"};
    RegisterClassA(&type);
    return CreateWindowExA(0, "drawing", "drawing", 0x90000000, 0, 0, width, height, nullptr, nullptr, type.instance, nullptr);
}

// An object of the program's own, which Windows only gets as a pointer.
struct Own { const void *table; u32 count, asked; };
static int own_query(Own *own, const Guid *, void **out) { return ++own->asked, ++own->count, *out = own, 0; }
static u32 own_add(Own *own) { return ++own->count; }
static u32 own_release(Own *own) { return --own->count; }
static const void *const own_table[] = {(void *)own_query, (void *)own_add, (void *)own_release};
static const Guid MINE = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
