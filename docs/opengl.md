# OpenGL

Converted programs of 32 and 64 bits draw with the OpenGL that macOS still has. Apple stopped adding to it in 2013 and may take it out one day; the player is then told so, and nothing crashes.

| What a program asks for | What it gets |
|---|---|
| A plain context, as nearly all games before 2010 | Version 2.1 with every older function, GLSL 1.20 and Apple's extensions |
| Version 3.0 or 3.1 "forward compatible", or 3.2 to 4.1 "core" | Version 4.1 core, without the older functions |
| Version 3.0 and later together with the older functions | Refused, with the error Windows' drivers give. macOS has no such version |
| Version 4.2 and later | Refused, the same way |

`wglGetProcAddress` gives a function only when this Mac has it. The list is made from Khronos' header by `kit/src/opengl/gl_names.py`.

## How it works

- Every context draws into buffers of our own, never into a window. What the program knows as framebuffer 0 is one of them, and the kit hides that: names, bindings, `GL_BACK` and `GL_FRONT`, attachments and errors come out as on Windows.
- `SwapBuffers` copies the back buffer into a surface that Metal shows, scaled to the window. A second context does the copying, so neither the program's state nor its error flag changes. The back buffer keeps its picture, which old games rely on.
- After a swap each other thread of the program gets a turn, as on Windows, where the thread that waits for the display leaves the processor to them. OpenTTD's own thread never ran without it on the tests' clock.
- Runs without a visible window take the same path, so `--shot` and the tests see what a player would.
- `kit/src/opengl/` has the contexts and buffers, `convert/bridge/bridge_gl.cpp`, `bridge_glu.cpp` and `bridge_wgl.cpp` the calls of 32-bit programs, `bridge64_gl.cpp` those of 64-bit ones.
- Both bridges are made from the same lists, `gl_names.inc` and `convert/shared/glu_calls.inc`. A 64-bit program gets the Mac's own addresses, for a mapped buffer too. Nothing is copied for it.

## Limits

- Each context has its own buffers, also when two draw to one window.
- No accumulation buffer, no layers or palettes, no buffers off the screen (`WGL_ARB_pbuffer`). `wglUseFontOutlines` makes letters as shapes or lines (`kit/src/opengl/gl_outlines.c`); without a depth they have a front alone.
- GLU has its tessellator (`convert/shared/glu_tess.h`, for both sizes of program; Apple's own does the work), and no NURBS yet. An error callback for a quadric is accepted and never called.
- At most 4 samples for each point. A swap interval above 1 counts as 1.
- Newer versions than Apple's could come from Mesa's Zink, which draws through Vulkan, as DXVK does. Not tried.

## Checked with

- `tests/windows/opengl.cpp`, a program of our own that draws and reads its pictures back, on both clocks, and once as on a macOS without OpenGL. `tests/windows64/opengl.cpp` is the same program for 64 bits, with checks of its own.
- TUMIKI Fighters (SDL 1.2): title and first stage. Wolfenstein: Enemy Territory: film, menu, and a minute on a map as a soldier. Both in runs without a window, TUMIKI with stand-ins for calls outside OpenGL that the converter lacked on 29 December 2026.
- OpenTTD 16.0 (64 bits) with its own OpenGL driver, `-v win32-opengl`: title and a new game, without a window. Beside its plain driver at the same moment the cursor and the colours are the same; the water was one step of its animation apart, the date one day, and 375 pixels of blended text and edges in the title by at most 16 of 255 levels.
- Warzone 2100 4.7.0 (64 bits), version 4.1: menu and 47 seconds of its tutorial map, without a window.
- Not yet: any game in a window on a real screen, so scaling, gamma and the wait for the display have been seen by no one.
