/* What wglGetProcAddress and GL_EXTENSIONS tell: the functions of the context's version and of the extensions that the Mac has,
 * and no others. */
#include "gl_local.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Name { const char *name; int version; const char *extension; } Name;
static const Name names[] = {
#define GL(name, version, extension, kind) {#name, version, extension},
#include "gl_names.inc"
#undef GL
};

static int compare(const void *key, const void *entry) { return strcmp(key, ((const Name *)entry)->name); }
static const Name *find(const char *name) { return bsearch(name, names, SDL_arraysize(names), sizeof *names, compare); }

/* The Quake 3 family looks for this one of wgl's among those of OpenGL. */
const char *kit_gl_extension_string(Context *context)
{
    if (context->extensions) return context->extensions;
    SDL_asprintf(&context->extensions, "%s WGL_EXT_swap_control", (const char *)gl.GetString(GL_EXTENSIONS));
    return context->extensions;
}

static bool has(Context *context, const char *extension)
{
    if (context->core) {
        GLint count = 0;
        gl.GetIntegerv(GL_NUM_EXTENSIONS, &count);
        for (GLint i = 0; i < count; ++i) if (!strcmp((const char *)gl.GetStringi(GL_EXTENSIONS, (GLuint)i), extension)) return true;
        return false;
    }
    size_t length = strlen(extension);
    for (const char *at = kit_gl_extension_string(context); at && (at = strstr(at, extension)); at += length)
        if (at[length] == ' ' || !at[length]) return true;
    return false;
}

bool kit_gl_offers(const char *name)
{
    Context *context = kit_gl_context();
    const Name *entry = context && name ? find(name) : NULL;
    if (!entry || entry->version == 11) return false; /* those are in opengl32.dll itself */
    return (entry->version && entry->version <= context->version) || (*entry->extension && has(context, entry->extension));
}

bool kit_gl_exports(const char *name)
{
    const Name *entry = find(name);
    return entry ? entry->version == 11 : !kit_wgl_extension(name);
}

void *kit_gl_function(const char *name)
{
    void *own = kit_gl_start() ? kit_frame_function(name) : NULL;
    return own ? own : kit_gl_mac_function(name);
}

PROC WINAPI wglGetProcAddress(LPCSTR name)
{
    void *function = !name || !kit_gl_ready() ? NULL : !strncmp(name, "wgl", 3) ? kit_wgl_extension(name) : kit_gl_offers(name) ? kit_gl_function(name) : NULL;
    if (!function) SetLastError(127); /* ERROR_PROC_NOT_FOUND */
    return (PROC)function;
}
