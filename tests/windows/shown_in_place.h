// Objects that Windows itself brings: the web browser that a program puts into its own window, and the pictures of the Windows Imaging
// Component. A 32-bit and a 64-bit program are made of this one source.
#pragma once

typedef wchar_t *Text;
struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
struct Rect { int left, top, right, bottom; };
struct Variant { unsigned short type, none[3]; Text text; void *more; };
#define CALL __stdcall
API int CALL CoInitialize(void *);
API int CALL CoCreateInstance(const Guid *, void *, u32, const Guid *, void **);
API int CALL CoGetClassObject(const Guid *, u32, void *, const Guid *, void **);
API int CALL OleSetContainedObject(void *, int);
API Text CALL SysAllocString(const wchar_t *);
API void CALL SysFreeString(Text);
API void *CALL SafeArrayCreateVector(unsigned short, int, u32);
API int CALL SafeArrayDestroy(void *);
API int CALL SafeArrayPutElement(void *, const int *, void *);
API HANDLE CALL CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int CALL DestroyWindow(HANDLE);
API int CALL IsWindow(HANDLE);
API HANDLE CALL GetParent(HANDLE);
API HANDLE CALL GetDlgItem(HANDLE, int);
API int CALL GetClassNameA(HANDLE, char *, int);
API int CALL GetWindowTextA(HANDLE, char *, int);
API int CALL GetClientRect(HANDLE, Rect *);

template <class Result = int, class... Arguments> static Result call(void *object, int place, Arguments... arguments)
{
    return ((Result(CALL *)(void *, Arguments...))(*(void ***)object)[place])(object, arguments...);
}
static void release(void *object) { if (object) call(object, 2); }
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }

static const Guid UNKNOWN = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, CLASS_FACTORY = {1, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Guid OLE_OBJECT = {0x112, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, IN_PLACE = {0x113, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Guid WEB_BROWSER = {0x8856f961, 0x340a, 0x11d0, {0xa9, 0x6b, 0, 0xc0, 0x4f, 0xd7, 0x05, 0xa2}};
static const Guid BROWSER2 = {0xd30c1661, 0xcdaf, 0x11d0, {0x8a, 0x3e, 0, 0xc0, 0x4f, 0xc9, 0xe2, 0x6e}};
static const Guid DOCUMENT2 = {0x332c4425, 0x26cb, 0x11d0, {0xb4, 0x83, 0, 0xc0, 0x4f, 0xd9, 0x01, 0x19}};
static const int NO_INTERFACE = (int)0x80004002u, NO_CLASS = (int)0x80040154u;

static void browser()
{
    void *factory = nullptr, *object = nullptr, *again = nullptr, *place = nullptr, *shown = nullptr, *document = nullptr, *page = nullptr;
    say("a class that nobody has", CoGetClassObject(&UNKNOWN, 1, nullptr, &CLASS_FACTORY, &factory) == NO_CLASS && !factory);
    say("the browser's class", CoGetClassObject(&WEB_BROWSER, 1, nullptr, &CLASS_FACTORY, &factory) == 0 && factory);
    if (!factory) return;
    say("makes a browser", call(factory, 3, (void *)nullptr, &OLE_OBJECT, &object) == 0 && object);
    if (!object) return;
    say("as CoCreateInstance does", CoCreateInstance(&WEB_BROWSER, nullptr, 1, &OLE_OBJECT, &again) == 0 && again && again != object);
    release(again), release(factory);
    say("its interfaces", call(object, 0, &IN_PLACE, &place) == 0 && place && call(object, 0, &BROWSER2, &shown) == 0 && shown);
    say("and none that it lacks", call(object, 0, &WEB_BROWSER, &again) == NO_INTERFACE && !again);
    say("held by the program", OleSetContainedObject(object, 1) == 0);

    HANDLE window = CreateWindowExA(0, "STATIC", "", 0x90000000u /* WS_POPUP | WS_VISIBLE */, 0, 0, 200, 160, nullptr, nullptr, nullptr, nullptr);
    const Rect box = {10, 20, 110, 100};
    Rect inside = {};
    say("no window yet", call(place, 3, &page) != 0);
    say("shown in the program's window", call(object, 11, -5 /* OLEIVERB_INPLACEACTIVATE */, (void *)nullptr, (void *)nullptr, 0, window, &box) == 0);
    char name[40] = "", text[60] = "";
    say("which has it as a child", call(place, 3, &page) == 0 && GetParent(page) == window && GetClassNameA(page, name, 40) && same(name, "Internet Explorer_Server"));
    say("where it was asked for", GetClientRect(page, &inside) && inside.right == 100 && inside.bottom == 80);
    const Rect other = {0, 0, 150, 90};
    say("and it can move", call(place, 7, &other, &other) == 0 && GetClientRect(page, &inside) && inside.right == 150 && inside.bottom == 90);

    say("its document", call(shown, 18, &again) == 0 && again && call(again, 0, &DOCUMENT2, &document) == 0 && document);
    release(again);
    if (document) {
        void *texts = SafeArrayCreateVector(12 /* VT_VARIANT */, 0, 1);
        Variant one = {8 /* VT_BSTR */, {}, SysAllocString(L"<html><body><h1>Hello</h1><p>1 &lt; 2</p></body></html>"), nullptr};
        const int first = 0;
        SafeArrayPutElement(texts, &first, &one);
        say("is written", call(document, 59, texts) == 0 && call(document, 62) == 0);
        say("and read by the player", GetWindowTextA(GetDlgItem(page, 1), text, 60) && same(text, "Hello\r\n\r\n1 < 2"));
        SafeArrayDestroy(texts), SysFreeString(one.text);
    }
    release(document), release(shown), release(place);
    call(object, 6, 1 /* OLECLOSE_NOSAVE */);
    say("closed", !IsWindow(page));
    release(object), DestroyWindow(window);
}

static const Guid IMAGING = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const Guid IMAGING_FACTORY = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
static const Guid BGRA = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f}};
static const unsigned char picture[] = { // two by two dots of 24 bits, the lowest row first
    'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0, 0, 0, 0, 0, 16, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /**/ 255, 0, 0, 0, 255, 0, 0, 0, /**/ 0, 0, 255, 255, 255, 255, 0, 0};

// The program's own IStream.
struct Stream { const void *const *table; u32 at; int references; };
static int CALL stream_query(Stream *, const Guid *, void **out) { return *out = nullptr, NO_INTERFACE; }
static u32 CALL stream_keep(Stream *self) { return (u32)++self->references; }
static u32 CALL stream_let_go(Stream *self) { return (u32)--self->references; }
static int CALL stream_read(Stream *self, unsigned char *out, u32 count, u32 *done)
{
    u32 i = 0;
    for (; i < count && self->at < sizeof picture; ++i) out[i] = picture[self->at++];
    if (done) *done = i;
    return i < count;
}
static int CALL stream_seek(Stream *self, long long by, u32 from, unsigned long long *now)
{
    self->at = (u32)by + (from == 1 ? self->at : from == 2 ? (u32)sizeof picture : 0);
    if (now) *now = self->at;
    return 0;
}
static int CALL stream_stat(Stream *, char *out, u32)
{
    memset(out, 0, 72 + (sizeof(void *) == 8 ? 8 : 0));
    *(unsigned long long *)(out + (sizeof(void *) == 8 ? 16 : 8)) = sizeof picture; // cbSize, after a name and a type
    return 0;
}
static int CALL stream_none(Stream *) { return (int)0x80004001u; }
static const void *const stream_table[] = {(const void *)stream_query, (const void *)stream_keep, (const void *)stream_let_go, (const void *)stream_read, (const void *)stream_none,
    (const void *)stream_seek, (const void *)stream_none, (const void *)stream_none, (const void *)stream_none, (const void *)stream_none, (const void *)stream_none,
    (const void *)stream_none, (const void *)stream_stat, (const void *)stream_none};

static bool decodes(void *factory, void *stream)
{
    void *decoder = nullptr, *frame = nullptr, *converter = nullptr;
    u32 count = 0, wide = 0, high = 0, dots[4] = {};
    if (call(factory, 4, stream, (const Guid *)nullptr, 0, &decoder) || !decoder) return false;
    bool right = call(decoder, 12, &count) == 0 && count == 1 && call(decoder, 13, 0, &frame) == 0 && frame;
    right = right && call(frame, 3, &wide, &high) == 0 && wide == 2 && high == 2 && call(factory, 10, &converter) == 0 && converter;
    right = right && call(converter, 8, frame, &BGRA, 0, (void *)nullptr, 0.0, 0) == 0 && call(converter, 7, (const Rect *)nullptr, 8, 16, dots) == 0;
    right = right && dots[0] == 0xffff0000u && dots[1] == 0xffffffffu && dots[2] == 0xff0000ffu && dots[3] == 0xff00ff00u;
    release(converter), release(frame), release(decoder);
    return right;
}
static void imaging()
{
    void *factory = nullptr, *stream = nullptr;
    say("the imaging factory", CoCreateInstance(&IMAGING, nullptr, 1, &IMAGING_FACTORY, &factory) == 0 && factory);
    if (!factory) return;
    say("a stream over memory", call(factory, 14, &stream) == 0 && stream && call(stream, 16, picture, (u32)sizeof picture) == 0);
    say("a picture from it", stream && decodes(factory, stream));
    release(stream);
    Stream own = {stream_table, 0, 1};
    say("a picture from the program's own stream", decodes(factory, &own));
    say("which it then lets go of", own.references == 1);
    release(factory);
}

extern "C" void CALL start()
{
    CoInitialize(nullptr);
    browser();
    imaging();
    ExitProcess(failures);
}
