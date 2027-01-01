#include "check.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <stdlib.h>

extern "C" const char kit_program_name[] = "kit-d3d12-test";
int failures;
const char *case_name;
const char *own_path;

void Shot::save(const char *suffix) const
{
    char path[1024];
    const char *folder = getenv("PICTURES");
    if (!folder || !*folder) return;
    snprintf(path, sizeof path, "%s/%s%s.png", folder, case_name, suffix);
    SDL_Surface *surface = SDL_CreateSurfaceFrom(int(width), int(height), SDL_PIXELFORMAT_ABGR8888, const_cast<UINT *>(pixels.data()), int(width) * 4);
    CHECK(surface && SDL_SavePNG(surface, path));
    SDL_DestroySurface(surface);
}

bool close_to(UINT found, UINT wanted, int steps, const char *what, int line)
{
    bool good = true;
    for (int shift = 0; shift < 32; shift += 8) good &= abs(int(found >> shift & 255) - int(wanted >> shift & 255)) <= steps;
    if (!good) fprintf(stderr, "%s line %d: at %s found %08x, wanted %08x within %d\n", case_name, line, what, found, wanted, steps);
    return good;
}

Rig::Rig(D3D12_COMMAND_LIST_TYPE of) : type(of)
{
    HRESULT hr = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device));
    if (FAILED(hr)) {
        fprintf(stderr, "D3D12CreateDevice = %08x\n", unsigned(hr));
        exit(1);
    }
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type = type;
    OK(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)));
    OK(device->CreateCommandAllocator(type, IID_PPV_ARGS(&allocator)));
    OK(device->CreateCommandList(0, type, allocator, nullptr, IID_PPV_ARGS(&list)));
    OK(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (failures) exit(1);
}

Rig::~Rig()
{
    wait();
    for (IUnknown *object : held) object->Release();
    OK(device->GetDeviceRemovedReason());
    CHECK(list->Release() == 0);
    CHECK(allocator->Release() == 0);
    CHECK(fence->Release() == 0);
    CHECK(queue->Release() == 0);
    CHECK(device->Release() == 0);
    CloseHandle(event);
}

void Rig::wait()
{
    OK(queue->Signal(fence, ++fence_value));
    if (fence->GetCompletedValue() < fence_value) {
        OK(fence->SetEventOnCompletion(fence_value, event));
        CHECK(WaitForSingleObject(event, 20000) == WAIT_OBJECT_0);
    }
    CHECK(fence->GetCompletedValue() == fence_value);
}

void Rig::run()
{
    OK(list->Close());
    ID3D12CommandList *lists[] = {list};
    queue->ExecuteCommandLists(1, lists);
    wait();
    for (IUnknown *object : held) object->Release();
    held.clear();
    OK(allocator->Reset());
    OK(list->Reset(allocator, nullptr));
}

ID3D12Resource *Rig::buffer(UINT64 size, D3D12_HEAP_TYPE type, const void *data, D3D12_RESOURCE_FLAGS flags)
{
    D3D12_HEAP_PROPERTIES heap = {type, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 0, 0};
    D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_BUFFER, 0, size, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR, flags};
    D3D12_RESOURCE_STATES state = type == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : type == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COMMON;
    ID3D12Resource *made = nullptr;
    OK(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr, IID_PPV_ARGS(&made)));
    if (made && data) {
        void *to = nullptr;
        OK(made->Map(0, nullptr, &to));
        memcpy(to, data, size_t(size));
        made->Unmap(0, nullptr);
    }
    return made;
}

ID3D12Resource *Rig::texture(UINT width, UINT height, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags, UINT16 layers, UINT16 mips, UINT samples, D3D12_RESOURCE_STATES state)
{
    D3D12_HEAP_PROPERTIES heap = {D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 0, 0};
    D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, width, height, layers, mips, format, {samples, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, flags};
    ID3D12Resource *made = nullptr;
    OK(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr, IID_PPV_ARGS(&made)));
    return made;
}

ID3D12DescriptorHeap *Rig::heap(D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool visible)
{
    D3D12_DESCRIPTOR_HEAP_DESC desc = {type, count, visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
    ID3D12DescriptorHeap *made = nullptr;
    OK(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&made)));
    return made;
}

D3D12_CPU_DESCRIPTOR_HANDLE Rig::cpu(ID3D12DescriptorHeap *heap, UINT index)
{
    return {heap->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(index) * device->GetDescriptorHandleIncrementSize(heap->GetDesc().Type)};
}

D3D12_GPU_DESCRIPTOR_HANDLE Rig::gpu(ID3D12DescriptorHeap *heap, UINT index)
{
    return {heap->GetGPUDescriptorHandleForHeapStart().ptr + UINT64(index) * device->GetDescriptorHandleIncrementSize(heap->GetDesc().Type)};
}

void Rig::barrier(ID3D12Resource *resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    if (from == to) return;
    D3D12_RESOURCE_BARRIER one = {};
    one.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    one.Transition = {resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to};
    list->ResourceBarrier(1, &one);
}

void Rig::upload(ID3D12Resource *texture, UINT subresource, const void *data, UINT row_bytes)
{
    D3D12_RESOURCE_DESC desc = texture->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout;
    UINT rows;
    UINT64 row_size, total;
    device->GetCopyableFootprints(&desc, subresource, 1, 0, &layout, &rows, &row_size, &total);
    ID3D12Resource *from = buffer(total, D3D12_HEAP_TYPE_UPLOAD);
    unsigned char *to = nullptr;
    OK(from->Map(0, nullptr, reinterpret_cast<void **>(&to)));
    for (UINT row = 0; row < rows * layout.Footprint.Depth; ++row)
        memcpy(to + size_t(row) * layout.Footprint.RowPitch, static_cast<const unsigned char *>(data) + size_t(row) * row_bytes, std::min<size_t>(row_bytes, size_t(row_size)));
    from->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION source = {from, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {}}, target = {texture, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}};
    source.PlacedFootprint = layout, target.SubresourceIndex = subresource;
    list->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
    run();
    CHECK(from->Release() == 0);
}

std::vector<unsigned char> Rig::bytes(ID3D12Resource *texture, UINT subresource, D3D12_RESOURCE_STATES state)
{
    D3D12_RESOURCE_DESC desc = texture->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout;
    UINT rows;
    UINT64 row_size, total;
    device->GetCopyableFootprints(&desc, subresource, 1, 0, &layout, &rows, &row_size, &total);
    ID3D12Resource *to = buffer(total, D3D12_HEAP_TYPE_READBACK);
    barrier(texture, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION target = {to, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {}}, source = {texture, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}};
    target.PlacedFootprint = layout, source.SubresourceIndex = subresource;
    list->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
    barrier(texture, D3D12_RESOURCE_STATE_COPY_SOURCE, state);
    run();
    const unsigned char *from = nullptr;
    OK(to->Map(0, nullptr, const_cast<void **>(reinterpret_cast<const void **>(&from))));
    std::vector<unsigned char> all;
    for (UINT row = 0; row < rows * layout.Footprint.Depth; ++row)
        all.insert(all.end(), from + size_t(row) * layout.Footprint.RowPitch, from + size_t(row) * layout.Footprint.RowPitch + size_t(row_size));
    to->Unmap(0, nullptr);
    CHECK(to->Release() == 0);
    return all;
}

Shot Rig::read(ID3D12Resource *texture, D3D12_RESOURCE_STATES state, UINT subresource)
{
    Shot shot;
    std::vector<unsigned char> all = bytes(texture, subresource, state);
    D3D12_RESOURCE_DESC desc = texture->GetDesc();
    UINT mip = subresource % desc.MipLevels;
    shot.width = std::max(UINT(desc.Width >> mip), 1u), shot.height = std::max(desc.Height >> mip, 1u);
    shot.pixels.resize(all.size() / 4);
    memcpy(shot.pixels.data(), all.data(), shot.pixels.size() * 4);
    return shot;
}

int main(int count, char **arguments)
{
    int ran = 0;
    own_path = arguments[0];
    for (const Case *list : {basic_cases, drawing_cases, compute_cases, newer_cases, kept_cases, query_cases, typed_cases, patch_cases}) {
        for (; list->name; ++list) {
            if (count > 1 && strcmp(arguments[1], list->name)) continue;
            case_name = list->name;
            int before = failures;
            list->run();
            printf("%s %s\n", failures == before ? "ok  " : "FAIL", case_name);
            ++ran;
        }
    }
    if (!ran) fprintf(stderr, "no such test\n");
    return !ran || failures;
}
