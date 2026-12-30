/* What the kit's OpenGL needs of the Mac, in plain types: the Mac's headers and the Windows ones cannot meet in one file. */
#ifndef KIT_GL_MAC_H
#define KIT_GL_MAC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Apple's OpenGL is opened when a program first asks for it. False on a macOS that no longer has it. */
bool kit_gl_mac_start(void);
void *kit_gl_mac_function(const char *name); /* gl and glu functions */
/* Contexts without a window: they draw into framebuffer objects only. core: 4.1 without the old functions, else 2.1 with them. */
void *kit_gl_mac_create(bool core, void *share);
void kit_gl_mac_destroy(void *context);
bool kit_gl_mac_copy(void *from, void *to, unsigned mask); /* what a glPushAttrib of that mask would keep */
void kit_gl_mac_current(void *context); /* of this thread of the Mac; NULL for none */

/* A picture that OpenGL draws and Metal shows, without a copy between them. Its first row is the lowest, as in OpenGL. */
void *kit_gl_mac_surface(int width, int height);
void kit_gl_mac_surface_done(void *surface);
bool kit_gl_mac_attach(void *surface); /* it becomes the image of the GL_TEXTURE_RECTANGLE that is bound */

/* Shows a surface in part of a layer that has width times height pixels, black around it. levels: 256 for red, for green and for
 * blue, or NULL. wait: for the display, as with a swap interval of 1. */
void kit_gl_mac_show(void *layer, void *surface, int width, int height, const int area[4], bool smooth, const float *levels, bool wait);
/* The same picture into memory, 32-bit XRGB with its first row at the top. Works without a window. */
bool kit_gl_mac_picture(void *surface, int width, int height, const float *levels, uint32_t *out);

#endif
