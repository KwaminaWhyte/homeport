/* A Direct3D 12 window as programs make it: a flip swap chain from a command queue, a fence for each frame, and a square
 * that is drawn over a cleared back buffer. Its picture is taken with --shot. R changes the size of the buffers. */
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stdio.h>

#include "shaders.h"

static bool done, resize;
#define TRY(x) do { HRESULT hr = (x); if (FAILED(hr)) { fprintf(stderr, "line %d: %s = %08x\n", __LINE__, #x, (unsigned)hr); return 1; } } while (0)

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_KEYDOWN && wparam == 'R') resize = true;
    else if (message == WM_CLOSE || message == WM_DESTROY) done = true;
    else return DefWindowProc(hwnd, message, wparam, lparam);
    return 0;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    const UINT FRAMES = 3;
    WNDCLASS c = {};
    c.lpfnWndProc = procedure, c.hInstance = instance, c.lpszClassName = TEXT("d3d12-smoke");
    RegisterClass(&c);
    RECT outer = {0, 0, 320, 240};
    AdjustWindowRect(&outer, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindow(TEXT("d3d12-smoke"), TEXT("Direct3D 12 smoke"), WS_OVERLAPPEDWINDOW, 60, 60, outer.right - outer.left, outer.bottom - outer.top, nullptr, nullptr, instance, nullptr);
    ShowWindow(window, show);

    ID3D12Debug *debug = nullptr;
    TRY(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)));
    debug->EnableDebugLayer();
    debug->Release();
    IDXGIFactory4 *factory = nullptr;
    IDXGIAdapter1 *adapter = nullptr;
    ID3D12Device *device = nullptr;
    TRY(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    TRY(factory->EnumAdapters1(0, &adapter));
    TRY(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)));
    D3D12_COMMAND_QUEUE_DESC queue_desc = {D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
    ID3D12CommandQueue *queue = nullptr;
    TRY(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue)));

    DXGI_SWAP_CHAIN_DESC1 chain_desc = {};
    chain_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM, chain_desc.SampleDesc.Count = 1, chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    chain_desc.BufferCount = FRAMES, chain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    IDXGISwapChain1 *first = nullptr;
    if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue, window, &chain_desc, nullptr, nullptr, &first))) return fprintf(stderr, "a chain that does not flip was made\n"), 1;
    chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD, chain_desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    TRY(factory->CreateSwapChainForHwnd(queue, window, &chain_desc, nullptr, nullptr, &first));
    IDXGISwapChain3 *chain = nullptr;
    TRY(first->QueryInterface(IID_PPV_ARGS(&chain)));
    first->Release();
    HANDLE ready = chain->GetFrameLatencyWaitableObject();
    TRY(chain->GetDesc1(&chain_desc));
    if (chain_desc.Width != 320 || chain_desc.Height != 240) return fprintf(stderr, "the back buffers are %ux%u\n", chain_desc.Width, chain_desc.Height), 1;

    D3D12_DESCRIPTOR_HEAP_DESC heap_desc = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, FRAMES, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
    ID3D12DescriptorHeap *views = nullptr;
    TRY(device->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&views)));
    UINT step = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    ID3D12Resource *buffers[FRAMES] = {};
    ID3D12CommandAllocator *allocators[FRAMES] = {};
    auto view_of = [&](UINT i) { return D3D12_CPU_DESCRIPTOR_HANDLE{views->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(i) * step}; };
    auto take_buffers = [&]() -> HRESULT {
        for (UINT i = 0; i < FRAMES; ++i) {
            HRESULT hr = chain->GetBuffer(i, IID_PPV_ARGS(&buffers[i]));
            if (FAILED(hr)) return hr;
            device->CreateRenderTargetView(buffers[i], nullptr, view_of(i));
        }
        return S_OK;
    };
    TRY(take_buffers());
    for (UINT i = 0; i < FRAMES; ++i) TRY(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocators[i])));

    D3D12_ROOT_SIGNATURE_DESC root_desc = {};
    ID3DBlob *blob = nullptr;
    ID3D12RootSignature *root = nullptr;
    ID3D12PipelineState *state = nullptr;
    TRY(D3D12SerializeRootSignature(&root_desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr));
    TRY(device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
    blob->Release();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC state_desc = {};
    state_desc.pRootSignature = root;
    state_desc.VS = {vs_numbered, sizeof vs_numbered}, state_desc.PS = {ps_coloured, sizeof ps_coloured};
    state_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL, state_desc.SampleMask = UINT_MAX;
    state_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, state_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE, state_desc.RasterizerState.DepthClipEnable = TRUE;
    state_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    state_desc.NumRenderTargets = 1, state_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM, state_desc.SampleDesc.Count = 1;
    TRY(device->CreateGraphicsPipelineState(&state_desc, IID_PPV_ARGS(&state)));
    ID3D12GraphicsCommandList *list = nullptr;
    TRY(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators[0], state, IID_PPV_ARGS(&list)));
    TRY(list->Close());
    ID3D12Fence *fence = nullptr;
    TRY(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    HANDLE event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    UINT64 last = 0, frame_values[FRAMES] = {};
    auto wait_for = [&](UINT64 value) {
        if (fence->GetCompletedValue() >= value) return;
        fence->SetEventOnCompletion(value, event);
        WaitForSingleObject(event, INFINITE);
    };

    while (!done) {
        MSG message;
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        if (done) break;
        if (resize) {
            resize = false;
            wait_for(last);
            if (SUCCEEDED(chain->ResizeBuffers(0, 160, 120, DXGI_FORMAT_UNKNOWN, chain_desc.Flags))) return fprintf(stderr, "the buffers were resized while in use\n"), 1;
            for (auto &buffer : buffers) buffer->Release();
            TRY(chain->ResizeBuffers(0, 160, 120, DXGI_FORMAT_B8G8R8A8_UNORM, chain_desc.Flags));
            state->Release();
            state_desc.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
            TRY(device->CreateGraphicsPipelineState(&state_desc, IID_PPV_ARGS(&state)));
            TRY(take_buffers());
            TRY(chain->GetDesc1(&chain_desc));
        }
        if (WaitForSingleObjectEx(ready, 5000, TRUE) != WAIT_OBJECT_0) return fprintf(stderr, "no frame became free\n"), 1;
        UINT now = chain->GetCurrentBackBufferIndex();
        wait_for(frame_values[now]);
        TRY(allocators[now]->Reset());
        TRY(list->Reset(allocators[now], state));
        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition = {buffers[now], 0, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET};
        list->ResourceBarrier(1, &barrier);
        const float colour[4] = {0.25f, 0.5f, 0.75f, 1};
        D3D12_CPU_DESCRIPTOR_HANDLE view = view_of(now);
        D3D12_VIEWPORT area = {0, 0, float(chain_desc.Width), float(chain_desc.Height), 0, 1};
        D3D12_RECT rect = {0, 0, LONG(chain_desc.Width), LONG(chain_desc.Height)};
        list->ClearRenderTargetView(view, colour, 0, nullptr);
        list->OMSetRenderTargets(1, &view, FALSE, nullptr);
        list->RSSetViewports(1, &area);
        list->RSSetScissorRects(1, &rect);
        list->SetGraphicsRootSignature(root);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        list->DrawInstanced(4, 1, 0, 0);
        barrier.Transition = {buffers[now], 0, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT};
        list->ResourceBarrier(1, &barrier);
        TRY(list->Close());
        ID3D12CommandList *lists[] = {list};
        queue->ExecuteCommandLists(1, lists);
        TRY(chain->Present(1, 0));
        TRY(queue->Signal(fence, ++last));
        frame_values[now] = last;
        Sleep(16);
    }
    wait_for(last);
    for (auto &buffer : buffers) buffer->Release();
    CloseHandle(ready);
    CloseHandle(event);
    chain->Release();
    list->Release();
    for (auto &allocator : allocators) allocator->Release();
    fence->Release(), state->Release(), root->Release(), views->Release();
    if (queue->Release()) return fprintf(stderr, "the queue is still held\n"), 1;
    if (device->Release()) return fprintf(stderr, "the device is still held\n"), 1;
    adapter->Release(), factory->Release();
    puts("d3d12_smoke ended well");
    return 0;
}
