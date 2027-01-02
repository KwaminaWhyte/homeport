# Direct3D on the Mac

DXVK turns Direct3D 8, Direct3D 9, DXGI and Direct3D 11 calls into Vulkan; MoltenVK turns Vulkan into Metal. `fetch.sh` then `build.sh` give `out/`, which can be copied to a Mac that has no build tools.

| Part | Version | Licence |
| --- | --- | --- |
| DXVK, `d3d8`, `d3d9`, `dxgi` and `d3d11` | 3.2.1, commit 83247ae0 | zlib |
| dxbc-spirv, inside DXVK | commit 2ecf5bc9 | MIT, see its `LICENSE` |
| libdisplay-info, inside DXVK | commit e3183192 | MIT |
| SPIR-V and Vulkan headers | as DXVK's submodules | Khronos, MIT and Apache 2.0 |
| MoltenVK | 1.4.2 release, checked by SHA-256 | Apache 2.0 |

`kit/include_d3d9` is ours, written from Microsoft's documentation. DXVK carries Direct3D headers from Wine (LGPL); its `d3d9` part is built against ours instead, which also proves that the two agree on every type and method. `kit/include_d3d8` is ours in the same way, and DXVK's `d3d8` part is built against it. Direct3D 11 and DXGI use DXVK's own headers and a small native interface in `kit/src/d3d11/kit_d3d11_host.h`.

## Patches
- `0001-macos-and-moltenvk`: DXVK's native build expects Linux. MoltenVK lacks geometry shaders, cull distance, `VK_EXT_depth_clip_enable` and null descriptors, which DXVK asks for: Direct3D 9 needs none but the last two, so depth clamp stands in for the first and a buffer of zeroes for unbound vertex buffers.
- `0002-compare-depth-in-shaders`: DXVK's shaders can both read a texture and compare against it. SPIRV-Cross then makes it a depth texture for both, and every colour came back as its red channel. The comparison is now written out in the shader. A shadow map loses the smoothing between its four nearest results.
- `0003-kit-windows-and-headers`: windows, sizes and the Metal layer are asked of the program through `kit/src/d3d9/kit_d3d9_host.h`, so the library has no SDL of its own. It exports only `kit_dxvk_create` and `kit_dxvk_create_ex`. Without `DXVK_LOG_LEVEL` and `DXVK_LOG_PATH` it prints errors only and writes no log file.
- `0004-kit-d3d11-and-dxgi`: enables DXVK's DXGI and Direct3D 11 targets on the kit host. It exports `kit_dxvk_create_d3d11`, `kit_dxvk_create_d3d11_swapchain` and `kit_dxvk_create_dxgi_factory`, plus setters for the kit host. The d3d11 library links the separate dxgi library, and the swap chain presents through the same window callback as Direct3D 9.
- `0005-moltenvk-resource-lifetimes`: MoltenVK 1.4.2 keeps a list of every buffer created with `VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT` and makes each command buffer use all of them without retaining them. DXVK's DXBC shaders declare `PhysicalStorageBufferAddresses`, so freeing any such buffer while another command buffer is in flight loses the device (`kIOGPUCommandBufferCallbackErrorInvalidResource`), and Metal validation aborts while one is being destroyed. On MoltenVK, DXVK now leaves device addresses off buffers and memory, regular descriptors replace the Direct3D 11 UAV counter path, and mipmaps use the blit or framebuffer path instead of the compute shader that needs a device-address counter. MoltenVK can also update a submission's timeline semaphore before the Metal completion handler releases its resources, so the submission queue waits for the queues to be idle on MoltenVK before freeing the command list.
- `0006-kit-d3d8`: DXVK's Direct3D 8 is a layer over its Direct3D 9. It now makes that Direct3D 9 object with `kit_dxvk_create` and the kit host it is given, in the separate d3d9 library. It exports only `kit_dxvk_create_d3d8`.
- `0007-kit-d3d10`: adds `kit_dxvk_create_d3d10` to the Direct3D 11 library, which already holds DXVK's Direct3D 10 objects. It does what `D3D10CoreCreateDevice` in `d3d10core.dll` would, and makes the swap chain too, so there is no library of its own to build or ship. It also makes geometry shaders fail where there are none, and gives pipeline statistics the size they have in Direct3D 10.
- `0008-kit-device-child-references`: when a Direct3D 8 or 9 device child object still has private cached references after `Release`, return the remaining count instead of zero, as Windows does. Some games release what `GetRenderTarget` or `GetDepthStencilSurface` gave them and go on using it.
- `0009-kit-mapped-memory`: memory that a program can map is taken from the kit's `take_memory` when it has some to give, and handed to Vulkan with `VK_EXT_external_memory_host`. A converted 32-bit program can only reach its own 4 GB, so before this each `Map` and `Lock` was copied there and back. When there is none to give, DXVK uses Vulkan's own as before and the converter's bridges copy.
- `0010-group-size-for-metal`: a compute shader with a `groupshared` array could not be made. DXVK has such memory cleared before the shader runs, and the Metal code that SPIRV-Cross writes for that names `gl_WorkGroupSize`, which it declares only when the shader holds its group size as a constant with that name. dxbc-spirv now writes that constant. The memory is still cleared, and a program sees no other difference, so the patch is not limited to MoltenVK. Direct3D 12 does not need it: dxil-spirv takes the first half of dxbc-spirv only and writes the shader itself. The Direct3D 11 test programs compute with such an array in both sizes, and fail without this patch.
- `0011-no-contraction-on-moltenvk`: SPIRV-Cross writes `NoContraction` operations as non-inlined helper functions
  marked `[[clang::optnone]]`. A Metal command buffer hangs when a shader loop calls them (Geographical Adventures'
  horizontal blur). `dxbc-spirv` gets an option to leave the decoration out, and DXVK enables it on MoltenVK. Before
  the decoration is disabled, the GPU times out on the first such draw.
- `0012-real-win32-sync-and-handles`: DXVK's own Mac header wrote no-op stubs for `CreateSemaphoreA`, `ReleaseSemaphore`,
  `SetEvent`, `DuplicateHandle`, `CloseHandle`, `GetCurrentProcess`, `GetCurrentProcessId`, `ProcessIdToSessionId`,
  `CreateCompatibleDC` and `DeleteDC`. The swap chain's frame latency semaphore and Direct3D 11 fences then did nothing,
  and Unity's `GetFrameLatencyWaitableObject` failed. The header now declares the calls and the libraries resolve them
  from the kit in the program at run time (`-undefined dynamic_lookup` on macOS), as other Windows calls in DXVK already are.
- `0013-frame-times-in-the-programs-counter`: `GetFrameStatistics` told the time of a picture in the Mac's own count, and a
  program compares it with `QueryPerformanceCounter`. Unity waits for the picture that these times say is due, and stood still
  for minutes. The time is now given in the program's count.
- `0020-pictures-shared-between-devices`: `GetSharedHandle`, `CreateSharedHandle`, `OpenSharedResource` and
  `OpenSharedResource1` for textures of one program. MoltenVK has no Win32 handles; the memory of such a texture is a Metal
  texture that the first device gives out and the others take in (`VK_EXT_metal_objects`), a plane at a time for NV12.
  `IDXGIKeyedMutex` is a lock of the kit's own. Nothing tells one Vulkan device what another still draws, so `Flush` and
  `ReleaseSync` wait until the drawing to shared textures is done. Not there: textures by name, those of another program,
  fences, and Direct3D 9.
- `0021-pipelines-from-earlier-runs`: which shaders and states were drawn together goes into `<name>.dxvk.pipelines`, beside
  DXVK's file of shaders. At the next start each such pipeline is built on DXVK's compiler threads as soon as its shaders
  are made, and not in the middle of the picture that needs it. DXVK does that only with `VK_EXT_graphics_pipeline_library`,
  which MoltenVK lacks. On an M4 Pro the first picture with a new small shader takes 13 to 15 ms, 1.1 ms once macOS knows
  it, and 0.26 ms with the list (`tests/python/test_pipelines.py`). `DXVK_PIPELINE_LIST=0` turns it off.
  The compiler threads ran at priority 0 on macOS, below everything else: with all cores busy, 1.5 s were not enough for 60
  pipelines. They have 25 now, where other threads have 31, and the same 60 were ready in each of 4 runs.
- `0022-counts-for-the-kit`: with each picture, Direct3D 9 (and so 8) and 11 (and so 10) tell the kit how many draw calls, passes and
  pipelines there were, for the panel over a game. The kit looks for `kit_dxvk_d3d9_count` and `kit_dxvk_d3d11_count` in the loaded
  libraries and hands over a function; a kit that does not ask, or a library without them, changes nothing
  (`tests/python/test_panel_numbers.py`).
- `0023-pictures-of-the-part-that-shows`: the picture that the kit asks for is the part of the back buffer that the program gives to
  `Present`, when it does so in a window. Programs made with Game Maker 7 have a back buffer as large as the screen and show a part of it
  (`tests/graphics/d3d9/resources.cpp`, case `present_part`).

## Limits
- `IDirect3DSurface9::GetDC` fails: DXVK leaves it out of its native build.
- One display. Full screen never changes the display's mode: the picture is scaled to a large window with black bars, as for DirectDraw. A window of a fixed size that the player lets fill the screen keeps its shape in the same way (`kit_picture_area` in `kit/src/window/screen.c`, for every version of Direct3D). A window that can be resized gets the size of the screen, and the game draws that shape itself.
- On a Mac with a notch, the largest mode is the screen below it (1512 x 950 and 3024 x 1900 on a 14-inch MacBook Pro), because macOS keeps a full-screen window there. A game that saved the whole panel as its mode still gets it, scaled a little.
- `SetCursorProperties` shows no cursor.
- The D3DX functions read `.bmp`, `.dib`, `.tga`, `.png`, `.jpg` (through ImageIO on the Mac) and two-dimensional `.dds`, and round colours where Windows dithers them.
- The adapter calls itself an AMD Radeon RX 6700 XT, DXVK's answer for makers that games do not know.
- The Direct3D 11 host covers the immediate context, textures, buffers, views, shaders, states and queries. Deferred contexts, command lists and unordered access views for compute shaders work. Stream output is refused, and a geometry shader can be made but MoltenVK cannot run it.
- Direct3D 10 and 10.1 have the limits of Direct3D 11 on a Mac: no geometry shaders and no stream output. Direct3D 10 says so when a program makes one (`DXGI_ERROR_UNSUPPORTED`, and a line in the log); Direct3D 11 takes the shader and what it draws is missing. The effects framework (`ID3D10Effect`), state blocks and D3DX10 are not here. Converted programs have a compiler of ours for vertex, pixel and compute shaders of models 4 and 5 (`convert/shaders/hlsl_gen10.cpp`); it refuses other kinds by name.
- With `--clock virtual`, a program that polls a Direct3D 10 or 11 query with `Sleep` in a loop spends no real time there, so on a busy Mac it can give up before the GPU answers. `tests/windows/d3d10.cpp` and `d3d11.cpp` run on the real clock for that reason.
- `D3DReflect` is not part of DXVK. The converter answers it by reading the DXBC RDEF, ISGN and OSGN chunks.
- Direct3D 8 offers vertex shaders 1.1 and pixel shaders up to 1.4, as its cards did. `DrawRectPatch` and `DrawTriPatch` succeed and draw nothing; the caps do not claim patches (`D3DDEVCAPS_RTPATCHES`), so a program that looks does without. `D3DRS_LINEPATTERN` does nothing, and `GetInfo` answers only about the vertex cache. Converted programs cannot store an object as private data (`D3DSPD_IUNKNOWN`).
- D3DX8 was only ever a static library, so a converted game carries its own copy. The kit has none for games built from source.

## Using it
In a game's `CMakeLists.txt`, after `kit_add_game(<name> ...)`, add `kit_use_d3d8(<name>)` for Direct3D 8, `kit_use_d3d9(<name>)` for Direct3D 9, `kit_use_d3d11(<name>)` for Direct3D 11 and DXGI, or `kit_use_d3d10(<name>)` for Direct3D 10, 10.1 and DXGI. The source includes `<d3d8.h>`, `<d3d9.h>`, `<d3dx9.h>` or `<d3d11.h>` as it is.
