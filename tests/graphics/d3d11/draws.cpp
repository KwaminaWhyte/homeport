/* A Direct3D 11 window with five triangles in each picture, for tests/python/test_panel_numbers.py, which knows that there are five. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

#include "hlsl_compile.h"
extern "C" {
#include "kit_d3d11_host.h"
}

template <int Slot, class R = int32_t, class... A> static R call(void *object, A... arguments)
{
    return reinterpret_cast<R (STDMETHODCALLTYPE *)(void *, A...)>((*reinterpret_cast<void ***>(object))[Slot])(object, arguments...);
}
#define TRY(x) do { const int32_t hr = (x); if (hr < 0) return fprintf(stderr, "line %d: %s = %08x\n", __LINE__, #x, (unsigned)hr), 1; } while (0)

static const GUID IID_ID3D11Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
static const char source[] = "float4 corners(uint n : SV_VertexID) : SV_Position { return float4(n == 1 ? 1 : -1, n == 2 ? 1 : -1, 0.5, 1); }\n"
                             "float4 colour() : SV_Target { return float4(1, 0.5, 0, 1); }\n";

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) return PostQuitMessage(0), 0;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    WNDCLASSA type = {};
    type.lpfnWndProc = procedure, type.hInstance = instance, type.lpszClassName = "d3d11-draws";
    RegisterClassA(&type);
    HWND window = CreateWindowExA(0, "d3d11-draws", "Direct3D 11 draws", WS_OVERLAPPEDWINDOW, 60, 60, 320, 240, nullptr, nullptr, instance, nullptr);
    ShowWindow(window, show);
    kit_d3d11_swap_chain_desc desc = {};
    desc.width = 320, desc.height = 240, desc.refresh_num = 60, desc.refresh_den = 1, desc.format = 87 /* BGRA8 */, desc.sample_count = 1;
    desc.buffer_usage = 0x20 /* a render target */, desc.buffer_count = 2, desc.output_window = window, desc.windowed = 1;
    void *chain = nullptr, *device = nullptr, *context = nullptr, *back = nullptr, *view = nullptr, *vertex = nullptr, *pixel = nullptr;
    uint32_t level = 0;
    TRY(kit_d3d11_create_device_and_swap_chain(nullptr, 1, nullptr, 0, nullptr, 0, 7, &desc, &chain, &device, &level, &context));
    TRY(call<9>(chain, 0u, &IID_ID3D11Texture2D, &back));
    TRY(call<9>(device, back, static_cast<void *>(nullptr), &view));
    std::vector<uint8_t> code;
    std::string error;
    if (!hlsl_compile10(source, "corners", "vs_4_0", code, error)) return fprintf(stderr, "%s\n", error.c_str()), 1;
    TRY(call<12>(device, code.data(), uint64_t{code.size()}, static_cast<void *>(nullptr), &vertex));
    if (!hlsl_compile10(source, "colour", "ps_4_0", code, error)) return fprintf(stderr, "%s\n", error.c_str()), 1;
    TRY(call<15>(device, code.data(), uint64_t{code.size()}, static_cast<void *>(nullptr), &pixel));
    const struct { float left, top, width, height, least, most; } area = {0, 0, 320, 240, 0, 1};
    for (bool done = false; !done;) {
        MSG message;
        while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) done |= message.message == WM_QUIT, DispatchMessageA(&message);
        call<33, void>(context, 1u, &view, static_cast<void *>(nullptr)); // OMSetRenderTargets
        call<44, void>(context, 1u, &area);                               // RSSetViewports
        call<24, void>(context, 4u);                                      // triangles
        call<11, void>(context, vertex, static_cast<void *>(nullptr), 0u);
        call<9, void>(context, pixel, static_cast<void *>(nullptr), 0u);
        for (uint32_t i = 0; i < 5; ++i) {
            call<13, void>(context, 3u, 0u); // Draw
            const struct { float left, top, width, height, least, most; } part = {0, 0, 300.0f - i * 40, 220.0f - i * 40, 0, 1};
            call<44, void>(context, 1u, &part);
        }
        TRY(call<8>(chain, 1u, 0u));
    }
    return 0;
}
