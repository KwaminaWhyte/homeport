# SkiFree 1.04

Win32 and GDI, C, 3,928 lines. Source edits: none. Game-only settings: none.

## skifree-exe: the original program, converted

`ski32.exe` turned into native code by `convert/`, using none of the source. Settings: none.

It draws the same pictures as the source build, with one exception that is a mistake in the source, not in the conversion. `skifree_decomp.c:2954` works out the window area as height x (bottom - left); the original (0x406033 to 0x406039) uses height x (right - left). Unless the window is square, the source build therefore sometimes leaves out scenery that the original shows. With that word corrected in a scratch copy, 1,200 of 1,200 pictures were identical over six 5-minute games, with resizing, mouse and keys.
