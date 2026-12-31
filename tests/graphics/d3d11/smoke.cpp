/* The smallest Direct3D 11 program: a window whose back buffer is cleared to a known colour and presented. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern "C" {
#include "kit_d3d11_host.h"
}

static bool done;

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_KEYDOWN && wparam == VK_ESCAPE) done = true;
    else if (message == WM_CLOSE || message == WM_DESTROY) done = true;
    else return DefWindowProcA(hwnd, message, wparam, lparam);
    return 0;
}

static const GUID IID_ID3D11Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};

template <class F> static F slot(void *object, int index)
{
    return reinterpret_cast<F>((*reinterpret_cast<void ***>(object))[index]);
}

static long STDMETHODCALLTYPE call_release(void *self) { return slot<long(STDMETHODCALLTYPE *)(void *)>(self, 2)(self); }

extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    WNDCLASSA c = {};
    c.lpfnWndProc = procedure, c.hInstance = instance, c.lpszClassName = "d3d11-smoke";
    RegisterClassA(&c);
    HWND window = CreateWindowExA(0, "d3d11-smoke", "Direct3D 11 smoke", WS_OVERLAPPEDWINDOW, 60, 60, 320, 240, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    ShowWindow(window, show);
    RECT client;
    GetClientRect(window, &client);
    kit_d3d11_swap_chain_desc desc = {};
    desc.width = (uint32_t)client.right, desc.height = (uint32_t)client.bottom;
    desc.refresh_num = 60, desc.refresh_den = 1;
    desc.format = 87; /* DXGI_FORMAT_B8G8R8A8_UNORM */
    desc.sample_count = 1;
    desc.buffer_usage = 0x20; /* DXGI_USAGE_RENDER_TARGET_OUTPUT */
    desc.buffer_count = 2;
    desc.output_window = window;
    desc.windowed = 1;
    desc.swap_effect = 0; /* DXGI_SWAP_EFFECT_DISCARD */
    void *swapchain = nullptr, *device = nullptr, *context = nullptr;
    uint32_t level = 0;
    int32_t hr = kit_d3d11_create_device_and_swap_chain(nullptr, 1, nullptr, 0, nullptr, 0, 7, &desc,
        &swapchain, &device, &level, &context);
    if (hr < 0 || !device || !context || !swapchain) {
        fprintf(stderr, "D3D11CreateDeviceAndSwapChain failed: %08x\n", (unsigned)hr);
        return 1;
    }
    void *texture = nullptr;
    auto get_buffer = slot<long(STDMETHODCALLTYPE *)(void *, unsigned, const IID *, void **)>(swapchain, 9);
    if (get_buffer(swapchain, 0, &IID_ID3D11Texture2D, &texture) < 0 || !texture) return 1;
    void *rtv = nullptr;
    auto create_rtv = slot<long(STDMETHODCALLTYPE *)(void *, void *, const void *, void **)>(device, 9);
    if (create_rtv(device, texture, nullptr, &rtv) < 0 || !rtv) return 1;
    float colour[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    auto clear = slot<void(STDMETHODCALLTYPE *)(void *, void *, const float *)>(context, 50);
    auto present = slot<long(STDMETHODCALLTYPE *)(void *, unsigned, unsigned)>(swapchain, 8);
    /* The time of a picture is in the program's own counter: never later than now, and not long ago. */
    struct { uint32_t presents, refreshes, synced; LARGE_INTEGER time, gpu; } frame = {};
    auto statistics = slot<long(STDMETHODCALLTYPE *)(void *, void *)>(swapchain, 16);
    int wrong = 0, right = 0;
    while (!done) {
        MSG message;
        while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (done) break;
        clear(context, rtv, colour);
        present(swapchain, 0, 0);
        LARGE_INTEGER now, second;
        if (statistics(swapchain, &frame) >= 0 && frame.presents) {
            QueryPerformanceCounter(&now), QueryPerformanceFrequency(&second);
            const long long age = now.QuadPart - frame.time.QuadPart;
            ++(age >= 0 && age <= second.QuadPart ? right : wrong);
        }
        Sleep(16);
    }
    call_release(rtv);
    call_release(texture);
    call_release(swapchain);
    call_release(context);
    call_release(device);
    if (wrong || !right) fprintf(stderr, "times of pictures: %d right, %d wrong\n", right, wrong);
    return wrong || !right;
}
