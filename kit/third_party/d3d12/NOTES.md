# Direct3D 12 on the Mac

The kit has its own Direct3D 12 layer, `kit/src/d3d12`, written from Microsoft's documentation. It records Vulkan commands for MoltenVK; dxil-spirv turns the shaders, DXIL and DXBC, into SPIR-V. DXGI is DXVK's (`kit/third_party/dxvk`), which hands swap chains made from a command queue to the kit without a patch. `fetch.sh` then `build.sh` give `out/`, which can be copied to a Mac that has no build tools.

| Part | Version | Licence |
| --- | --- | --- |
| dxil-spirv | commit 5544e408 | MIT; inside it bc-decoder (MIT) and glslang's SPIR-V builder (BSD, 3 clauses) |
| dxbc-spirv, inside dxil-spirv | commit ffb2ce3d | MIT |
| SPIRV-Headers | commit f6f78c71 | MIT |
| DirectX-Headers | 1.721.2, commit 6064ae31 | MIT |
| Vulkan-Headers | commit 6802bb47 | Apache 2.0 or MIT |
| MoltenVK | 1.4.2, from `kit/third_party/dxvk` | Apache 2.0 |

`build.sh` collects the licence texts in `Direct3D-12-licences.txt`, which `kit_use_d3d12` copies beside each game. `kit/include_d3d12` holds the few Windows and DXGI headers that Microsoft's `d3d12.h` expects and the kit did not have; those are ours.

## Why a layer of our own
- **vkd3d-proton** (LGPL 2.1) cannot start on MoltenVK. At commit f5210c14, `libs/vkd3d/device.c` near line 2718 returns `E_INVALIDARG` for a device without `robustBufferAccess2` or without `nullDescriptor`. MoltenVK 1.4.2 on an Apple M4 Pro reports 0 for both. It would need patches to its descriptor model, kept up with every release.
- **Wine's vkd3d** is LGPL 2.1 as well. It was not tried: linking LGPL code into converted games is a licence decision that has not been made. No code of either was read into this layer.
- **Apple's D3DMetal** may not be given away with a game.
- MoltenVK 1.4.2 also lacks geometry shaders, logic operations, depth bounds, sparse resources, pipeline statistics, cull distances and wide lines. It has tessellation, block-compressed textures, timeline semaphores, dynamic rendering, synchronization2 and storage images without a format.

## How it works
- A command list keeps the program's calls. `ExecuteCommandLists` turns them into Vulkan commands, because only then are the descriptors known, and a list may run again.
- Every image stays in Vulkan's general layout. Barriers become full memory barriers.
- A CPU or GPU descriptor handle is a number below 2^32, so that it also fits a 32-bit program. An empty descriptor gives zeros.
- Each queue has two threads: one hands work to Vulkan in order, so that `Wait` holds up only its queue, and one waits for the GPU. All queues share one Vulkan queue.
- What the program releases is destroyed once the GPU has finished. The layer waits with Vulkan fences: MoltenVK signals a timeline semaphore from inside Metal's command buffer, while that still uses its resources, and Metal's validation then stops the program.
- New resources hold zeros, unless `D3D12_HEAP_FLAG_CREATE_NOT_ZEROED` is given.

## Limits
**The converter takes only 32-bit x86 programs, and nearly all shipped Direct3D 12 games are 64-bit.** So this mostly serves games built from source. The converter still refuses a 64-bit `.exe`, by name.

The device reports feature level 11_0, shader model 6.0 and resource binding tier 1. Nothing below succeeds silently. A device call returns the documented error; a recorded call makes `Close` fail and `ExecuteCommandLists` removes the device; each is named on standard error.
- Shaders: geometry, hull and domain, mesh and ray tracing; tables without an end or with more than 4096 descriptors.
- Drawing: patches and adjacency, stream output, logic operations, conservative rasterization, forced sample counts, A8 render targets.
- Commands: queries, predication, `ExecuteIndirect`, timestamps, tile copies and mappings.
- Resources: reserved and shared resources, shared fences, textures the CPU can map, `WriteToSubresource`, a chosen texture layout, multisampled unordered access views, part-depth views of 3D textures, typed buffer views that do not start at a multiple of 16 bytes, SRVs with a clamped mip level.
- Copies: depth to colour, 24-bit depth to or from buffers, resolves of depth or between formats, unordered access clears of rectangles or of packed formats.
- Samplers: minimum and maximum filters, border colours other than Direct3D's three usual ones.
- Swap chains: other swap effects than the two that flip, HDR and 16-bit float buffers, a source size, rotation, gamma. A sync interval above 1 counts as 1, and says so.
- `D3D12EnableExperimentalFeatures`, `D3D12GetInterface`, `ID3D12Device1` and later. `D3D12GetDebugInterface` gives an object that accepts its calls; the layer reports mistakes with or without it.

## Using it
In a game's `CMakeLists.txt`, after `kit_add_game(<name> ...)`, add `kit_use_d3d12(<name>)`; Direct3D 11 and DXGI come with it. The source includes `<d3d12.h>` and `<dxgi1_4.h>` as it is. Shaders must be compiled already, by `dxc` or `fxc`.

## Converted programs
`convert/bridge_d3d12*.cpp` carries the calls of a 32-bit program over: structures with pointers (`convert/d3d12_layouts.h`), 4-byte descriptor handles, results that Microsoft's compiler returns through a hidden pointer, and buffers mapped inside the program's 4 GB. DXGI factories to version 6, adapters and swap chains to version 4 are there too.
- After `kit_convert_game(<name> ...)`, add `kit_use_d3d12(<name>)`. Without it the program gets `E_NOTIMPL` and a message. The Homeport app's runner is linked with it.
- `D3D12CreateRootSignatureDeserializer` and its versioned form are refused by name.
- Mapped buffers share about 1 GB with what the program reserves itself. Each takes at least 64 KB of it.
- With `--clock virtual`, `ID3D12CommandQueue::Signal` waits for the GPU, so that its work takes no time.
- The program's threads take turns. A `Present` that waits for the screen holds up all of them, so a program whose queue waits for a fence that another of its threads signals must not present in between.

## Tests
`ctest --test-dir build -R d3d12`. They read pixels back without a window, and `tests/windows/d3d12.cpp` does so from a converted 32-bit program; `d3d12_smoke` runs a windowed program and takes its picture with `--shot`. Run them also with `-DKIT_SANITIZE=address,undefined` and with `MTL_DEBUG_LAYER=1 MTL_SHADER_VALIDATION=1`. `tests/d3d12/shaders.h` is made from `shaders.hlsl` by `make_shaders.sh`, which needs `dxc`.
