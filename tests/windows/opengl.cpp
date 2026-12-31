// A Windows program that draws with OpenGL and reads its pictures back: the old way with glBegin, lists, arrays, buffers and
// shaders. Then what only a window system has to do: its buffers, its size, threads. Its exit code is the number of failures.
#include "opengl_names.h"

static HANDLE window, dc, context;
static signed_word __stdcall procedure(HANDLE hwnd, u32 message, word wparam, signed_word lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }

static Format wanted(bool doubled)
{
    Format f = {};
    f.size = sizeof f, f.version = 1, f.flags = 4 | 0x20 | (doubled ? 1 : 0), f.color = 32, f.depth = 24, f.stencil = 8;
    return f;
}

static HANDLE open(int width, int height, HANDLE parent = nullptr)
{
    return CreateWindowExA(0, "opengl", "opengl", parent ? 0x50000000 : 0x90000000, 0, 0, width, height, parent, nullptr, nullptr, nullptr);
}

static void turn(u32 for_ms)
{
    Message message;
    for (u32 start = GetTickCount(); GetTickCount() - start < for_ms;) {
        if (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
        else Sleep(1);
    }
}

static void formats()
{
    Format want = wanted(true), have = {}, other = wanted(false);
    say("no context without a pixel format", !wglCreateContext(dc) && GetLastError() == 2000);
    int number = ChoosePixelFormat(dc, &want), count = DescribePixelFormat(dc, number, sizeof have, &have);
    say("a pixel format", number > 0 && count >= number && DescribePixelFormat(dc, 1, 0, nullptr) == count);
    say("as asked for", (have.flags & 0x25) == 0x25 && have.color == 32 && have.depth == 24 && have.stencil == 8);
    int single = ChoosePixelFormat(dc, &other);
    say("another without a back buffer", single > 0 && single != number && DescribePixelFormat(dc, single, sizeof have, &have) && !(have.flags & 1));
    say("a window has none at first", !GetPixelFormat(dc));
    say("and keeps the one it gets", SetPixelFormat(dc, number, &want) && GetPixelFormat(dc) == number && SetPixelFormat(dc, number, &want) && !SetPixelFormat(dc, single, &other));
    say("nothing works without a context", !glGetString(GL_VERSION) && !glGetError() && !wglGetProcAddress("glActiveTexture") && !wglGetCurrentContext());
    context = wglCreateContext(dc);
    say("a context", context && wglMakeCurrent(dc, context) && wglGetCurrentContext() == context && wglGetCurrentDC() == dc);
    const char *version = glGetString(GL_VERSION), *all = glGetString(GL_EXTENSIONS);
    say("of version 2.1", version && version[0] == '2' && version[2] == '1' && glGetString(GL_VENDOR));
    say("with extensions", holds(all, "GL_ARB_multitexture ") && holds(all, "WGL_EXT_swap_control") && all == glGetString(GL_EXTENSIONS));
    HANDLE library = GetModuleHandleA("opengl32.dll");
    say("the library has the old functions only", GetProcAddress(library, "glBegin") && GetProcAddress(library, "wglSwapBuffers") && !GetProcAddress(library, "glActiveTexture"));
    say("the others come from wglGetProcAddress", wglGetProcAddress("glActiveTexture") && wglGetProcAddress("glBindFramebufferEXT") && wglGetProcAddress("glBindFramebuffer") &&
        !wglGetProcAddress("glBegin") && !wglGetProcAddress("glNoSuchThing") && !wglGetProcAddress("glPatchParameteri") && GetLastError() == 127);
    int box[4] = {};
    glGetIntegerv(GL_VIEWPORT, box);
    Rect client = {};
    GetClientRect(window, &client);
    say("that starts with the whole window", !box[0] && !box[1] && box[2] == client.right && box[3] == client.bottom && client.right >= 200);
}

static void flat() // one unit is one pixel, from the lower left corner
{
    int box[4];
    glGetIntegerv(GL_VIEWPORT, box);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, box[2], 0, box[3]);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

static void drawing()
{
    flat();
    fill(BLUE);
    say("a cleared picture", pixel(5, 5) == BLUE);
    glColor3f(1, 0, 0);
    glBegin(GL_QUADS);
    glVertex2f(10, 10), glVertex3d(20, 10, 0), glVertex2f(20, 20), glVertex2f(10, 20);
    glEnd();
    say("a square", pixel(15, 15) == RED && pixel(9, 15) == BLUE && pixel(20, 15) == BLUE);
    u32 list = glGenLists(2);
    glNewList(list, GL_COMPILE);
    glColor3ub(0, 255, 0);
    glRectf(0, 0, 4, 4);
    glEndList();
    glNewList(list + 1, GL_COMPILE);
    glTranslated(30, 0, 0);
    glCallList(list);
    glEndList();
    say("a list only tells how", pixel(2, 2) == BLUE);
    u8 numbers[] = {0, 1};
    glListBase(list);
    glCallLists(2, GL_BYTES, numbers);
    say("two lists", pixel(2, 2) == GREEN && pixel(32, 2) == GREEN && pixel(28, 2) == BLUE);
    glLoadIdentity();

    static const u32 four[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu};
    u32 texture = 0, back[4] = {};
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    say("a texture's name", texture == 1); // programs that count for themselves start there too
    glTexParameteri(GL_TEXTURE_2D, GL_MAG, GL_NEAREST), glTexParameteri(GL_TEXTURE_2D, GL_MIN, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_BYTES, four);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_BYTES, back);
    say("a texture and back", back[0] == four[0] && back[1] == four[1] && back[2] == four[2] && back[3] == four[3]);
    glEnable(GL_TEXTURE_2D), glTexEnvi(GL_ENV, GL_ENV_MODE, GL_REPLACE);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0), glVertex2f(40, 0), glTexCoord2f(1, 0), glVertex2f(60, 0), glTexCoord2f(1, 1), glVertex2f(60, 20), glTexCoord2f(0, 1), glVertex2f(40, 20);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    say("a textured square", pixel(45, 5) == RED && pixel(55, 5) == GREEN && pixel(45, 15) == BLUE && pixel(55, 15) == WHITE);
    say("smaller copies from GLU", !gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, 2, 2, GL_RGBA, GL_BYTES, four));
    glGetTexImage(GL_TEXTURE_2D, 1, GL_RGBA, GL_BYTES, back);
    say("one point of all", (back[0] & 255) >= 126 && (back[0] & 255) <= 129);

    static const f32 corners[] = {70, 0, 80, 0, 70, 10, 80, 10};
    static const u8 colors[] = {0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255};
    static const u16 order[] = {0, 1, 2, 2, 1, 3};
    glEnableClientState(GL_VERTEX_ARRAY), glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOATS, 0, corners), glColorPointer(4, GL_BYTES, 0, colors);
    void *given = nullptr;
    glGetPointerv(GL_VERTEX_POINTER, &given);
    say("the array it was given", given == corners);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    say("half a square from arrays", pixel(72, 2) == GREEN && pixel(78, 8) == BLUE);
    glDrawElements(GL_TRIANGLES, 6, GL_SHORTS, order);
    say("a whole one with an order", pixel(78, 8) == GREEN);
    glDisableClientState(GL_COLOR_ARRAY), glDisableClientState(GL_VERTEX_ARRAY);
    say("no errors", !glGetError());
}

static void solids() // GLU, which gives and takes pairs of 32 bits for each number
{
    f64 model[16], projection[16], x = 0, y = 0, z = 0;
    int box[4];
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(90, 1, 1, 100);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, 5, 0, 0, 0, 0, 1, 0);
    glGetDoublev(0xba6, model), glGetDoublev(0xba7, projection), glGetIntegerv(GL_VIEWPORT, box);
    say("a view", model[14] == -5 && projection[11] == -1);
    say("a point in it", gluProject(5, 0, 0, model, projection, box, &x, &y, &z) && x > box[2] - 1 && x < box[2] + 1 && y > box[3] / 2 - 1 && y < box[3] / 2 + 1);
    fill(BLACK);
    glColor3f(1, 1, 1);
    glEnable(GL_DEPTH_TEST);
    void *quadric = gluNewQuadric();
    gluSphere(quadric, 2, 16, 16);
    gluDeleteQuadric(quadric);
    f32 near_one = 1, behind = 0;
    glReadPixels(box[2] / 2, box[3] / 2, 1, 1, GL_DEPTH_COMPONENT, GL_FLOATS, &near_one);
    glReadPixels(1, 1, 1, 1, GL_DEPTH_COMPONENT, GL_FLOATS, &behind);
    say("a ball", quadric && pixel(box[2] / 2, box[3] / 2) == WHITE && pixel(1, 1) == BLACK);
    say("in front of the depth", near_one < 1 && near_one > 0.5f && behind == 1);
    glDisable(GL_DEPTH_TEST);
    say("the name of an error", holds(gluErrorString(GL_INVALID_ENUM), "invalid enum"));
    flat();
}

typedef void(__stdcall *Bind)(u32, u32);
typedef void(__stdcall *Names)(int, u32 *);
typedef void(__stdcall *Info)(u32, u32, int *);

static void buffers()
{
    auto generate = extension<Names>("glGenBuffers");
    auto bind = extension<Bind>("glBindBuffer");
    auto data = extension<void(__stdcall *)(u32, signed_word, const void *, u32)>("glBufferData");
    auto part = extension<void(__stdcall *)(u32, signed_word, signed_word, void *)>("glGetBufferSubData");
    auto map = extension<void *(__stdcall *)(u32, u32)>("glMapBufferARB");
    auto unmap = extension<u8(__stdcall *)(u32)>("glUnmapBufferARB");
    auto several = extension<void(__stdcall *)(u32, const int *, u32, const void *const *, int)>("glMultiDrawElements");
    say("functions for buffers", generate && bind && data && part && map && unmap && several);
    if (!generate || !bind || !data || !part || !map || !unmap || !several) return;
    static const f32 corners[] = {-1, -1, 0, 0, 10, 0, 0, 10, 10, 10}; // the first pair is skipped
    static const u16 order[] = {9, 0, 1, 2, 2, 1, 3};
    u32 names[2] = {};
    fill(BLUE);
    glColor3f(1, 0, 0);
    generate(2, names);
    bind(GL_ARRAY_BUFFER, names[0]), data(GL_ARRAY_BUFFER, sizeof corners, corners, GL_STATIC_DRAW);
    bind(GL_ELEMENTS, names[1]), data(GL_ELEMENTS, sizeof order, order, GL_STATIC_DRAW);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOATS, 0, (void *)8);
    void *given = nullptr;
    glGetPointerv(GL_VERTEX_POINTER, &given);
    glDrawElements(GL_TRIANGLES, 6, GL_SHORTS, (void *)2);
    say("a square from two buffers", pixel(2, 2) == RED && pixel(8, 8) == RED && pixel(11, 5) == BLUE && given == (void *)8);
    f32 *mapped = (f32 *)map(GL_ARRAY_BUFFER, 0x88ba); // to read and write
    say("a buffer's memory", mapped && mapped[4] == 10);
    if (mapped) for (int i = 2; i < 10; i += 2) mapped[i] += 20;
    f32 there = 0;
    say("goes back", unmap(GL_ARRAY_BUFFER));
    part(GL_ARRAY_BUFFER, 16, 4, &there);
    say("with what was written", there == 30);
    static const int counts[] = {3, 3};
    static const void *const starts[] = {(void *)2, (void *)8};
    several(GL_TRIANGLES, counts, GL_SHORTS, starts, 2);
    say("two pieces at once", pixel(22, 2) == RED && pixel(28, 8) == RED && pixel(12, 5) == BLUE);
    bind(GL_ELEMENTS, 0), bind(GL_ARRAY_BUFFER, 0);
    glDisableClientState(GL_VERTEX_ARRAY);
    say("no errors with buffers", !glGetError());
}

static void shaders()
{
    auto create = extension<u32(__stdcall *)(u32)>("glCreateShader");
    auto source = extension<void(__stdcall *)(u32, int, const char *const *, const int *)>("glShaderSource");
    auto compile = extension<void(__stdcall *)(u32)>("glCompileShader");
    auto about = extension<Info>("glGetShaderiv"), about_program = extension<Info>("glGetProgramiv");
    auto program_new = extension<u32(__stdcall *)()>("glCreateProgram");
    auto attach = extension<Bind>("glAttachShader");
    auto link = extension<void(__stdcall *)(u32)>("glLinkProgram"), use = extension<void(__stdcall *)(u32)>("glUseProgram");
    auto place = extension<int(__stdcall *)(u32, const char *)>("glGetUniformLocation");
    auto set = extension<void(__stdcall *)(int, f32, f32, f32)>("glUniform3f");
    static const char first[] = "uniform vec3 color; and this is not read", second[] = "void main() { gl_FragColor = vec4(color, 1.0); }\n";
    const char *text[] = {first, second};
    const int lengths[] = {19, -1};
    int good = 0;
    u32 shader = create(GL_FRAGMENT_SHADER), program = program_new();
    source(shader, 2, text, lengths);
    compile(shader), about(shader, GL_COMPILED, &good);
    say("a shader in two pieces", good == 1);
    attach(program, shader), link(program), about_program(program, GL_LINKED, &good);
    say("a program", good == 1);
    use(program), set(place(program, "color"), 0, 1, 0);
    fill(BLACK);
    glRectf(0, 0, 10, 10);
    say("draws", pixel(5, 5) == GREEN);
    use(0);
    // The same by the older names, whose numbers the Mac keeps as pointers.
    auto object = extension<u32(__stdcall *)(u32)>("glCreateShaderObjectARB");
    auto whole = extension<u32(__stdcall *)()>("glCreateProgramObjectARB");
    auto source_arb = extension<void(__stdcall *)(u32, int, const char *const *, const int *)>("glShaderSourceARB");
    auto compile_arb = extension<void(__stdcall *)(u32)>("glCompileShaderARB"), link_arb = extension<void(__stdcall *)(u32)>("glLinkProgramARB");
    auto attach_arb = extension<Bind>("glAttachObjectARB");
    auto use_arb = extension<void(__stdcall *)(u32)>("glUseProgramObjectARB");
    auto parts = extension<void(__stdcall *)(u32, int, int *, u32 *)>("glGetAttachedObjectsARB");
    auto current = extension<u32(__stdcall *)(u32)>("glGetHandleARB");
    const char *one = "void main() { gl_FragColor = vec4(1.0, 0.0, 0.0, 1.0); }";
    u32 a = object(GL_FRAGMENT_SHADER), b = whole(), found[2] = {};
    int count = 0;
    source_arb(a, 1, &one, nullptr), compile_arb(a), attach_arb(b, a), link_arb(b), use_arb(b);
    glRectf(0, 0, 10, 10);
    parts(b, 2, &count, found);
    say("and by the older names", pixel(5, 5) == RED && count == 1 && found[0] == a && current(0x8b40) == b);
    use_arb(0);
    say("no errors with shaders", !glGetError());
}

// What the kit keeps in the place of framebuffer 0 must not be seen.
static void framebuffer_zero()
{
    auto bind = extension<Bind>("glBindFramebuffer"), bind_ext = extension<Bind>("glBindFramebufferEXT");
    auto generate = extension<Names>("glGenFramebuffers"), remove = extension<Names>("glDeleteFramebuffers");
    auto attach = extension<void(__stdcall *)(u32, u32, u32, u32, int)>("glFramebufferTexture2D");
    auto check = extension<u32(__stdcall *)(u32)>("glCheckFramebufferStatus");
    auto ask = extension<void(__stdcall *)(u32, u32, u32, int *)>("glGetFramebufferAttachmentParameteriv");
    f32 real = 5;
    f64 longer = 5;
    u8 yes = 5;
    glGetFloatv(GL_FRAMEBUFFER_BINDING, &real), glGetDoublev(GL_FRAMEBUFFER_BINDING, &longer), glGetBooleanv(GL_FRAMEBUFFER_BINDING, &yes);
    say("framebuffer 0 is bound", !number(GL_FRAMEBUFFER_BINDING) && !real && !longer && !yes && check(GL_FRAMEBUFFER) == GL_COMPLETE);
    say("its buffers have their names", number(GL_DRAW_BUFFER) == GL_BACK && number(GL_READ_BUFFER) == GL_BACK && number(GL_DOUBLEBUFFER) == 1 && !number(0xc00));
    fill(RED);
    u32 texture, name;
    glGenTextures(1, &texture), glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_MIN, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_BYTES, nullptr);
    generate(1, &name), bind(GL_FRAMEBUFFER, name), attach(GL_FRAMEBUFFER, GL_COLOR_0, GL_TEXTURE_2D, texture, 0);
    say("a framebuffer object", name == 1 && number(GL_FRAMEBUFFER_BINDING) == 1 && check(GL_FRAMEBUFFER) == GL_COMPLETE && number(GL_DRAW_BUFFER) == GL_COLOR_0);
    fill(GREEN);
    bool drawn = pixel(3, 3) == GREEN;
    bind_ext(GL_FRAMEBUFFER, 0);
    say("beside framebuffer 0", drawn && pixel(3, 3) == RED && !number(GL_FRAMEBUFFER_BINDING));
    bind(GL_FRAMEBUFFER, name), remove(1, &name);
    say("which is back when that one goes", !number(GL_FRAMEBUFFER_BINDING) && pixel(3, 3) == RED && !glGetError());
    attach(GL_FRAMEBUFFER, GL_COLOR_0, GL_TEXTURE_2D, texture, 0);
    say("nothing can be attached to 0", glGetError() == GL_INVALID_OPERATION && pixel(3, 3) == RED && check(GL_FRAMEBUFFER) == GL_COMPLETE);
    int kind = 0, bits = 0;
    ask(GL_FRAMEBUFFER, GL_BACK_LEFT, 0x8cd0, &kind), ask(GL_FRAMEBUFFER, 0x1801, 0x8216, &bits); // the kind of thing; the bits of its depth
    say("and it tells what it has", kind == 0x8218 && bits == 24 && !glGetError());
    ask(GL_FRAMEBUFFER, GL_COLOR_0, 0x8cd0, &kind);
    say("but not as an object would", glGetError() != 0);
    glDrawBuffer(GL_COLOR_0);
    say("nor is it drawn to as one", glGetError() == GL_INVALID_OPERATION && number(GL_DRAW_BUFFER) == GL_BACK);
    glDrawBuffer(GL_BACK_LEFT), glReadBuffer(GL_BACK);
    say("the back buffer by its other name", !glGetError() && number(GL_DRAW_BUFFER) == GL_BACK);
    glDrawBuffer(GL_BACK + 1 + 6);
    say("no third buffer", glGetError() != 0);
    glDeleteTextures(1, &texture);
}

static void front_and_back()
{
    fill(RED);
    say("a shown picture", SwapBuffers(dc));
    say("is still in the back buffer", pixel(7, 7) == RED);
    fill(BLUE);
    glReadBuffer(GL_FRONT);
    say("and in the front one", pixel(7, 7) == RED && number(GL_READ_BUFFER) == GL_FRONT && !glGetError());
    u32 texture;
    glGenTextures(1, &texture), glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_BYTES, nullptr);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 7, 7, 1, 1);
    u32 copy = 0;
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_BYTES, &copy);
    say("from where a texture gets it", (copy & 0xffffff) == RED);
    glReadBuffer(GL_BACK);
    glPushAttrib(GL_COLOR);
    glDrawBuffer(GL_FRONT);
    say("a program can draw to the front", number(GL_DRAW_BUFFER) == GL_FRONT);
    fill(GREEN);
    glFlush();
    glPopAttrib();
    glReadBuffer(GL_FRONT);
    u32 in_front = pixel(7, 7);
    glReadBuffer(GL_BACK);
    say("beside the back", in_front == GREEN && pixel(7, 7) == BLUE && number(GL_DRAW_BUFFER) == GL_BACK);
    glDrawBuffer(GL_FRONT_AND_BACK);
    say("or to both", number(GL_DRAW_BUFFER) == GL_FRONT_AND_BACK);
    fill(WHITE);
    glDrawBuffer(GL_BACK), glReadBuffer(GL_FRONT_LEFT);
    in_front = pixel(7, 7);
    glReadBuffer(GL_BACK);
    say("at once", in_front == WHITE && pixel(7, 7) == WHITE && !glGetError());
    glDeleteTextures(1, &texture);
}

// Showing a picture must leave everything as the program has set it.
static void state_stays()
{
    u32 texture;
    glGenTextures(1, &texture), glBindTexture(GL_TEXTURE_2D, texture);
    fill(BLUE);
    glEnable(GL_SCISSOR_TEST), glScissor(3, 4, 5, 6), glColorMask(1, 0, 1, 0), glEnable(GL_DEPTH_TEST), glDepthFunc(GL_ALWAYS), glViewport(1, 2, 30, 40);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glEnable(0xbad);
    SwapBuffers(dc);
    say("an error waits through a swap", glGetError() == GL_INVALID_ENUM && !glGetError());
    int box[4] = {}, view[4] = {};
    glGetIntegerv(GL_SCISSOR_BOX, box), glGetIntegerv(GL_VIEWPORT, view);
    u8 mask[4] = {9, 9, 9, 9};
    glGetBooleanv(0xc23, mask);
    say("and so does all that is set", glIsEnabled(GL_SCISSOR_TEST) && glIsEnabled(GL_DEPTH_TEST) && box[0] == 3 && box[3] == 6 && view[0] == 1 && view[3] == 40 && mask[0] == 1 &&
        !mask[1] && mask[2] == 1 && !mask[3] && number(0x8069) == (int)texture && number(GL_UNPACK_ALIGNMENT) == 2 && number(0xb74) == GL_ALWAYS && !number(GL_FRAMEBUFFER_BINDING));
    glDisable(GL_SCISSOR_TEST), glColorMask(1, 1, 1, 1), glDisable(GL_DEPTH_TEST), glDepthFunc(GL_LESS), glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glReadBuffer(GL_FRONT);
    say("the whole picture is shown all the same", pixel(100, 100) == BLUE);
    glReadBuffer(GL_BACK);
    glDeleteTextures(1, &texture);
}

static void resizing()
{
    glViewport(0, 0, 200, 200);
    fill(GREEN);
    say("a larger window", MoveWindow(window, 0, 0, 420, 330, 1));
    Rect client = {};
    GetClientRect(window, &client);
    glViewport(0, 0, client.right, client.bottom);
    say("has the old picture in its lower left corner", client.right > 350 && pixel(10, 10) == GREEN);
    fill(RED);
    say("and room for more", pixel(client.right - 1, client.bottom - 1) == RED && pixel(client.right, 0) != RED && number(0xd56) == 24 && !glGetError());
    Mode mode = {};
    mode.size = sizeof mode, mode.fields = 0x1c0000, mode.width = 640, mode.height = 480, mode.bits = 16;
    say("a display mode", !ChangeDisplaySettingsA(&mode, 2) && !ChangeDisplaySettingsA(&mode, 4));
    GetClientRect(window, &client);
    glViewport(0, 0, 640, 480);
    fill(BLUE);
    say("the window fills it", client.right == 640 && client.bottom == 480 && pixel(639, 479) == BLUE && SwapBuffers(dc));
    mode.width = 64000;
    say("no such mode", ChangeDisplaySettingsA(&mode, 0) == -2);
    say("back to the usual one", !ChangeDisplaySettingsA(nullptr, 0));
    MoveWindow(window, 0, 0, 300, 300, 1);
}

static HANDLE inner_context(HANDLE inner, bool doubled)
{
    Format want = wanted(doubled);
    HANDLE inner_dc = GetDC(inner);
    SetPixelFormat(inner_dc, ChoosePixelFormat(inner_dc, &want), &want);
    HANDLE made = wglCreateContext(inner_dc);
    wglMakeCurrent(inner_dc, made);
    return made;
}

static void other_windows()
{
    HANDLE inner = open(64, 48, window), inner_dc = GetDC(inner), made = inner_context(inner, true);
    say("a window inside has its own context", made && number(GL_DOUBLEBUFFER) == 1);
    flat();
    fill(RED);
    glColor3f(0, 1, 0);
    glRectf(0, 0, 64, 10); // below
    SwapBuffers(inner_dc);
    say("and shows its picture the right way up", GetPixel(inner_dc, 5, 5) == RED && GetPixel(inner_dc, 5, 45) == GREEN);
    say("a context stays with its kind of window", wglMakeCurrent(dc, made) && wglMakeCurrent(inner_dc, made));
    wglMakeCurrent(nullptr, nullptr);
    say("none is current", !wglGetCurrentContext() && !glGetError() && wglDeleteContext(made));
    DestroyWindow(inner);

    inner = open(64, 48, window), inner_dc = GetDC(inner), made = inner_context(inner, false);
    say("a window without a back buffer", made && !number(GL_DOUBLEBUFFER) && number(GL_DRAW_BUFFER) == GL_FRONT);
    say("cannot be made current elsewhere", !wglMakeCurrent(dc, made) && GetLastError() == 2000);
    wglMakeCurrent(inner_dc, made);
    fill(BLUE);
    turn(40);
    glFlush();
    say("shows its picture with glFlush", GetPixel(inner_dc, 5, 5) == BLUE);
    fill(GREEN), glFinish(), fill(RED), glFlush();
    turn(60);
    say("and the last of several", GetPixel(inner_dc, 5, 5) == RED);
    glDrawBuffer(GL_BACK);
    say("there is no back buffer to draw to", glGetError() == GL_INVALID_OPERATION);
    wglMakeCurrent(dc, context);
    say("its context goes while another is current", wglDeleteContext(made) && !wglDeleteContext(made) && wglGetCurrentContext() == context);
    DestroyWindow(inner);
}

static void samples()
{
    auto choose = extension<int(__stdcall *)(HANDLE, const int *, const f32 *, u32, int *, u32 *)>("wglChoosePixelFormatARB");
    auto ask = extension<int(__stdcall *)(HANDLE, int, int, u32, const int *, int *)>("wglGetPixelFormatAttribivARB");
    auto names = extension<const char *(__stdcall *)(HANDLE)>("wglGetExtensionsStringARB");
    say("wgl's own extensions", choose && ask && names && holds(names(dc), "WGL_ARB_pixel_format"));
    if (!choose || !ask) return;
    HANDLE inner = open(64, 48, window), inner_dc = GetDC(inner);
    static const int want[] = {0x2001, 1, 0x2010, 1, 0x2011, 1, 0x2014, 24, 0x2022, 24, 0x2041, 1, 0x2042, 4, 0}, never[] = {0x2042, 64, 0}, what[] = {0x2042, 0x2022};
    int found = 0, facts[2] = {};
    u32 count = 0, none = 5;
    say("a format with four samples", choose(inner_dc, want, nullptr, 1, &found, &count) && count == 1 && ask(inner_dc, found, 0, 2, what, facts) && facts[0] == 4 && facts[1] == 24);
    say("and none with sixty-four", choose(inner_dc, never, nullptr, 1, facts, &none) && !none);
    Format format = {};
    DescribePixelFormat(inner_dc, found, sizeof format, &format);
    SetPixelFormat(inner_dc, found, &format);
    HANDLE made = wglCreateContext(inner_dc);
    wglMakeCurrent(inner_dc, made);
    flat();
    say("are there", number(GL_SAMPLES) == 4);
    fill(BLACK);
    glColor3f(1, 1, 1);
    glBegin(GL_TRIANGLES), glVertex2f(0, 0), glVertex2f(48, 0), glVertex2f(0, 48), glEnd();
    u32 edge = pixel(20, 27) & 255;
    f32 depth = 0;
    glReadPixels(5, 5, 1, 1, GL_DEPTH_COMPONENT, GL_FLOATS, &depth);
    say("can be read", pixel(5, 5) == WHITE && pixel(40, 40) == BLACK && edge > 20 && edge < 235 && depth == 1 && !glGetError());
    SwapBuffers(inner_dc);
    say("and shown", GetPixel(inner_dc, 5, 42) == WHITE && GetPixel(inner_dc, 40, 5) == BLACK && !number(GL_FRAMEBUFFER_BINDING));
    glReadBuffer(GL_FRONT);
    say("and read once more", pixel(5, 5) == WHITE && !glGetError());
    wglMakeCurrent(dc, context);
    wglDeleteContext(made);
    DestroyWindow(inner);
}

static HANDLE lender;
static u32 lent;
static volatile bool loaded;
static u32 __stdcall loader(void *) // a thread that only loads textures
{
    say("a context is busy in one thread", !wglMakeCurrent(dc, context) && GetLastError() == 170);
    say("another thread has its own", !wglGetCurrentContext() && !glGetString(GL_VERSION) && wglMakeCurrent(dc, lender) && wglGetCurrentContext() == lender);
    static const u32 one = 0xffffff00u;
    for (int i = 0; i < 4; ++i) {
        glGenTextures(1, &lent);
        glBindTexture(GL_TEXTURE_2D, lent);
        glTexParameteri(GL_TEXTURE_2D, GL_MIN, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_BYTES, &one);
        Sleep(3);
        if (number(0x8069) != (int)lent) lent = 0;
    }
    glFinish();
    wglMakeCurrent(nullptr, nullptr);
    loaded = true;
    return 0;
}

static HANDLE lock;
static volatile int pieces;
static u32 __stdcall worker(void *) // a game's own thread, which works while the one that draws waits for the display
{
    for (int i = 0; i < 5; ++i) WaitForSingleObject(lock, FOREVER), pieces = pieces + 1, ReleaseMutex(lock);
    return 0;
}
static void turns() // the thread that draws never sleeps, and has the lock at all times but this one
{
    lock = CreateMutexA(nullptr, 1, nullptr);
    HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    Message message;
    for (int i = 0; i < 200 && pieces < 5; ++i) {
        PeekMessageA(&message, nullptr, 0, 0, 1);
        ReleaseMutex(lock);
        SwapBuffers(dc);
        WaitForSingleObject(lock, FOREVER);
    }
    say("others work while a picture is shown", pieces == 5);
    ReleaseMutex(lock);
    WaitForSingleObject(thread, FOREVER);
}

static void threads()
{
    lender = wglCreateContext(dc);
    say("two contexts share", lender && wglShareLists(context, lender));
    HANDLE thread = CreateThread(nullptr, 0, loader, nullptr, 0, nullptr);
    bool right = true;
    u32 mine;
    glGenTextures(1, &mine), glBindTexture(GL_TEXTURE_2D, mine);
    flat();
    for (int i = 0; i < 200 && !loaded; ++i) {
        fill(i & 1 ? RED : GREEN);
        right &= pixel(9, 9) == (i & 1 ? RED : GREEN) && number(0x8069) == (int)mine;
        SwapBuffers(dc);
        Sleep(1);
    }
    WaitForSingleObject(thread, FOREVER);
    say("the first goes on drawing meanwhile", loaded && right && !glGetError());
    glBindTexture(GL_TEXTURE_2D, lent);
    glEnable(GL_TEXTURE_2D);
    glRectf(0, 0, 10, 10);
    glDisable(GL_TEXTURE_2D);
    say("and has the other's texture", lent && lent != mine && pixel(5, 5) == 0xffff00);
    glBindTexture(GL_TEXTURE_2D, 0);
    say("it can go", wglDeleteContext(lender));
}

static void versions()
{
    auto create = extension<HANDLE(__stdcall *)(HANDLE, HANDLE, const int *)>("wglCreateContextAttribsARB");
    static const int core[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0}, both[] = {0x2091, 3, 0x2092, 3, 0x9126, 2, 0}, late[] = {0x2091, 4, 0x2092, 5, 0}, old[] = {0x2091, 2, 0x2092, 0, 0};
    HANDLE made = create(dc, nullptr, core);
    say("a context without the old functions", made && wglMakeCurrent(dc, made) && glGetString(GL_VERSION)[0] == '4');
    fill(GREEN);
    say("draws too", pixel(3, 3) == GREEN && SwapBuffers(dc) && pixel(3, 3) == GREEN && number(GL_DRAW_BUFFER) == GL_BACK && !glGetError());
    auto one = extension<const char *(__stdcall *)(u32, u32)>("glGetStringi");
    say("and names its extensions one by one", one && number(0x821d) > 10 && holds(one(GL_EXTENSIONS, 0), "GL_") && wglGetProcAddress("glPatchParameteri"));
    wglMakeCurrent(dc, context), wglDeleteContext(made);
    say("not both kinds in one", !create(dc, nullptr, both) && !create(dc, nullptr, late) && (GetLastError() & 0xffff) == 0x2095);
    made = create(dc, nullptr, old);
    say("an old one by its number", made && wglDeleteContext(made));
}

static void the_rest()
{
    auto interval = extension<int(__stdcall *)(int)>("wglSwapIntervalEXT");
    auto now = extension<int(__stdcall *)()>("wglGetSwapIntervalEXT");
    say("waiting for the display", interval && now && now() == 1 && interval(0) && !now() && !interval(-1) && interval(1));
    static u16 before[768], bright[768], after[768];
    for (int i = 0; i < 768; ++i) bright[i] = (u16)(i % 256 < 128 ? i % 256 * 514 : 0xffff);
    say("gamma", GetDeviceGammaRamp(dc, before) && before[255] == 0xffff && SetDeviceGammaRamp(dc, bright) && GetDeviceGammaRamp(dc, after) && after[64] == bright[64] &&
        SetDeviceGammaRamp(dc, before));
    u32 lists = glGenLists(96);
    say("letters", wglUseFontBitmapsA(dc, 32, 96, lists));
    flat();
    fill(BLACK);
    glColor3f(1, 1, 1);
    glRasterPos2i(20, 20);
    f32 start[4] = {}, end[4] = {};
    glGetFloatv(0xb07, start);
    glCallList(lists + 'H' - 32), glCallList(lists + ' ' - 32);
    glGetFloatv(0xb07, end);
    int lit = 0, outside = 0;
    for (int y = 10; y < 50; ++y) for (int x = 10; x < 50; ++x) if (pixel(x, y)) ++lit, outside += y < (int)start[1] || x < (int)start[0] || x > end[0]; // 20 may come out as 19.99
    say("one of them", lit > 10 && lit < 400 && !outside && end[0] > start[0] + 6);
    say("no errors at the end", !glGetError());
}

#include "tessellator.h"

static void launcher() // a console or a launcher that hides once the game's own window is there
{
    HANDLE game = CreateWindowExA(0, "opengl", "game", 0x90000000, 50, 40, 160, 120, nullptr, nullptr, nullptr, nullptr);
    HANDLE made = inner_context(game, true);
    Rect at = {};
    ShowWindow(window, 0);
    fill(GREEN);
    say("a game's window beside a hidden one", made && SwapBuffers(GetDC(game)) && GetWindowRect(game, &at) && pixel(9, 9) == GREEN && !glGetError());
    say("is the one that shows", !at.left && !at.top && at.right == 160 && at.bottom == 120);
    wglMakeCurrent(nullptr, nullptr), wglDeleteContext(made);
    DestroyWindow(game);
    wglMakeCurrent(dc, context);
    fill(RED);
    say("the hidden one can still be drawn in", pixel(9, 9) == RED && SwapBuffers(dc));
}

static void without_opengl() // a macOS that no longer has it: the player has been told, and nothing crashes
{
    Format want = wanted(true);
    say("no pixel format", !ChoosePixelFormat(dc, &want) && GetLastError() && !DescribePixelFormat(dc, 1, 0, nullptr) && !SetPixelFormat(dc, 1, &want));
    say("no context", !wglCreateContext(dc) && !wglGetCurrentContext() && !SwapBuffers(dc));
    glBegin(GL_QUADS), glVertex2f(1, 1), glEnd();
    say("and calls that do nothing", !glGetError() && !glGetString(GL_VERSION) && !gluNewQuadric() && !gluErrorString(GL_INVALID_ENUM) && !wglGetProcAddress("glActiveTexture"));
}

extern "C" void __stdcall start()
{
    WindowClass kind = {};
    kind.procedure = (void *)procedure, kind.name = "opengl";
    RegisterClassA(&kind);
    window = open(300, 300);
    dc = GetDC(window);
    char place[8];
    if (GetEnvironmentVariableA("KIT_OPENGL", place, sizeof place)) without_opengl(), ExitProcess(failures);
    formats();
    if (context) {
        drawing(), solids(), buffers(), shaders(), framebuffer_zero(), front_and_back(), state_stays(), resizing(), other_windows(), samples(), threads(), turns(), versions(), the_rest(), tess::check(), solid_letters(), launcher();
#ifdef _WIN64
        wide();
#endif
        say("all is given back", wglMakeCurrent(nullptr, nullptr) && wglDeleteContext(context));
    }
    DestroyWindow(window);
    ExitProcess(failures);
}
