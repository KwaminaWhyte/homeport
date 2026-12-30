/* Pixel formats and contexts: GDI's part of OpenGL and that of opengl32.dll.
 *
 * Apple has two kinds of contexts: 2.1 with every function since 1.0, and 4.1 without those that 3.1 took away. A program that
 * names no version gets the first, as nearly all older ones do. One that asks for 3.0 or later together with the old functions
 * gets an error, as from a driver that lacks it. */
#include "gl_local.h"
#include "../window/pace.h"

#include <stdio.h>
#include <string.h>

enum { CONTEXTS = 64, FIRST_HANDLE = 0x9100, ERROR_BAD_VERSION = 0x2095, ERROR_BAD_PROFILE = 0x2096 };

struct KitGl gl;
static Context contexts[CONTEXTS];
static _Thread_local struct { DWORD thread; Context *context; } now; /* what the Mac's own thread has current */

/* The ones with several samples come last: a PIXELFORMATDESCRIPTOR cannot ask for them. */
static const Format formats[] = {
    {1, 24, 8, 0}, {1, 24, 0, 0}, {1, 16, 0, 0}, {1, 0, 0, 0}, {0, 24, 8, 0}, {0, 24, 0, 0}, {0, 16, 0, 0}, {0, 0, 0, 0},
    {1, 24, 8, 2}, {1, 24, 8, 4}, {1, 24, 0, 2}, {1, 24, 0, 4}, {1, 0, 0, 2}, {1, 0, 0, 4}, {0, 24, 8, 2}, {0, 24, 8, 4}};

const Format *kit_gl_format(int number) { return number >= 1 && number <= (int)SDL_arraysize(formats) ? &formats[number - 1] : NULL; }
int kit_gl_format_count(void) { return (int)SDL_arraysize(formats); }
Context *kit_gl_contexts(int *count) { return *count = CONTEXTS, contexts; }

bool kit_gl_start(void)
{
    static bool tried, there;
    if (tried) return there;
    tried = there = true;
#define FIND(name) there = there && (gl.name = (__typeof__(gl.name))kit_gl_mac_function("gl" #name)) != NULL;
    KIT_GL_FUNCTIONS(FIND)
    if (!there) kit_say("This game draws with OpenGL, and this version of macOS does not have it.");
    return there;
}

/* Pixel formats */

static Window *window_with(HDC dc)
{
    for (int i = 0; dc && i < WINDOWS; ++i) if (kit_windows[i].used && kit_windows[i].dc == dc) return &kit_windows[i];
    return NULL;
}

/* Lower is nearer. What is asked for and missing counts more than what is there and was not asked for. */
static int distance(const Format *have, const PIXELFORMATDESCRIPTOR *want)
{
    int off = 0;
    if (!(want->dwFlags & PFD_DOUBLEBUFFER_DONTCARE) && have->doubled != ((want->dwFlags & PFD_DOUBLEBUFFER) != 0)) off += 10000;
    if (!(want->dwFlags & PFD_DEPTH_DONTCARE)) {
        if (want->cDepthBits && !have->depth) off += 5000;
        off += have->depth < want->cDepthBits ? (want->cDepthBits - have->depth) * 20 : have->depth - want->cDepthBits;
    }
    if (want->cStencilBits && !have->stencil) off += 2000;
    if (!want->cStencilBits && have->stencil) off += 1;
    return off;
}

int WINAPI ChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *want)
{
    if (!dc || !want) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    if (!kit_gl_start()) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), 0;
    int best = 0, nearest = 0;
    for (int i = 0; i < (int)SDL_arraysize(formats) && !formats[i].samples; ++i) {
        int off = distance(&formats[i], want);
        if (!best || off < nearest) best = i + 1, nearest = off;
    }
    return best;
}

int WINAPI DescribePixelFormat(HDC dc, int number, UINT size, LPPIXELFORMATDESCRIPTOR out)
{
    if (!dc || !kit_gl_start()) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), 0;
    if (!out) return kit_gl_format_count();
    const Format *format = kit_gl_format(number);
    if (!format || size < sizeof *out) return SetLastError(format ? ERROR_INVALID_PARAMETER : ERROR_INVALID_PIXEL_FORMAT), 0;
    *out = (PIXELFORMATDESCRIPTOR){.nSize = sizeof *out, .nVersion = 1, .iPixelType = PFD_TYPE_RGBA, .cColorBits = 32, .cRedBits = 8, .cRedShift = 16,
        .cGreenBits = 8, .cGreenShift = 8, .cBlueBits = 8, .cAlphaBits = 8, .cAlphaShift = 24, .cDepthBits = format->depth, .cStencilBits = format->stencil,
        .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_SUPPORT_COMPOSITION | (format->doubled ? PFD_DOUBLEBUFFER | PFD_SWAP_COPY : 0)};
    return kit_gl_format_count();
}

int WINAPI GetPixelFormat(HDC dc)
{
    const Window *window = window_with(dc);
    if (!window || !window->pixel_format) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), 0;
    return window->pixel_format;
}

/* Once for each window: another one later is an error on Windows too. */
BOOL WINAPI SetPixelFormat(HDC dc, int number, const PIXELFORMATDESCRIPTOR *want)
{
    (void)want;
    Window *window = window_with(dc);
    if (!window || !kit_gl_start() || !kit_gl_format(number) || (window->pixel_format && window->pixel_format != number))
        return SetLastError(ERROR_INVALID_PIXEL_FORMAT), FALSE;
    window->pixel_format = number;
    return TRUE;
}

/* Contexts */

static Context *context_of(HGLRC handle)
{
    uintptr_t at = (uintptr_t)handle - FIRST_HANDLE;
    return at < CONTEXTS && contexts[at].used ? &contexts[at] : NULL;
}
static HGLRC handle_of_context(const Context *context) { return context ? (HGLRC)(uintptr_t)(FIRST_HANDLE + (context - contexts)) : NULL; }

static Context *current_of(DWORD thread)
{
    for (int i = 0; i < CONTEXTS; ++i) if (contexts[i].used && contexts[i].thread == thread) return &contexts[i];
    return NULL;
}

/* A turn that ends is also where the other threads must be able to see what this one made. */
static void turn_to(DWORD thread, Context *context)
{
    if (now.context && now.context != context) gl.Flush();
    kit_gl_mac_current(context ? context->mac : NULL);
    now.thread = thread, now.context = context;
}

bool kit_gl_ready(void)
{
    DWORD thread = GetCurrentThreadId();
    if (thread != now.thread) {
        Context *context = current_of(thread);
        if (context != now.context) turn_to(thread, context);
        now.thread = thread;
    }
    return now.context != NULL;
}

Context *kit_gl_context(void) { return kit_gl_ready() ? now.context : NULL; }

static HGLRC create(HDC dc, Context *share, bool core)
{
    static int last;
    const Window *window = window_with(dc);
    if (!window || !window->pixel_format || !kit_gl_start()) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), NULL;
    Context *context = NULL;
    for (int i = 0; i < CONTEXTS && !context; ++i) {
        int at = (last + i) % CONTEXTS; /* a handle that has just gone does not come back at once */
        if (!contexts[at].used) context = &contexts[at], last = at + 1;
    }
    void *mac = context ? kit_gl_mac_create(core, share ? share->mac : NULL) : NULL, *helper = mac ? kit_gl_mac_create(core, mac) : NULL;
    if (!helper) return kit_gl_mac_destroy(mac), SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
    *context = (Context){.used = true, .core = core, .mac = mac, .helper = helper, .format = window->pixel_format, .interval = 1, .frame.shown = -1,
                         .version = core ? 41 : 21};
    return handle_of_context(context);
}

HGLRC WINAPI wglCreateContext(HDC dc) { return create(dc, NULL, false); }
HGLRC WINAPI wglCreateLayerContext(HDC dc, int layer) { return layer ? SetLastError(ERROR_INVALID_PIXEL_FORMAT), NULL : create(dc, NULL, false); }

BOOL WINAPI wglMakeCurrent(HDC dc, HGLRC handle)
{
    DWORD thread = GetCurrentThreadId();
    if (!handle) {
        Context *before = kit_gl_context();
        if (before) kit_frame_let_go(before), before->thread = 0, turn_to(thread, NULL);
        return TRUE;
    }
    Context *context = context_of(handle);
    const Window *window = window_with(dc);
    if (!context) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    if (context->thread && context->thread != thread) return SetLastError(ERROR_BUSY), FALSE;
    if (!window || window->pixel_format != context->format) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), FALSE;
    Context *before = kit_gl_context();
    if (before && before != context) kit_frame_let_go(before), before->thread = 0;
    context->thread = thread, context->dc = dc, context->window = handle_of(window);
    turn_to(thread, context);
    kit_frame_check(context);
    if (!context->started) {
        context->started = true;
        gl.Viewport(0, 0, context->frame.width, context->frame.height);
        gl.Scissor(0, 0, context->frame.width, context->frame.height);
    }
    return TRUE;
}

BOOL WINAPI wglDeleteContext(HGLRC handle)
{
    Context *context = context_of(handle);
    if (!context) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    if (context->thread && context->thread != GetCurrentThreadId()) return SetLastError(ERROR_BUSY), FALSE;
    if (context->thread) wglMakeCurrent(NULL, NULL);
    kit_frame_drop(context);
    kit_gl_mac_destroy(context->helper);
    kit_gl_mac_destroy(context->mac);
    SDL_free(context->extensions);
    *context = (Context){0};
    for (int i = 0; i < CONTEXTS; ++i) if (contexts[i].used) return TRUE;
    kit_gl_no_context();
    return TRUE;
}

/* The Mac decides on sharing when a context is made, so the second one is made again. Windows allows this only while it holds
 * nothing of its own. What it has set, if a program has used it already, goes along. */
BOOL WINAPI wglShareLists(HGLRC one, HGLRC other)
{
    Context *from = context_of(one), *to = context_of(other);
    if (!from || !to) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    if (from == to || from->core != to->core || (to->thread && to->thread != GetCurrentThreadId())) return SetLastError(ERROR_BUSY), FALSE;
    void *mac = kit_gl_mac_create(to->core, from->mac), *helper = mac ? kit_gl_mac_create(to->core, mac) : NULL;
    if (!helper) return kit_gl_mac_destroy(mac), SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    kit_gl_ready();
    bool current = now.context == to;
    if (to->started) kit_gl_mac_copy(to->mac, mac, GL_ALL_ATTRIB_BITS);
    kit_frame_drop(to);
    if (current) turn_to(GetCurrentThreadId(), NULL);
    kit_gl_mac_destroy(to->helper);
    kit_gl_mac_destroy(to->mac);
    to->mac = mac, to->helper = helper;
    if (current) turn_to(GetCurrentThreadId(), to), kit_frame_check(to);
    return TRUE;
}

BOOL WINAPI wglCopyContext(HGLRC one, HGLRC other, UINT mask)
{
    const Context *from = context_of(one), *to = context_of(other);
    if (!from || !to || to->thread) return SetLastError(from && to ? ERROR_BUSY : ERROR_INVALID_HANDLE), FALSE;
    return kit_gl_mac_copy(from->mac, to->mac, mask);
}

HGLRC WINAPI wglGetCurrentContext(void) { return handle_of_context(kit_gl_context()); }
HDC WINAPI wglGetCurrentDC(void)
{
    const Context *context = kit_gl_context();
    return context ? context->dc : NULL;
}

/* The context need not be current: a program may let go of it first. */
BOOL WINAPI SwapBuffers(HDC dc)
{
    const Window *window = window_with(dc);
    if (!window || !window->pixel_format) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), FALSE;
    Context *context = kit_gl_context();
    for (int i = 0; (!context || context->dc != dc) && i < CONTEXTS; ++i)
        if (contexts[i].used && contexts[i].started && contexts[i].dc == dc) context = &contexts[i];
    if (context && context->dc == dc) kit_frame_swap(context);
    kit_pace_with_threads(); /* some programs never let their other threads in anywhere else */
    return TRUE;
}
BOOL WINAPI wglSwapLayerBuffers(HDC dc, UINT planes) { return planes & 1 ? SwapBuffers(dc) : TRUE; } /* 1: the main plane */

int WINAPI wglChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *want) { return ChoosePixelFormat(dc, want); }
int WINAPI wglDescribePixelFormat(HDC dc, int number, UINT size, LPPIXELFORMATDESCRIPTOR out) { return DescribePixelFormat(dc, number, size, out); }
int WINAPI wglGetPixelFormat(HDC dc) { return GetPixelFormat(dc); }
BOOL WINAPI wglSetPixelFormat(HDC dc, int number, const PIXELFORMATDESCRIPTOR *want) { return SetPixelFormat(dc, number, want); }
BOOL WINAPI wglSwapBuffers(HDC dc) { return SwapBuffers(dc); }

/* What the extensions add */

static BOOL WINAPI swap_interval(int interval)
{
    Context *context = kit_gl_context();
    if (interval < 0 || !context) return SetLastError(interval < 0 ? ERROR_INVALID_DATA : ERROR_INVALID_HANDLE), FALSE;
    context->interval = interval;
    return TRUE;
}
static int WINAPI get_swap_interval(void)
{
    const Context *context = kit_gl_context();
    return context ? context->interval : 0;
}

static const char *WINAPI extensions_ext(void)
{
    return "WGL_ARB_extensions_string WGL_EXT_extensions_string WGL_EXT_swap_control WGL_ARB_pixel_format WGL_ARB_multisample "
           "WGL_ARB_create_context WGL_ARB_create_context_profile";
}
static const char *WINAPI extensions_arb(HDC dc) { return dc ? extensions_ext() : (SetLastError(ERROR_INVALID_HANDLE), NULL); }

/* The value of a WGL_ARB_pixel_format attribute. how: 0 when a wish must be met exactly, 1 when more will do, 2 for any. */
static bool attribute(const Format *format, int name, int *value, int *how)
{
    enum { FULL = 0x2027, COPY = 0x2029, RGBA = 0x202b };
    static const struct { short name, value; BYTE how; } fixed[] = {
        {0x2001, 1, 0}, {0x2002, 0, 0}, {0x2003, FULL, 0}, {0x2004, 0, 0}, {0x2005, 0, 0}, {0x2006, 0, 0}, {0x2007, COPY, 2}, {0x2008, 0, 1}, {0x2009, 0, 1},
        {0x200a, 0, 0}, {0x200c, 1, 2}, {0x200d, 1, 2}, {0x200e, 1, 2}, {0x200f, 0, 0}, {0x2010, 1, 0}, {0x2012, 0, 0}, {0x2013, RGBA, 0}, {0x2014, 32, 1},
        {0x2015, 8, 1}, {0x2016, 16, 2}, {0x2017, 8, 1}, {0x2018, 8, 2}, {0x2019, 8, 1}, {0x201a, 0, 2}, {0x201b, 8, 1}, {0x201c, 24, 2}, {0x201d, 0, 1},
        {0x201e, 0, 1}, {0x201f, 0, 1}, {0x2020, 0, 1}, {0x2021, 0, 1}, {0x2024, 0, 1}};
    *how = 1;
    if (name == 0x2000) return *value = kit_gl_format_count(), *how = 2, true;
    if (name == 0x2011) return *value = format->doubled, *how = 0, true;
    if (name == 0x2022) return *value = format->depth, true;
    if (name == 0x2023) return *value = format->stencil, true;
    if (name == 0x2041) return *value = format->samples != 0, true;
    if (name == 0x2042) return *value = format->samples, true;
    for (size_t i = 0; i < SDL_arraysize(fixed); ++i) if (fixed[i].name == name) return *value = fixed[i].value, *how = fixed[i].how, true;
    return false;
}

static BOOL WINAPI get_attributes(HDC dc, int number, int layer, UINT count, const int *names, int *out)
{
    const Format *format = kit_gl_format(count == 1 && names && *names == 0x2000 ? 1 : number);
    int how;
    if (!dc || !format || layer || !names || !out) return SetLastError(ERROR_INVALID_PIXEL_FORMAT), FALSE;
    for (UINT i = 0; i < count; ++i) if (!attribute(format, names[i], &out[i], &how)) return SetLastError(ERROR_INVALID_DATA), FALSE;
    return TRUE;
}
static BOOL WINAPI get_attributes_float(HDC dc, int number, int layer, UINT count, const int *names, float *out)
{
    for (UINT i = 0; i < count; ++i) {
        int value;
        if (!out || !get_attributes(dc, number, layer, 1, names ? names + i : NULL, &value)) return FALSE;
        out[i] = (float)value;
    }
    return TRUE;
}

/* True when the format has all that is asked for; *known is false for an attribute that nobody here knows. */
static bool fits(const Format *format, int name, int wanted, bool *known)
{
    int value, how;
    if (!attribute(format, name, &value, &how)) return *known = false;
    return how == 2 || (how ? value >= wanted : value == wanted);
}

static BOOL WINAPI choose_format(HDC dc, const int *whole, const float *parts, UINT room, int *out, UINT *count)
{
    if (!dc || !out || !count || !kit_gl_start()) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *count = 0;
    /* Several samples only for who asks, and then the least that will do. The rest comes in the order of the list. */
    static const BYTE samples[] = {0, 2, 4};
    for (size_t pass = 0; pass < SDL_arraysize(samples); ++pass) {
        for (int number = 1; number <= kit_gl_format_count() && *count < room; ++number) {
            const Format *format = kit_gl_format(number);
            bool good = format->samples == samples[pass], known = true;
            for (const int *at = whole; good && at && *at; at += 2) good = fits(format, at[0], at[1], &known);
            for (const float *at = parts; good && at && *at != 0; at += 2) good = fits(format, (int)at[0], (int)at[1], &known);
            if (!known) return SetLastError(ERROR_INVALID_DATA), FALSE;
            if (good) out[(*count)++] = number;
        }
    }
    return TRUE;
}

static HGLRC WINAPI create_with(HDC dc, HGLRC share, const int *wishes)
{
    int major = 1, minor = 0, flags = 0, profile = 1;
    for (; wishes && *wishes; wishes += 2) {
        if (wishes[0] == 0x2091) major = wishes[1];
        else if (wishes[0] == 0x2092) minor = wishes[1];
        else if (wishes[0] == 0x2094) flags = wishes[1];
        else if (wishes[0] == 0x9126) profile = wishes[1];
        else if (wishes[0] != 0x2093) return SetLastError(ERROR_INVALID_PARAMETER), NULL; /* 2093 is the layer */
    }
    int version = major * 10 + minor;
    bool has_core = version >= 32 && profile == 1, forward = version >= 30 && flags & 2;
    if (share && !context_of(share)) return SetLastError(ERROR_INVALID_HANDLE), NULL;
    if (version < 10 || version > 41) return SetLastError(ERROR_BAD_VERSION), NULL;
    if (version >= 32 && profile != 1 && profile != 2) return SetLastError(ERROR_BAD_PROFILE), NULL;
    bool core = has_core || forward || version == 31;
    if (version > 21 && !core) return SetLastError(version >= 32 ? ERROR_BAD_PROFILE : ERROR_BAD_VERSION), NULL;
    if (share && context_of(share)->core != core) return SetLastError(ERROR_INVALID_HANDLE), NULL;
    return create(dc, context_of(share), core);
}

void *kit_wgl_extension(const char *name)
{
    static const struct { const char *name; void *function; } all[] = {
        {"wglGetExtensionsStringARB", (void *)extensions_arb}, {"wglGetExtensionsStringEXT", (void *)extensions_ext},
        {"wglSwapIntervalEXT", (void *)swap_interval}, {"wglGetSwapIntervalEXT", (void *)get_swap_interval},
        {"wglGetPixelFormatAttribivARB", (void *)get_attributes}, {"wglGetPixelFormatAttribfvARB", (void *)get_attributes_float},
        {"wglChoosePixelFormatARB", (void *)choose_format}, {"wglCreateContextAttribsARB", (void *)create_with}};
    for (size_t i = 0; i < SDL_arraysize(all); ++i) if (!strcmp(all[i].name, name)) return all[i].function;
    return NULL;
}
