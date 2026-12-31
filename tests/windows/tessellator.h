// The tessellator of GLU and wglUseFontOutlines, for opengl.cpp: the calls that a program gets from the libraries by name.
#pragma once
#ifdef _WIN64
#define BACK_CALL
#else
#define BACK_CALL __stdcall
#endif
template <class... A> static void glu(const char *name, A... arguments)
{
    ((void(BACK_CALL *)(A...))GetProcAddress(GetModuleHandleA("glu32.dll"), name))(arguments...);
}
namespace tess {
enum : u32 { BEGIN = 100100, VERTEX, END, ERROR_FOUND, EDGE_FLAG, COMBINE, DATA = 6, RULE = 100140, LINES_ONLY = 100141, ODD = 100130, NOT_ZERO = 100131, NO_COMBINE = 100156 };
struct Found { u32 kind, error, crossings, places; f64 area; f64 row[64][2]; int points, edges; f64 made[16][3]; f32 weights; void *data; };
static Found found;

static void triangle(const f64 *a, const f64 *b, const f64 *c) { found.area += ((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2; }
static void BACK_CALL begin(u32 kind) { found.kind = kind, found.points = 0; }
static void BACK_CALL vertex(const f64 *at) { if (found.points < 64) found.row[found.points][0] = at[0], found.row[found.points++][1] = at[1]; }
static void BACK_CALL end()
{
    const auto &p = found.row;
    if (found.kind == 4) for (int i = 0; i + 2 < found.points; i += 3) triangle(p[i], p[i + 1], p[i + 2]);
    if (found.kind == 5) for (int i = 0; i + 2 < found.points; ++i) triangle(p[i + i % 2], p[i + 1 - i % 2], p[i + 2]);
    if (found.kind == 6) for (int i = 1; i + 1 < found.points; ++i) triangle(p[0], p[i], p[i + 1]);
}
static void BACK_CALL failed(u32 error) { found.error = error; }
static void BACK_CALL edge(u8) { ++found.edges; }
static void BACK_CALL combine(const f64 *at, void **, const f32 *weights, void **out)
{
    f64 *own = found.made[found.crossings++ % 16];
    for (int i = 0; i < 3; ++i) own[i] = at[i];
    found.weights = weights[0] + weights[1] + weights[2] + weights[3], *out = own;
}
static void BACK_CALL vertex_data(const f64 *at, void *data) { found.data = data, ++found.places, vertex(at); }
static void BACK_CALL begin_data(u32 kind, void *data) { found.data = data, begin(kind); }

static f64 square[][3] = {{0, 0, 0}, {100, 0, 0}, {100, 100, 0}, {0, 100, 0}}, hole[][3] = {{25, 25, 0}, {25, 75, 0}, {75, 75, 0}, {75, 25, 0}},
           crossed[][3] = {{0, 0, 0}, {100, 100, 0}, {100, 0, 0}, {0, 100, 0}};
static void row(void *t, f64 (&points)[4][3], bool old = false)
{
    if (!old) glu("gluTessBeginContour", t);
    for (auto &point : points) glu("gluTessVertex", t, (const f64 *)point, (void *)point);
    if (!old) glu("gluTessEndContour", t);
}
static bool near(f64 a, f64 b) { return a - b < 0.01 && b - a < 0.01; }

static void check()
{
    void *t = ((void *(BACK_CALL *)())GetProcAddress(GetModuleHandleA("glu32.dll"), "gluNewTess"))();
    say("a tessellator", t != nullptr);
    if (!t) return;
    const auto calls = [&](u32 which, auto *f) { glu("gluTessCallback", t, which, (void *)f); };
    calls(BEGIN, begin), calls(VERTEX, vertex), calls(END, end), calls(ERROR_FOUND, failed);
    glu("gluTessNormal", t, 0.0, 0.0, 1.0);
    found = {}, glu("gluTessBeginPolygon", t, (void *)nullptr), row(t, square), row(t, hole), glu("gluTessEndPolygon", t);
    say("a square with a hole", near(found.area, 7500) && !found.error);
    calls(EDGE_FLAG, edge);
    found = {}, glu("gluTessBeginPolygon", t, (void *)nullptr), row(t, square), row(t, hole), glu("gluTessEndPolygon", t);
    say("in triangles alone when it asks for edges", near(found.area, 7500) && found.kind == 4 && found.edges > 1);
    calls(EDGE_FLAG, (void *)nullptr);
    found = {}, glu("gluTessBeginPolygon", t, (void *)nullptr), row(t, crossed), glu("gluTessEndPolygon", t);
    say("lines that cross need the program's help", found.error == NO_COMBINE);
    calls(COMBINE, combine);
    found = {}, glu("gluTessBeginPolygon", t, (void *)nullptr), row(t, crossed), glu("gluTessEndPolygon", t);
    say("which it gives", !found.error && found.crossings == 1 && near(found.made[0][0], 50) && near(found.made[0][1], 50) && near(found.weights, 1) && near(found.area, 5000));
    f64 rule = 0;
    glu("gluTessProperty", t, (u32)LINES_ONLY, 1.0), glu("gluGetTessProperty", t, (u32)RULE, &rule);
    int mark = 0;
    calls(VERTEX + DATA, vertex_data), calls(BEGIN + DATA, begin_data);
    found = {}, glu("gluTessBeginPolygon", t, (void *)&mark), row(t, square), glu("gluTessEndPolygon", t);
    say("outlines, with the program's own word", rule == ODD && found.kind == 2 && found.points == 4 && found.places == 4 && found.data == &mark);
    glu("gluTessProperty", t, (u32)LINES_ONLY, 0.0), calls(VERTEX + DATA, (void *)nullptr), calls(BEGIN + DATA, (void *)nullptr);
    found = {}, glu("gluBeginPolygon", t), row(t, square, true), glu("gluNextContour", t, 100121u), row(t, hole, true), glu("gluEndPolygon", t);
    say("the calls of GLU 1.1", near(found.area, 7500) && !found.error);
    found = {}, calls(7, begin);
    say("no such function to give", found.error == 100900);
    glu("gluDeleteTess", t);
}
} // namespace tess

struct LetterSize { f32 width, height, left, top, step_x, step_y; };
static void solid_letters() // one unit is one pixel, as flat() leaves it, and the font's height is 1
{
    void *gdi = GetModuleHandleA("gdi32.dll"), *gl = GetModuleHandleA("opengl32.dll");
    HANDLE font = ((HANDLE(BACK_CALL *)(int, int, int, int, int, u32, u32, u32, u32, u32, u32, u32, u32, const char *))GetProcAddress(gdi, "CreateFontA"))(-20, 0, 0, 0, 400, 0, 0, 0, 0, 4, 0, 0, 0, "Arial");
    auto select = (HANDLE(BACK_CALL *)(HANDLE, HANDLE))GetProcAddress(gdi, "SelectObject");
    auto outlines = (int(BACK_CALL *)(HANDLE, u32, u32, u32, f32, f32, int, LetterSize *))GetProcAddress(gl, "wglUseFontOutlinesA");
    HANDLE old = select(dc, font);
    LetterSize sizes[3] = {};
    const u32 lists = glGenLists(6);
    say("letters as shapes", outlines(dc, 'H', 3, lists, 0, 0.25f, 1, sizes) && outlines(dc, 'H', 3, lists + 3, 0.01f, 0, 0, nullptr));
    const LetterSize &i = sizes[1]; // of Arial it is a plain bar
    say("and their sizes", i.height > 0.6f && i.height < 0.8f && i.width > 0.05f && i.width < 0.2f && i.top == i.height && i.step_x > i.width && !i.step_y && sizes[0].width > 0.4f);
    flat(), fill(BLACK), glColor3f(1, 0, 0);
    const auto draw = [&](u32 list) {
        glMatrixMode(0x1700), glLoadIdentity(), ((void(BACK_CALL *)(f32, f32, f32))GetProcAddress(gl, "glTranslatef"))(20, 20, 0);
        ((void(BACK_CALL *)(f32, f32, f32))GetProcAddress(gl, "glScalef"))(100, 100, 1), glCallList(list);
    };
    const auto lit = [&] { int all = 0; for (int y = 0; y < 120; ++y) for (int x = 0; x < 120; ++x) all += pixel(x, y) != BLACK; return all; };
    draw(lists + 1);
    const int bar = (int)(i.width * i.height * 10000), drawn = lit();
    say("a bar", drawn > bar * 8 / 10 && drawn < bar * 12 / 10 && pixel(20 + (int)((i.left + i.width / 2) * 100), 50) == RED);
    f32 place[16];
    glGetFloatv(0xba6, place);
    say("and the next one's place", place[12] > 20 + i.step_x * 99 && place[12] < 20 + i.step_x * 101);
    fill(BLACK), draw(lists + 4);
    say("its lines", lit() > 100 && lit() < drawn && pixel(20 + (int)((i.left + i.width / 2) * 100), 50) == BLACK);
    say("not with a depth below 0", !outlines(dc, 'H', 1, lists, 0, -1, 1, nullptr) && !outlines(dc, 'H', 1, lists, 0, 0, 2, nullptr));
    select(dc, old), flat();
}
