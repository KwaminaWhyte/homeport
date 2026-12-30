/* A program added with HIGHER_LEVEL_DEVICE gets a device for a level that the kit's does not keep, which goes on telling the truth. */
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) fprintf(stderr, "line %d: %s\n", __LINE__, #x), ++failures; } while (0)

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    void *none = nullptr;
    CHECK(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_2, IID_ID3D12Device, &none) == DXGI_ERROR_UNSUPPORTED && !none);
    CHECK(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_1, IID_ID3D12Device, nullptr) == S_FALSE);
    ID3D12Device *device = nullptr;
    CHECK(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)) == S_OK && device);
    if (!device) return 1;
    const D3D_FEATURE_LEVEL asked[] = {D3D_FEATURE_LEVEL_12_0, D3D_FEATURE_LEVEL_11_0};
    D3D12_FEATURE_DATA_FEATURE_LEVELS levels = {2, asked, D3D_FEATURE_LEVEL(0)};
    CHECK(device->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &levels, sizeof levels) == S_OK && levels.MaxSupportedFeatureLevel == D3D_FEATURE_LEVEL_11_0);
    D3D12_FEATURE_DATA_D3D12_OPTIONS options = {};
    CHECK(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof options) == S_OK && options.TiledResourcesTier == D3D12_TILED_RESOURCES_TIER_NOT_SUPPORTED);
    const D3D12_RESOURCE_DESC tiled = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 64, 64, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_64KB_UNDEFINED_SWIZZLE, D3D12_RESOURCE_FLAG_NONE};
    CHECK(FAILED(device->CreateReservedResource(&tiled, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_ID3D12Resource, &none)) && !none);
    CHECK(device->Release() == 0);
    return failures;
}
