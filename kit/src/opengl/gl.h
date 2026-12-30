/* OpenGL for programs of Windows, for those who pass a program's calls on: the bridges of converted programs. The wgl calls and
 * the pixel formats are Windows' own functions: see windows.h.
 *
 * The drawing is done by Apple's OpenGL, in contexts without a window. What the program knows as framebuffer 0 is a framebuffer
 * object of the kit, so there is one way to draw for a real window, for a window inside another and for a test without any. The
 * calls that could tell the difference are the kit's own: see gl_frame.c. */
#ifndef KIT_GL_H
#define KIT_GL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The function of that name for the program to call: Apple's, or the kit's in its place. NULL when there is none. */
void *kit_gl_function(const char *name);
/* Before each call. The threads of a converted program take turns on one thread of the Mac, and each has its own current
 * context. False when this one has none: the call then does nothing and returns 0, as on Windows. */
bool kit_gl_ready(void);
/* Whether wglGetProcAddress knows the name in the current context: a function of the version or the extensions it has. */
bool kit_gl_offers(const char *name);
/* Whether opengl32.dll itself has it, for GetProcAddress. */
bool kit_gl_exports(const char *name);
/* The wgl functions that only wglGetProcAddress gives, or NULL. */
void *kit_wgl_extension(const char *name);

#ifdef __cplusplus
}
#endif
#endif
