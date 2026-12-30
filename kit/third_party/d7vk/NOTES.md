# Direct3D 3 to 7 on the Mac

D7VK is DXVK with one more part, `src/ddraw`: Direct3D 7, 6, 5 and 3 wrapped round a real DirectDraw, and drawn with a changed Direct3D 9 of its own. Here the real DirectDraw is the kit's, `kit/src/ddraw`. `../dxvk/build.sh`, then `fetch.sh` and `build.sh`, give `out/libdxvk_ddraw.dylib`, which runs on the MoltenVK in `../dxvk/out`.

| Part | Version | Licence |
| --- | --- | --- |
| D7VK | commit ee4fc6bd, on DXVK 3.2.1 | zlib |
| dxbc-spirv, inside DXVK | commit 2ecf5bc9 | MIT, see its `LICENSE` |
| libdisplay-info, inside DXVK | commit e3183192 | MIT |
| SPIR-V and Vulkan headers | as D7VK's submodules | Khronos, MIT and Apache 2.0 |

D7VK carries DirectDraw and Direct3D headers from Wine (LGPL). It is built against ours instead: `kit/include_d3d7`, `kit/include_d3d9`, and `ddraw.h`, `ddraw4.h` and `ddraw7.h` of the kit. `build.sh` makes links to those three, because the kit's `windows.h` beside them must not be found.

## How it is joined to the kit
- The library loads no `ddraw.dll`. It exports only `kit_dxvk_wrap_ddraw`, `kit_dxvk_wrap_clipper` and `kit_dxvk_wrap_devices`, see `kit/src/d3d7/kit_d3d7_host.h`.
- `kit_d3d7_enable` puts the wrapping in DirectDraw's hook, `kit_ddraw_wrap`. From then on each DirectDraw object is given out wrapped. If that fails, the plain 2D object is given out and a line is printed.
- DirectDraw shows the primary surface with SDL's renderer, Direct3D shows its pictures with Metal, and both have a view in the same window. Each Direct3D picture covers the 2D view; any later change of the primary surface, or the end of the last device, brings the 2D view back.
- So that 2D drawing starts from what is on the screen, the last Direct3D picture is kept and copied to the primary surface when something reads or draws there.
- A blit from the render target to the primary surface is shown by Direct3D when it covers the whole screen or window. Every other blit goes through the kit's DirectDraw.
- While a dialog is open, the 2D view lies above Direct3D's picture and is clear except for the dialog (`kit_show_views`).
- A shipped Direct3D 6 game plays with this. It needed no new patch.

## Patches
From `../dxvk/patches`, unchanged: `0001`, `0005`, `0008` and `0009`. Its other patches are about Direct3D 8, 10 and 11, or do not fit D7VK and have a counterpart here.

- `0001-kit-windows-and-headers`: the counterpart of DXVK's `0003`. Windows, sizes and the Metal layer are asked of the program, the headers are ours, and the three functions above take the place of `ddraw.dll`'s own.
- `0002-compare-depth-in-shaders`: the same as DXVK's `0002`, for D7VK's changed shaders.
- `0003-kit-pictures`: what the section above says about pictures. D7VK itself presents over DirectDraw's window and leaves the primary surface as it was.
- `0004-paletted-textures`: D7VK refuses 8-bit paletted textures, and many games before 2000 have no others. They are now offered, and become 32-bit when they are uploaded, again after each change of a palette. A colour key names one entry of the palette, so other entries of the same colour are moved by one step of blue.
- `0005-direct3d-calls-and-values`:
  - Two offscreen surfaces used as render targets in turn shared one picture, since both stood for the only back buffer. The first now has it, and others get a render target of their own.
  - A blit that fills a depth buffer of 24 bits divided by 32 bits, so the depth came out about 256 times too near.
  - Colour keys in 16-bit textures missed because the colour was cut down to a whole number where it had to be rounded, and texture coordinates below zero were rounded the wrong way.
  - With `D3DTBLEND_MODULATE`, the default of Direct3D 3 to 6, the alpha of DXT textures was ignored: a FOURCC format has no flag for it. DXT2 to DXT5 now give theirs. DXT1 multiplies its alpha with that of the vertices, which keeps its transparent colour and counts as no alpha elsewhere.
  - `BeginIndexed` and `Index` of Direct3D 5 and 6 did nothing. `ComputeSphereVisibility` said that everything is visible; it now answers with the flags of the clip union and intersection.
  - A new device that got the address of the old one would have been taken for it, with the old one's textures.
- `0006-kit-execute-buffer-memory`: execute buffers of Direct3D 3 come from the kit's `take_memory` when it has some to give, so that a converted 32-bit program can reach them.

## Limits
- A program that makes the primary surface itself its render target sees nothing of what it draws there.
- A paletted texture is 32-bit in Direct3D's memory. A palette change uploads every paletted texture again when it is next used.
- Texture borders are black, white or nothing, since Metal has no others.
- `Pick` of Direct3D 3, `StartModeTest` and `EvaluateMode` do nothing.
- The menu bar of a window is not shown once Direct3D has the window, as with Direct3D 9.
- Without `DXVK_LOG_LEVEL` and `DXVK_LOG_PATH` it prints errors only.

## Using it
In a game's `CMakeLists.txt`, after `kit_add_game(<name> ...)`, add `kit_use_d3d7(<name>)`. The source includes `<ddraw.h>` and `<d3d.h>` as it is. `kit_use_d3d7(<name> AT_RUN_TIME)` links the same but changes nothing until the program calls `kit_d3d7_enable`, which is what converted games use. Tests are in `tests/graphics/d3d7`.
