# Crate

A turning crate drawn in software and shown through GDI. C, 512 lines, from lowlevel86/3D-Game-Programming at 4605fbd (MIT). Source edits: none. Game-only settings: none.

Drag with the left button to turn it, wheel to move it, Esc to quit. The speckle is the game's own: it keeps only texture pixels brighter than half.

Needed from the kit: `SetDIBitsToDevice`, mouse button release and wheel messages, `WM_PAINT` and `WM_ACTIVATE` in `DefWindowProc`, a window that cannot be resized when its style says so (its canvas is a fixed size), and starting in the program's own folder.
