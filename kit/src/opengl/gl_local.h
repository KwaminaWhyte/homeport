/* What the files of the kit's OpenGL share. */
#ifndef KIT_GL_LOCAL_H
#define KIT_GL_LOCAL_H

#include "../window/window.h"
#include "gl.h"
#include "gl_mac.h"

#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>

/* Apple's functions, as they are, for the kit's own use. */
#define KIT_GL_FUNCTIONS(X) X(BindBuffer) X(BindFramebuffer) X(BindRenderbuffer) X(BindTexture) X(Bitmap) X(BlitFramebuffer) \
    X(CheckFramebufferStatus) X(Clear) X(ClearColor) X(DeleteFramebuffers) X(DeleteRenderbuffers) X(DeleteTextures) X(DrawBuffer) X(DrawBuffers) \
    X(EndList) X(Finish) X(Flush) X(FramebufferRenderbuffer) X(FramebufferTexture2D) X(GenFramebuffers) X(GenRenderbuffers) X(GenTextures) \
    X(GetBooleanv) X(GetDoublev) X(GetFloatv) X(GetFramebufferAttachmentParameteriv) X(GetInteger64v) X(GetIntegerv) X(GetString) X(GetStringi) \
    X(NewList) X(PixelStorei) X(PopAttrib) X(PopClientAttrib) X(PushAttrib) X(PushClientAttrib) X(ReadBuffer) X(ReadPixels) X(RenderbufferStorageMultisample) X(Scissor) X(Viewport)
#define KIT_GL_DECLARE(name) __typeof__(&gl##name) name;
extern struct KitGl { KIT_GL_FUNCTIONS(KIT_GL_DECLARE) } gl;

enum { KIT_GL_SURFACES = 3, KIT_GL_KEPT = 16 /* as deep as glPushAttrib goes */ };

/* What glPushAttrib keeps of framebuffer 0: Apple keeps it for its own framebuffer 0 only. */
typedef struct Kept { GLbitfield what; GLint draw, second, read; } Kept;

/* The drawing buffers of one context. The kit shows them with a second context, the helper, which shares their storage: nothing
 * that the program has set is touched for a picture, its error flag included. */
typedef struct Frame {
    int width, height;
    GLuint color, depth, front; /* renderbuffers. front: only once a program uses GL_FRONT beside a back buffer */
    GLuint own;                 /* the framebuffer object, in the program's context */
    GLuint read, read_color, read_depth; /* with several samples a pixel: one of each, for glReadPixels and the like */
    GLuint from, to;            /* framebuffer objects in the helper */
    void *surfaces[KIT_GL_SURFACES];
    GLuint textures[KIT_GL_SURFACES];
    int shown;                  /* the surface with the last picture, or -1 */
    uint64_t when;
    bool late;                  /* a picture waits for its time: see kit_frame_flushed */
} Frame;

typedef struct Context {
    bool used, core, started;
    void *mac, *helper;
    int format, version; /* 21 for 2.1 */
    DWORD thread;        /* where it is current, or 0 */
    HDC dc;              /* where it draws, or drew last */
    HWND window;
    int interval;
    char *extensions;
    Kept kept[KIT_GL_KEPT];
    Frame frame;
} Context;

typedef struct Format { BYTE doubled, depth, stencil, samples; } Format;

/* wgl.c */
bool kit_gl_start(void); /* false without OpenGL. The player is told once */
Context *kit_gl_context(void); /* the current one, with kit_gl_ready() done, or NULL */
Context *kit_gl_contexts(int *count);
const Format *kit_gl_format(int number);
int kit_gl_format_count(void);

/* gl_frame.c */
void kit_frame_check(Context *context); /* makes the buffers, or gives them the window's new size with what they hold */
void kit_frame_drop(Context *context);
void kit_frame_swap(Context *context);
void kit_frame_let_go(Context *context); /* it is current no longer */
void *kit_frame_function(const char *name);

/* gl_show.c */
void kit_gl_show(Context *context, void *surface);
bool kit_gl_shot_wanted(void);
void kit_gl_no_context(void); /* the last one has gone */
bool kit_gl_shows_window(HWND window); /* the whole of the Mac's window is its place */

/* gl_names.c */
const char *kit_gl_extension_string(Context *context);

#endif
