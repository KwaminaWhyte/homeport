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

## Queries
- Occlusion: a query can span render passes, and Metal counts only inside one. So each piece between two changes has a Vulkan query of its own, and a compute shader adds them up into the heap (`helpers/sum.comp`).
- Timestamps: Metal takes a time when an encoder ends, and gives no order between that and a copy on the GPU: the last time of a list was often still zero in the copy. So the CPU fetches times once the GPU has finished. A list that resolves times into a buffer in GPU memory is cut there, and the queue waits for the first part before it hands in the second. Into a readback buffer, which is what programs use, nothing waits.
- `ExecuteIndirect` with a count buffer: MoltenVK has no `drawIndirectCount`, so a compute shader copies the commands and empties those behind the count (`helpers/counted.comp`).
- `helpers/make.sh` makes `d3d12_helper_shaders.h` from the shaders' text, with Homebrew's glslang.

## Limits
**No shipped game has drawn with it yet.** Our own test programs do, built for the Mac and converted from 32-bit and 64-bit programs.

The device reports feature level 11_0, shader model 6.0 and resource binding tier 1. Nothing below succeeds silently. A device call returns the documented error; a recorded call makes `Close` fail and `ExecuteCommandLists` removes the device; each is named on standard error.
- Shaders: geometry, mesh and ray tracing; tables without an end or with more than 4096 descriptors.
- Drawing: patches and adjacency, stream output, logic operations, conservative rasterization, forced sample counts, A8 render targets.
- Commands: queries of pipeline statistics and of stream output, predication, tile copies and mappings, and an `ExecuteIndirect` whose signature changes root arguments or buffers between its draws.
- Resources: reserved and shared resources, shared fences, textures the CPU can map, `WriteToSubresource`, a chosen texture layout, multisampled unordered access views, part-depth views of 3D textures, typed buffer views that do not start at a multiple of 16 bytes, SRVs with a clamped mip level.
- Copies: depth to colour, 24-bit depth to or from buffers, resolves of depth or between formats, unordered access clears of rectangles or of packed formats.
- Samplers: minimum and maximum filters, border colours other than Direct3D's three usual ones.
- Swap chains: other swap effects than the two that flip, HDR and 16-bit float buffers, a source size, rotation, gamma. A sync interval above 1 counts as 1, and says so.
- `D3D12EnableExperimentalFeatures`, `D3D12GetInterface`, `ID3D12Device5` and later. The device answers as `ID3D12Device4`, without `CreatePipelineLibrary`, protected sessions, reserved resources and heaps from a file or an address. `D3D12GetDebugInterface` gives an object that accepts its calls; the layer reports mistakes with or without it.

## Feature level 12_0
What [Microsoft asks of the level](https://learn.microsoft.com/en-us/windows/win32/direct3d12/hardware-feature-levels) beyond 11_0, what MoltenVK 1.4.2 answered on an Apple M4 Pro, and what the layer has:

| 12_0 asks for | MoltenVK | The layer |
| --- | --- | --- |
| Tiled resources, tier 2 | no `sparseBinding`, no `sparseResidency` | none |
| Minimum and maximum filters | no `samplerFilterMinmax` | none |
| Logic operations (from 11_1) | no `logicOp` | none |
| UAV-only drawing with 16 samples (from 11_1) | no `variableMultisampleRate`, 4 samples at most without targets | none |
| Resource binding, tier 2 | a million descriptors for each stage, 500,000 samplers | tier 1, tables up to 4096: our own limit |
| Loads from typed views of all formats | 18 of 18 formats | all of them |

So the level is not to be had on this Mac, whatever the layer does, and it does not claim it. It claims 11_0, which asks for geometry shaders and stream output too. Metal has neither, and MoltenVK says so: a program that uses them is refused there, by name.

Many programs ask for 12_0 and use nothing of it. For those a game has the setting `HIGHER_LEVEL_DEVICE` (`kit_add_game`, `kit_convert_game`), or `"higher_level_device": true` in a recipe: `D3D12CreateDevice` then gives a device for levels up to 12_1, with one line in the log about what it lacks. `CheckFeatureSupport` stays truthful, and what is lacking fails where it is used. When a converted program was refused a level and got no device after that, its folder in Application Support holds the level in `not converted/level.txt`.

## Using it
In a game's `CMakeLists.txt`, after `kit_add_game(<name> ...)`, add `kit_use_d3d12(<name>)`; Direct3D 11 and DXGI come with it. The source includes `<d3d12.h>` and `<dxgi1_4.h>` as it is. Shaders must be compiled already, by `dxc` or `fxc`.

## Converted programs
`convert/bridge/bridge_d3d12*.cpp` carries the calls of a 32-bit program over, and `convert/bridge64/bridge64_d3d12.cpp` those of a 64-bit one, whose structures are the kit's already. For 32 bits: structures with pointers (`convert/bridge/d3d12_layouts.h`), 4-byte descriptor handles, results that Microsoft's compiler returns through a hidden pointer, and buffers mapped inside the program's 4 GB. DXGI factories to version 7, adapters and swap chains to version 4 are there too.
- After `kit_convert_game(<name> ...)`, add `kit_use_d3d12(<name>)`. Without it the program gets `E_NOTIMPL` and a message. The Homeport app's runner is linked with it.
- `D3D12CreateRootSignatureDeserializer` and its versioned form are refused by name.
- Mapped buffers share about 1 GB with what the program reserves itself. Each takes at least 64 KB of it.
- With `--clock virtual`, `ID3D12CommandQueue::Signal` waits for the GPU, so that its work takes no time.
- The program's threads take turns. A `Present` that waits for the screen holds up all of them, so a program whose queue waits for a fence that another of its threads signals must not present in between.

## Tests
`ctest --test-dir build -R d3d12`. They read pixels back without a window, and `tests/windows/d3d12.cpp` does so from a converted 32-bit program; `d3d12_smoke` runs a windowed program and takes its picture with `--shot`. Run them also with `-DKIT_SANITIZE=address,undefined` and with `MTL_DEBUG_LAYER=1 MTL_SHADER_VALIDATION=1`. `tests/graphics/d3d12/shaders.h` is made from `shaders.hlsl` by `make_shaders.sh`, which needs `dxc`.
