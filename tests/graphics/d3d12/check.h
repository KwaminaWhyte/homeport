/* Shared by the Direct3D 12 tests: a device with a queue, a list and a fence, and reading textures back. */
#ifndef CHECK_H
#define CHECK_H

#include <windows.h>
#include <d3d12.h>

#include <stdio.h>
#include <string.h>
#include <vector>

extern int failures;
extern const char *case_name;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define OK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { fprintf(stderr, "%s:%d: %s = %08x\n", __FILE__, __LINE__, #x, (unsigned)hr_); ++failures; } } while (0)
#define IS(x, wanted) do { HRESULT hr_ = (x); if (hr_ != (wanted)) { fprintf(stderr, "%s:%d: %s = %08x, wanted %s\n", __FILE__, __LINE__, #x, (unsigned)hr_, #wanted); ++failures; } } while (0)

struct Shot { /* pixels as RGBA bytes, red lowest */
    UINT width = 0, height = 0;
    std::vector<UINT> pixels;
    UINT at(UINT x, UINT y) const { return x < width && y < height ? pixels[y * width + x] : 0xdeadbeef; }
    void save(const char *suffix = "") const; /* <case><suffix>.png in the folder PICTURES names */
};

/* Red, green, blue and alpha within so many steps per channel; says what it found when not. */
bool close_to(UINT found, UINT wanted, int steps, const char *what, int line);
#define PIXEL(shot, x, y, wanted, steps) do { if (!close_to((shot).at(x, y), wanted, steps, #x ", " #y, __LINE__)) ++failures; } while (0)
constexpr UINT rgba(UINT r, UINT g, UINT b, UINT a = 255) { return r | g << 8 | b << 16 | a << 24; }

struct Rig {
    ID3D12Device *device = nullptr;
    ID3D12CommandQueue *queue = nullptr;
    ID3D12CommandAllocator *allocator = nullptr;
    ID3D12GraphicsCommandList *list = nullptr; /* open */
    ID3D12Fence *fence = nullptr;
    UINT64 fence_value = 0;
    HANDLE event = nullptr;
    std::vector<IUnknown *> held; /* let go when the list has run */
    const D3D12_COMMAND_LIST_TYPE type;

    explicit Rig(D3D12_COMMAND_LIST_TYPE type = D3D12_COMMAND_LIST_TYPE_DIRECT);
    ~Rig(); /* checks that nothing was left behind */
    void run(); /* closes the list, runs it, waits and opens it again */
    void wait();

    ID3D12Resource *buffer(UINT64 size, D3D12_HEAP_TYPE heap, const void *data = nullptr, D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE);
    ID3D12Resource *texture(UINT width, UINT height, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags, UINT16 layers = 1, UINT16 mips = 1, UINT samples = 1,
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON);
    ID3D12DescriptorHeap *heap(D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool visible = false);
    D3D12_CPU_DESCRIPTOR_HANDLE cpu(ID3D12DescriptorHeap *heap, UINT index);
    D3D12_GPU_DESCRIPTOR_HANDLE gpu(ID3D12DescriptorHeap *heap, UINT index);
    void barrier(ID3D12Resource *resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to);
    void upload(ID3D12Resource *texture, UINT subresource, const void *data, UINT row_bytes); /* records and runs the copy */
    std::vector<unsigned char> bytes(ID3D12Resource *texture, UINT subresource, D3D12_RESOURCE_STATES state); /* tight rows */
    Shot read(ID3D12Resource *texture, D3D12_RESOURCE_STATES state, UINT subresource = 0); /* of 4 bytes a pixel */
};

ID3D12RootSignature *make_root(Rig &rig, const std::vector<D3D12_ROOT_PARAMETER> &parameters, const std::vector<D3D12_STATIC_SAMPLER_DESC> &samplers);

D3D12_GRAPHICS_PIPELINE_STATE_DESC usual_state(ID3D12RootSignature *root); /* one target of 8 bits a channel, triangles */
void full_view(Rig &rig, UINT width, UINT height);

struct Case {
    const char *name;
    void (*run)();
};
extern const Case basic_cases[], drawing_cases[], compute_cases[], newer_cases[], kept_cases[], query_cases[], typed_cases[], patch_cases[]; /* end in a null name */

#endif
