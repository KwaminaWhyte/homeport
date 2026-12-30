// What the bridges for 32-bit and for 64-bit programs share for OpenGL. Include it after the bridge's own header.
#ifndef CONVERT_GL_LIST_H
#define CONVERT_GL_LIST_H

#include "../../kit/src/opengl/gl.h"

#define GL_GLEXT_PROTOTYPES
#pragma push_macro("_WIN64")
#undef _WIN64 // with it GLintptr and GLint64 are the same type, and a 32-bit program gives them in different sizes
#include <SDL3/SDL_opengl.h>
#pragma pop_macro("_WIN64")

struct GLUquadric; // its insides are Apple's own
// For glu_calls.inc.
using Quadric = GLUquadric;
#define DOUBLES3 GLdouble, GLdouble, GLdouble
#define MATRICES const GLdouble *, const GLdouble *, const GLint *

// What the pointers of a function in kit/src/opengl/gl_names.inc are. Vertices to Indirect: an offset instead while a buffer is
// bound to that target. Handles: each void * is a GLhandleARB, which is a number of 32 bits on Windows. Own: written out in
// bridge_gl.cpp for 32-bit programs.
enum class Kind { Plain, Vertices, Indices, Unpack, Pack, Indirect, Handles, Own };

#endif
