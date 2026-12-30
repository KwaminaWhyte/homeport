// The same program as for 32 bits, and what only a program with 64 bits can get wrong.
static void wide();
#include "../windows/opengl.cpp"

static void newer() // needs version 3.2
{
    auto generate = extension<Names>("glGenBuffers");
    auto bind = extension<Bind>("glBindBuffer");
    auto data = extension<void (*)(u32, signed_word, const void *, u32)>("glBufferData");
    auto part = extension<void (*)(u32, signed_word, signed_word, void *)>("glGetBufferSubData");
    auto map_range = extension<void *(*)(u32, signed_word, signed_word, u32)>("glMapBufferRange");
    auto flush = extension<void (*)(u32, signed_word, signed_word)>("glFlushMappedBufferRange");
    auto unmap = extension<u8 (*)(u32)>("glUnmapBuffer");
    auto where = extension<void (*)(u32, u32, void **)>("glGetBufferPointerv");
    static const f32 corners[] = {0, 1, 2, 3, 4, 5, 6, 7};
    u32 name;
    f32 back[8] = {};
    void *same = nullptr;
    generate(1, &name), bind(GL_ARRAY_BUFFER, name), data(GL_ARRAY_BUFFER, 64, nullptr, GL_STATIC_DRAW);
    void *mapped = map_range(GL_ARRAY_BUFFER, 16, 32, 2 | 0x10); // to write, and the program tells which parts
    where(GL_ARRAY_BUFFER, 0x88bd, &same);
    say("part of a buffer at its whole address", mapped && same == mapped);
    if (mapped) memcpy(mapped, corners, sizeof corners);
    flush(GL_ARRAY_BUFFER, 0, 32);
    say("takes what is written", unmap(GL_ARRAY_BUFFER) && (part(GL_ARRAY_BUFFER, 16, 32, back), back[1] == 1 && back[7] == 7));
    void *sync = extension<void *(*)(u32, u32)>("glFenceSync")(0x9117, 0);
    u32 done = extension<u32 (*)(void *, u32, u64)>("glClientWaitSync")(sync, 1, 1000000000ull);
    say("waiting for the graphics chip", sync && (done == 0x911a || done == 0x911c));
    extension<void (*)(void *)>("glDeleteSync")(sync);
    say("no errors in the newer context", !glGetError());
}
static void wide_modes() // the same structure as DEVMODEA, with 32 letters of two bytes at two places
{
    HANDLE library = GetModuleHandleA("user32.dll");
    auto change = (long (*)(const wchar_t *, void *, HANDLE, u32, void *))GetProcAddress(library, "ChangeDisplaySettingsExW");
    auto ask = (int (*)(const wchar_t *, u32, void *))GetProcAddress(library, "EnumDisplaySettingsW");
    static u8 mode[220], now[220];
    *(u16 *)(mode + 68) = *(u16 *)(now + 68) = 220;
    *(u32 *)(mode + 72) = 0x1c0000, *(u32 *)(mode + 168) = 32, *(u32 *)(mode + 172) = 640, *(u32 *)(mode + 176) = 480;
    say("a display mode in wide letters", change && ask && !change(nullptr, mode, nullptr, 4, nullptr) && ask(nullptr, ~0u, now) && *(u32 *)(now + 172) == 640 && *(u32 *)(now + 176) == 480);
    *(u32 *)(mode + 172) = 7;
    say("none is 7 wide", change(nullptr, mode, nullptr, 4, nullptr) == -2);
    say("back to the usual one", !change(nullptr, nullptr, nullptr, 0, nullptr) && ask(nullptr, ~0u, now) && *(u32 *)(now + 172) != 640);
}
static void wide()
{
    wide_modes();
    // Objects are numbers of 32 bits, and a compiler may leave anything in the upper halves.
    typedef void (*Loose)(u64);
    u32 number = extension<u32 (*)(u32)>("glCreateShaderObjectARB")(GL_FRAGMENT_SHADER);
    u64 object = number | 0xdead00000000ull;
    extension<Loose>("glCompileShaderARB")(object), extension<Loose>("glDeleteObjectARB")(object);
    say("only the lower half of a number counts", number && !glGetError());
    HANDLE library = GetModuleHandleA("glu32.dll");
    auto wide_text = (const wchar_t *(*)(u32))GetProcAddress(library, "gluErrorUnicodeStringEXT");
    const wchar_t *text = wide_text ? wide_text(GL_INVALID_ENUM) : nullptr;
    const char *plain = gluErrorString(GL_INVALID_ENUM);
    say("an error in wide letters", text && plain && text[0] == plain[0] && text[5] == plain[5]);
    static const int core[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    HANDLE made = extension<HANDLE (*)(HANDLE, HANDLE, const int *)>("wglCreateContextAttribsARB")(dc, nullptr, core);
    if (made && wglMakeCurrent(dc, made)) newer();
    else say("a newer context", false);
    wglMakeCurrent(dc, context), wglDeleteContext(made);
}
