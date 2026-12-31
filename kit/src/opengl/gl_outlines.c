/* wglUseFontOutlines: a display list for each letter of the device context's font, as a solid shape or as its lines. */
#include "gl_local.h"
#include "letters.h"

typedef struct Drawing {
    void(APIENTRY *begin)(GLenum), (APIENTRY *end)(void), (APIENTRY *vertex)(GLfloat, GLfloat, GLfloat), (APIENTRY *normal)(GLfloat, GLfloat, GLfloat), (APIENTRY *move)(GLfloat, GLfloat, GLfloat);
} Drawing;

/* The front is at 0 and looks towards who looks along the negative z axis, as OpenGL does. The back is at -extrusion. */
static void solid(const Drawing *gl_, const KitLetter *letter, float extrusion)
{
    gl_->begin(GL_TRIANGLES);
    gl_->normal(0, 0, 1);
    for (int i = 0; i < letter->triangle_points; ++i) gl_->vertex(letter->triangles[i].x, letter->triangles[i].y, 0);
    if (extrusion > 0) {
        gl_->normal(0, 0, -1);
        for (int i = letter->triangle_points - 1; i >= 0; --i) gl_->vertex(letter->triangles[i].x, letter->triangles[i].y, -extrusion);
    }
    gl_->end();
    if (extrusion <= 0) return;
    gl_->begin(GL_QUADS);
    const POINTFLOAT *p = letter->points;
    for (int row = 0; row < letter->row_count; p += letter->rows[row++]) {
        const int count = letter->rows[row];
        for (int i = 0; i < count; ++i) {
            const POINTFLOAT a = p[i], b = p[(i + 1) % count], from = kit_letter_normal(p, count, i, false), to = kit_letter_normal(p, count, i, true);
            gl_->normal(from.x, from.y, 0), gl_->vertex(a.x, a.y, 0), gl_->vertex(a.x, a.y, -extrusion);
            gl_->normal(to.x, to.y, 0), gl_->vertex(b.x, b.y, -extrusion), gl_->vertex(b.x, b.y, 0);
        }
    }
    gl_->end();
}
static void lines(const Drawing *gl_, const KitLetter *letter, float extrusion)
{
    const POINTFLOAT *p = letter->points;
    for (int row = 0; row < letter->row_count; p += letter->rows[row++]) {
        for (int side = 0; side < (extrusion > 0 ? 2 : 1); ++side) {
            gl_->begin(GL_LINE_LOOP);
            for (int i = 0; i < letter->rows[row]; ++i) gl_->vertex(p[i].x, p[i].y, side ? -extrusion : 0);
            gl_->end();
        }
        if (extrusion <= 0) continue;
        gl_->begin(GL_LINES);
        for (int i = 0; i < letter->rows[row]; ++i) gl_->vertex(p[i].x, p[i].y, 0), gl_->vertex(p[i].x, p[i].y, -extrusion);
        gl_->end();
    }
}

static BOOL outlines(HDC dc, DWORD first, DWORD count, DWORD list, float deviation, float extrusion, int format, LPGLYPHMETRICSFLOAT metrics, bool wide)
{
    const Context *context = kit_gl_context();
    if (!context || context->core) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    if (!count || !(deviation >= 0) || !(extrusion >= 0) || (format != WGL_FONT_LINES && format != WGL_FONT_POLYGONS)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    static const char *const names[] = {"glBegin", "glEnd", "glVertex3f", "glNormal3f", "glTranslatef"};
    void *found[SDL_arraysize(names)];
    Drawing drawing;
    SDL_COMPILE_TIME_ASSERT(drawing, sizeof drawing == sizeof found);
    for (size_t i = 0; i < SDL_arraysize(names); ++i) if (!(found[i] = kit_gl_function(names[i]))) return SetLastError(ERROR_NOT_SUPPORTED), FALSE;
    memcpy(&drawing, found, sizeof drawing);
    KitLetters *letters = kit_letters_open(dc, deviation);
    BOOL done = letters != NULL;
    for (DWORD i = 0; i < count && done; ++i) {
        KitLetter letter;
        WCHAR code = (WCHAR)(first + i);
        if (!wide) MultiByteToWideChar(CP_ACP, 0, &(char){(char)(first + i)}, 1, &code, 1);
        done = kit_letters_read(letters, code, &letter);
        if (!done) break;
        gl.NewList(list + i, GL_COMPILE);
        (format == WGL_FONT_LINES ? lines : solid)(&drawing, &letter, extrusion);
        drawing.move(letter.metrics.gmfCellIncX, letter.metrics.gmfCellIncY, 0);
        gl.EndList();
        if (metrics) metrics[i] = letter.metrics;
    }
    if (!done) SetLastError(ERROR_INVALID_HANDLE);
    kit_letters_close(letters);
    return done;
}

BOOL WINAPI wglUseFontOutlinesA(HDC dc, DWORD first, DWORD count, DWORD list, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT metrics)
{
    return outlines(dc, first, count, list, deviation, extrusion, format, metrics, false);
}
BOOL WINAPI wglUseFontOutlinesW(HDC dc, DWORD first, DWORD count, DWORD list, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT metrics)
{
    return outlines(dc, first, count, list, deviation, extrusion, format, metrics, true);
}
