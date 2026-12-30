/* Framebuffer 0. On Windows it is the window's; here it is a framebuffer object of the kit, in the size of the window, and the
 * functions below keep a program from noticing.
 *
 * What a program knows as its back buffer is the first color attachment. After SwapBuffers its picture is still there, depth
 * included. The standard leaves that open, but many old games draw only what has changed, or read the picture back, and the
 * usual drivers of their time let them. This is what PFD_SWAP_COPY says, so the pixel formats say it too.
 *
 * GL_FRONT is the same buffer in a program without a back buffer. In the others it becomes a second attachment once it is used.
 *
 * Not the same as on Windows: a context keeps its own buffers. Two contexts that draw the same picture into one window by turns
 * would each show only their part. */
#include "gl_local.h"
#include "../window/clock.h"

#include <string.h>

enum { FRAMEBUFFER = GL_FRAMEBUFFER, SIXTIETH = 16, LARGEST = 16384 };

static const Format *format_of(const Context *c) { return kit_gl_format(c->format); }
static GLint get(GLenum what) { GLint value = 0; return gl.GetIntegerv(what, &value), value; }

/* Names of the kit's own objects. In the old contexts a program may use any name without asking for it first, and most count
 * from 1, so the kit's are far away. A 4.1 context wants its names from glGen. */
static GLuint new_name(const Context *c, void (*generate)(GLsizei, GLuint *))
{
    static GLuint last = 0xffff0000u;
    GLuint name = 0;
    if (c->core) return generate(1, &name), name;
    return --last;
}

/* The helper takes over from the program's context, and gives back. */
static Context *enter(Context *c)
{
    Context *before = kit_gl_context();
    if (before) gl.Flush();
    kit_gl_mac_current(c->helper);
    if (!c->frame.from) c->frame.from = new_name(c, gl.GenFramebuffers), c->frame.to = new_name(c, gl.GenFramebuffers);
    return before;
}
static void leave(const Context *before)
{
    gl.Flush();
    kit_gl_mac_current(before ? before->mac : NULL);
}

/* In the helper: from one buffer to another of the same size. */
static void attach(GLenum target, GLuint framebuffer, GLuint color, GLuint depth, bool stencil)
{
    gl.BindFramebuffer(target, framebuffer);
    gl.FramebufferRenderbuffer(target, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    gl.FramebufferRenderbuffer(target, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    gl.FramebufferRenderbuffer(target, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, stencil ? depth : 0);
}
static GLbitfield parts_of(const Format *format)
{
    return GL_COLOR_BUFFER_BIT | (format->depth ? GL_DEPTH_BUFFER_BIT : 0) | (format->stencil ? GL_STENCIL_BUFFER_BIT : 0);
}

static GLuint new_buffer(const Context *c, GLenum kind, int samples, int width, int height)
{
    GLuint name = new_name(c, gl.GenRenderbuffers);
    gl.BindRenderbuffer(GL_RENDERBUFFER, name);
    gl.RenderbufferStorageMultisample(GL_RENDERBUFFER, samples, kind, width, height);
    return name;
}
static GLuint new_depth(const Context *c, int samples, int width, int height)
{
    const Format *format = format_of(c);
    if (!format->depth) return 0;
    return new_buffer(c, format->stencil ? GL_DEPTH24_STENCIL8 : format->depth == 16 ? GL_DEPTH_COMPONENT16 : GL_DEPTH_COMPONENT24, samples, width, height);
}

static void drop_buffer(GLuint *name) { if (*name) gl.DeleteRenderbuffers(1, name), *name = 0; }

/* In the program's context: gives a framebuffer object its buffers. The ones that the program has bound stay bound. */
static void give_buffers(GLuint framebuffer, GLuint color, GLuint front, GLuint depth, bool stencil)
{
    GLuint draw = (GLuint)get(GL_DRAW_FRAMEBUFFER_BINDING), read = (GLuint)get(GL_READ_FRAMEBUFFER_BINDING);
    attach(FRAMEBUFFER, framebuffer, color, depth, stencil);
    gl.FramebufferRenderbuffer(FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, front);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, read);
}

static void drop_surfaces(Frame *f)
{
    for (int i = 0; i < KIT_GL_SURFACES; ++i) {
        if (f->textures[i]) gl.DeleteTextures(1, &f->textures[i]);
        kit_gl_mac_surface_done(f->surfaces[i]);
        f->textures[i] = 0, f->surfaces[i] = NULL;
    }
    f->shown = -1;
}

static void make(Context *c, int width, int height)
{
    Frame *f = &c->frame, old = *f;
    const Format *format = format_of(c);
    Context *before = enter(c);
    f->color = new_buffer(c, GL_RGBA8, format->samples, width, height);
    f->depth = new_depth(c, format->samples, width, height);
    attach(GL_DRAW_FRAMEBUFFER, f->to, f->color, f->depth, format->stencil);
    gl.Clear(parts_of(format));
    int across = min(width, old.width), down = min(height, old.height);
    if (old.color) { /* what fits of the old picture, from the lower left corner as OpenGL counts */
        attach(GL_READ_FRAMEBUFFER, f->from, old.color, old.depth, format->stencil);
        gl.BlitFramebuffer(0, 0, across, down, 0, 0, across, down, parts_of(format), GL_NEAREST);
    }
    if (old.front) {
        f->front = new_buffer(c, GL_RGBA8, format->samples, width, height);
        attach(GL_READ_FRAMEBUFFER, f->from, old.front, 0, false);
        attach(GL_DRAW_FRAMEBUFFER, f->to, f->front, 0, false);
        gl.Clear(GL_COLOR_BUFFER_BIT);
        gl.BlitFramebuffer(0, 0, across, down, 0, 0, across, down, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    drop_surfaces(f);
    leave(before);
    f->width = width, f->height = height;
    bool first = !f->own;
    if (first) f->own = new_name(c, gl.GenFramebuffers);
    give_buffers(f->own, f->color, f->front, f->depth, format->stencil);
    if (first) gl.BindFramebuffer(FRAMEBUFFER, f->own);
    drop_buffer(&old.color), drop_buffer(&old.front), drop_buffer(&old.depth), drop_buffer(&f->read_color), drop_buffer(&f->read_depth);
}

/* The context is current. */
void kit_frame_check(Context *c)
{
    const Window *window = window_of(c->window);
    int width = window ? SDL_clamp(width_of(window), 1, LARGEST) : c->frame.width, height = window ? SDL_clamp(height_of(window), 1, LARGEST) : c->frame.height;
    if (width && height && (width != c->frame.width || height != c->frame.height)) make(c, width, height);
}

void kit_frame_drop(Context *c)
{
    Frame *f = &c->frame;
    if (f->own) {
        Context *before = enter(c);
        drop_surfaces(f);
        drop_buffer(&f->color), drop_buffer(&f->front), drop_buffer(&f->depth), drop_buffer(&f->read_color), drop_buffer(&f->read_depth);
        leave(before);
    }
    *f = (Frame){.shown = -1};
}

/* Pictures */

static void show(Context *c, GLuint color)
{
    Frame *f = &c->frame;
    int next = (f->shown + 1) % KIT_GL_SURFACES;
    Context *before = enter(c);
    if (!f->surfaces[next]) {
        f->surfaces[next] = kit_gl_mac_surface(f->width, f->height);
        f->textures[next] = new_name(c, gl.GenTextures);
        gl.BindTexture(GL_TEXTURE_RECTANGLE_ARB, f->textures[next]);
        if (f->surfaces[next]) kit_gl_mac_attach(f->surfaces[next]);
    }
    attach(GL_READ_FRAMEBUFFER, f->from, color, 0, false);
    attach(GL_DRAW_FRAMEBUFFER, f->to, 0, 0, false);
    gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE_ARB, f->textures[next], 0);
    gl.BlitFramebuffer(0, 0, f->width, f->height, 0, 0, f->width, f->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (kit_gl_shot_wanted() || !kit_gl_shows_window(c->window)) gl.Finish(); /* the processor reads this one */
    leave(before);
    f->shown = next, f->late = false, f->when = kit_ticks();
    if (f->surfaces[next]) kit_gl_show(c, f->surfaces[next]);
}

void kit_frame_swap(Context *c)
{
    Frame *f = &c->frame;
    if (!f->own) return;
    if (f->front) {
        Context *before = enter(c);
        attach(GL_READ_FRAMEBUFFER, f->from, f->color, 0, false);
        attach(GL_DRAW_FRAMEBUFFER, f->to, f->front, 0, false);
        gl.BlitFramebuffer(0, 0, f->width, f->height, 0, 0, f->width, f->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        leave(before);
    }
    show(c, f->color);
    if (kit_gl_context() == c) kit_frame_check(c);
}

/* A program without a back buffer, or one that draws to the front one, shows its picture with glFlush. It may do that many
 * times for one picture, so the display gets sixty a second and the last one always: that one waits for the next look at
 * the messages. */
static void show_late(void)
{
    int count;
    Context *all = kit_gl_contexts(&count);
    for (int i = 0; i < count; ++i) {
        Frame *f = &all[i].frame;
        if (all[i].used && f->late && kit_ticks() - f->when >= SIXTIETH) show(&all[i], f->front ? f->front : f->color);
    }
}
static void flushed(Context *c)
{
    c->frame.late = true;
    kit_late_pictures = show_late;
    show_late();
}
static bool own_is(GLenum binding, const Context *c) { return c && c->frame.own && (GLuint)get(binding) == c->frame.own; }
static bool draws_to_front(const Context *c)
{
    if (!own_is(GL_DRAW_FRAMEBUFFER_BINDING, c)) return false;
    if (!format_of(c)->doubled) return true;
    return c->frame.front && (get(GL_DRAW_BUFFER) == GL_COLOR_ATTACHMENT1 || get(GL_DRAW_BUFFER1) == GL_COLOR_ATTACHMENT1);
}

void kit_frame_let_go(Context *c)
{
    if (!c->frame.own) return;
    if (draws_to_front(c)) c->frame.late = true;
    if (c->frame.late) show(c, c->frame.front ? c->frame.front : c->frame.color);
}

/* The front buffer of a program that has a back buffer too: what was shown last. */
static void need_front(Context *c)
{
    Frame *f = &c->frame;
    const Format *format = format_of(c);
    if (f->front || !format->doubled) return;
    Context *before = enter(c);
    f->front = new_buffer(c, GL_RGBA8, format->samples, f->width, f->height);
    attach(GL_DRAW_FRAMEBUFFER, f->to, f->front, 0, false);
    gl.Clear(GL_COLOR_BUFFER_BIT);
    if (f->shown >= 0) {
        attach(GL_READ_FRAMEBUFFER, f->from, 0, 0, false);
        gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE_ARB, f->textures[f->shown], 0);
        gl.BlitFramebuffer(0, 0, f->width, f->height, 0, 0, f->width, f->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    leave(before);
    give_buffers(f->own, f->color, f->front, f->depth, format->stencil);
}

/* The program's calls. Each is only reached with a current context. */

static Context *current(void) { return kit_gl_context(); }
static bool own_drawn(void) { return own_is(GL_DRAW_FRAMEBUFFER_BINDING, current()); }
static bool own_read(void) { return own_is(GL_READ_FRAMEBUFFER_BINDING, current()); }

static void APIENTRY own_BindFramebuffer(GLenum target, GLuint name)
{
    Context *c = current();
    gl.BindFramebuffer(target, name || !c ? name : c->frame.own);
}

static void APIENTRY own_DeleteFramebuffers(GLsizei count, const GLuint *names)
{
    Context *c = current();
    gl.DeleteFramebuffers(count, names);
    if (!c) return;
    /* One that was bound leaves framebuffer 0 behind. */
    if (!get(GL_DRAW_FRAMEBUFFER_BINDING)) gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, c->frame.own);
    if (!get(GL_READ_FRAMEBUFFER_BINDING)) gl.BindFramebuffer(GL_READ_FRAMEBUFFER, c->frame.own);
}

/* What a name of a buffer means here: the attachment, GL_FRONT_AND_BACK for two, or a name that is an error on every
 * framebuffer object where it would have been one on Windows. */
static GLenum place_of(GLenum name)
{
    Context *c = current();
    bool doubled = format_of(c)->doubled;
    switch (name) {
    case GL_NONE: return GL_NONE;
    case GL_BACK: case GL_BACK_LEFT: return doubled ? GL_COLOR_ATTACHMENT0 : GL_BACK;
    case GL_FRONT: case GL_FRONT_LEFT: return doubled ? (need_front(c), GL_COLOR_ATTACHMENT1) : GL_COLOR_ATTACHMENT0;
    case GL_LEFT: case GL_FRONT_AND_BACK: return doubled ? (need_front(c), GL_FRONT_AND_BACK) : GL_COLOR_ATTACHMENT0;
    }
    return name >= GL_COLOR_ATTACHMENT0 && name <= GL_COLOR_ATTACHMENT15 ? GL_BACK : name;
}

static void APIENTRY own_DrawBuffer(GLenum name)
{
    if (!own_drawn()) return gl.DrawBuffer(name);
    GLenum place = place_of(name);
    if (place == GL_FRONT_AND_BACK) gl.DrawBuffers(2, (const GLenum[]){GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1});
    else gl.DrawBuffer(place);
}
static void APIENTRY own_DrawBuffers(GLsizei count, const GLenum *names)
{
    GLenum places[16];
    if (!own_drawn() || count < 0 || count > (GLsizei)SDL_arraysize(places)) return gl.DrawBuffers(count, names);
    for (GLsizei i = 0; i < count; ++i) places[i] = names[i] == GL_BACK_LEFT || names[i] == GL_FRONT_LEFT || names[i] == GL_BACK ? place_of(names[i]) : names[i];
    gl.DrawBuffers(count, places);
}
static void APIENTRY own_ReadBuffer(GLenum name)
{
    if (!own_read()) return gl.ReadBuffer(name);
    GLenum place = place_of(name);
    if (place == GL_FRONT_AND_BACK) place = name == GL_LEFT ? GL_COLOR_ATTACHMENT1 : GL_BACK; /* GL_FRONT_AND_BACK cannot be read */
    gl.ReadBuffer(place);
}

/* The names of what lies under framebuffer 0. */
static bool answer(GLenum what, GLint *out)
{
    Context *c = current();
    if (!c) return false;
    bool doubled = format_of(c)->doubled;
    GLint value = 0;
    switch (what) {
    case GL_DRAW_FRAMEBUFFER_BINDING: case GL_READ_FRAMEBUFFER_BINDING:
        value = get(what);
        return *out = (GLuint)value == c->frame.own ? 0 : value, true;
    case GL_DOUBLEBUFFER: return *out = doubled, own_drawn();
    case GL_DRAW_BUFFER: case GL_READ_BUFFER: case GL_DRAW_BUFFER0:
        if (what == GL_READ_BUFFER ? !own_read() : !own_drawn()) return false;
        value = get(what);
        if (what == GL_DRAW_BUFFER && value == GL_COLOR_ATTACHMENT0 && doubled && get(GL_DRAW_BUFFER1) == GL_COLOR_ATTACHMENT1) value = GL_FRONT_AND_BACK;
        else if (value == GL_COLOR_ATTACHMENT0) value = doubled ? GL_BACK : GL_FRONT;
        else if (value == GL_COLOR_ATTACHMENT1) value = GL_FRONT;
        return *out = value, true;
    }
    return false;
}
#define ASK(Name, type) \
    static void APIENTRY own_Get##Name(GLenum what, type *out) \
    { \
        GLint value; \
        if (out && answer(what, &value)) *out = (type)value; \
        else gl.Get##Name(what, out); \
    }
ASK(Integerv, GLint)
ASK(Floatv, GLfloat)
ASK(Doublev, GLdouble)
ASK(Integer64v, GLint64)
static void APIENTRY own_GetBooleanv(GLenum what, GLboolean *out)
{
    GLint value;
    if (out && answer(what, &value)) *out = value != 0;
    else gl.GetBooleanv(what, out);
}

static bool own_target(GLenum target) { return target == GL_READ_FRAMEBUFFER ? own_read() : own_drawn(); }

static void APIENTRY own_GetFramebufferAttachmentParameteriv(GLenum target, GLenum place, GLenum what, GLint *out)
{
    Context *c = current();
    if (!own_target(target)) return gl.GetFramebufferAttachmentParameteriv(target, place, what, out);
    const Format *format = format_of(c);
    bool there = true;
    if (place == GL_DEPTH) place = GL_DEPTH_ATTACHMENT, there = format->depth;
    else if (place == GL_STENCIL) place = GL_STENCIL_ATTACHMENT, there = format->stencil;
    else if (place >= GL_FRONT_LEFT && place <= GL_BACK) place = place_of(place);
    else place = GL_BACK; /* the attachments of a framebuffer object: an error */
    if (place != GL_BACK && what == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE) *out = there ? GL_FRAMEBUFFER_DEFAULT : GL_NONE;
    else gl.GetFramebufferAttachmentParameteriv(target, place, what == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME ? GL_NONE : what, out);
}

static void APIENTRY own_PushAttrib(GLbitfield what)
{
    Context *c = current();
    GLint depth = get(GL_ATTRIB_STACK_DEPTH);
    if (depth < KIT_GL_KEPT)
        c->kept[depth] = (Kept){(own_drawn() ? what & GL_COLOR_BUFFER_BIT : 0) | (own_read() ? what & GL_PIXEL_MODE_BIT : 0), get(GL_DRAW_BUFFER0), get(GL_DRAW_BUFFER1),
                                get(GL_READ_BUFFER)};
    gl.PushAttrib(what);
}
static void APIENTRY own_PopAttrib(void)
{
    GLint depth = get(GL_ATTRIB_STACK_DEPTH) - 1;
    gl.PopAttrib();
    if (depth < 0 || depth >= KIT_GL_KEPT || get(GL_LIST_INDEX)) return; /* a list that is being made would get the calls below */
    const Kept *kept = &current()->kept[depth];
    if (kept->what & GL_COLOR_BUFFER_BIT && own_drawn()) {
        if (kept->second) gl.DrawBuffers(2, (const GLenum[]){(GLenum)kept->draw, (GLenum)kept->second});
        else gl.DrawBuffer((GLenum)kept->draw);
    }
    if (kept->what & GL_PIXEL_MODE_BIT && own_read()) gl.ReadBuffer((GLenum)kept->read);
}

/* Nothing can be attached to framebuffer 0. Apple's own 0 gives the right error. */
static bool lend_zero(GLenum target)
{
    if (!own_target(target)) return false;
    gl.BindFramebuffer(target, 0);
    return true;
}
#define ATTACH(Name, parameters, ...) \
    static void APIENTRY own_##Name parameters \
    { \
        static __typeof__(&own_##Name) call; \
        if (!call) call = (__typeof__(call))kit_gl_mac_function("gl" #Name); \
        bool lent = lend_zero(target); \
        call(__VA_ARGS__); \
        if (lent) gl.BindFramebuffer(target, current()->frame.own); \
    }
ATTACH(FramebufferRenderbuffer, (GLenum target, GLenum place, GLenum kind, GLuint name), target, place, kind, name)
ATTACH(FramebufferTexture, (GLenum target, GLenum place, GLuint name, GLint level), target, place, name, level)
ATTACH(FramebufferTexture1D, (GLenum target, GLenum place, GLenum kind, GLuint name, GLint level), target, place, kind, name, level)
ATTACH(FramebufferTexture2D, (GLenum target, GLenum place, GLenum kind, GLuint name, GLint level), target, place, kind, name, level)
ATTACH(FramebufferTexture3D, (GLenum target, GLenum place, GLenum kind, GLuint name, GLint level, GLint layer), target, place, kind, name, level, layer)
ATTACH(FramebufferTextureLayer, (GLenum target, GLenum place, GLuint name, GLint level, GLint layer), target, place, name, level, layer)

/* Reading several samples a pixel needs one more step on a framebuffer object, where Windows does it unasked. */
static bool lend_resolved(void)
{
    Context *c = current();
    if (!c || !format_of(c)->samples || !own_read()) return false;
    Frame *f = &c->frame;
    const Format *format = format_of(c);
    GLint place = get(GL_READ_BUFFER);
    if (place == GL_NONE) return false;
    Context *before = enter(c);
    bool made = !f->read_color;
    if (made) f->read_color = new_buffer(c, GL_RGBA8, 0, f->width, f->height), f->read_depth = new_depth(c, 0, f->width, f->height);
    attach(GL_READ_FRAMEBUFFER, f->from, place == GL_COLOR_ATTACHMENT1 ? f->front : f->color, f->depth, format->stencil);
    attach(GL_DRAW_FRAMEBUFFER, f->to, f->read_color, f->read_depth, format->stencil);
    gl.BlitFramebuffer(0, 0, f->width, f->height, 0, 0, f->width, f->height, parts_of(format), GL_NEAREST);
    leave(before);
    if (!f->read) f->read = new_name(c, gl.GenFramebuffers);
    if (made) give_buffers(f->read, f->read_color, 0, f->read_depth, format->stencil);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, f->read);
    return true;
}
#define READS(Name, parameters, ...) \
    static void APIENTRY own_##Name parameters \
    { \
        static __typeof__(&own_##Name) call; \
        if (!call) call = (__typeof__(call))kit_gl_mac_function("gl" #Name); \
        bool lent = lend_resolved(); \
        call(__VA_ARGS__); \
        if (lent) gl.BindFramebuffer(GL_READ_FRAMEBUFFER, current()->frame.own); \
    }
READS(ReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *out), x, y, w, h, format, type, out)
READS(CopyPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum type), x, y, w, h, type)
READS(CopyTexImage1D, (GLenum target, GLint level, GLenum format, GLint x, GLint y, GLsizei w, GLint border), target, level, format, x, y, w, border)
READS(CopyTexImage2D, (GLenum target, GLint level, GLenum format, GLint x, GLint y, GLsizei w, GLsizei h, GLint border), target, level, format, x, y, w, h, border)
READS(CopyTexSubImage1D, (GLenum target, GLint level, GLint to, GLint x, GLint y, GLsizei w), target, level, to, x, y, w)
READS(CopyTexSubImage2D, (GLenum target, GLint level, GLint to_x, GLint to_y, GLint x, GLint y, GLsizei w, GLsizei h), target, level, to_x, to_y, x, y, w, h)
READS(CopyTexSubImage3D, (GLenum target, GLint level, GLint to_x, GLint to_y, GLint to_z, GLint x, GLint y, GLsizei w, GLsizei h), target, level, to_x, to_y, to_z, x, y, w, h)

static void APIENTRY own_Flush(void)
{
    Context *c = current();
    gl.Flush();
    if (draws_to_front(c)) flushed(c);
}
static void APIENTRY own_Finish(void)
{
    Context *c = current();
    gl.Finish();
    if (draws_to_front(c)) flushed(c);
}
/* Where a program gets to know its window's new size. */
static void APIENTRY own_Viewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (current()) kit_frame_check(current());
    gl.Viewport(x, y, width, height);
}
static void APIENTRY own_Clear(GLbitfield what)
{
    if (current()) kit_frame_check(current());
    gl.Clear(what);
}

static const GLubyte *APIENTRY own_GetString(GLenum what)
{
    Context *c = current();
    return what == GL_EXTENSIONS && c && !c->core ? (const GLubyte *)kit_gl_extension_string(c) : gl.GetString(what);
}

void *kit_frame_function(const char *name)
{
#define OWN(Name) {"gl" #Name, (void *)own_##Name}
#define SAME(Other, Name) {"gl" #Other, (void *)own_##Name}
    static const struct { const char *name; void *function; } all[] = {
        OWN(BindFramebuffer), SAME(BindFramebufferEXT, BindFramebuffer), OWN(DeleteFramebuffers), SAME(DeleteFramebuffersEXT, DeleteFramebuffers),
        OWN(DrawBuffer), OWN(DrawBuffers), SAME(DrawBuffersARB, DrawBuffers), OWN(ReadBuffer), OWN(PushAttrib), OWN(PopAttrib), OWN(GetIntegerv), OWN(GetFloatv), OWN(GetDoublev),
        OWN(GetInteger64v), OWN(GetBooleanv), OWN(GetFramebufferAttachmentParameteriv),
        SAME(GetFramebufferAttachmentParameterivEXT, GetFramebufferAttachmentParameteriv), OWN(FramebufferRenderbuffer),
        SAME(FramebufferRenderbufferEXT, FramebufferRenderbuffer), OWN(FramebufferTexture), SAME(FramebufferTextureEXT, FramebufferTexture),
        SAME(FramebufferTextureARB, FramebufferTexture), OWN(FramebufferTexture1D), SAME(FramebufferTexture1DEXT, FramebufferTexture1D),
        OWN(FramebufferTexture2D), SAME(FramebufferTexture2DEXT, FramebufferTexture2D), OWN(FramebufferTexture3D),
        SAME(FramebufferTexture3DEXT, FramebufferTexture3D), OWN(FramebufferTextureLayer), SAME(FramebufferTextureLayerEXT, FramebufferTextureLayer),
        SAME(FramebufferTextureLayerARB, FramebufferTextureLayer), OWN(ReadPixels), OWN(CopyPixels), OWN(CopyTexImage1D), OWN(CopyTexImage2D),
        OWN(CopyTexSubImage1D), OWN(CopyTexSubImage2D), OWN(CopyTexSubImage3D), OWN(Flush), OWN(Finish), OWN(Viewport), OWN(Clear), OWN(GetString)};
    for (size_t i = 0; i < SDL_arraysize(all); ++i) if (!strcmp(all[i].name, name)) return all[i].function;
    return NULL;
}
