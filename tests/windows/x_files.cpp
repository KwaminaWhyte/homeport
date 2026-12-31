// A 32-bit Windows program that reads and writes DirectX's .x files with D3DXOF, as games before Direct3D 9 load their models. x_files.py made the
// files. Its exit code is the number of failures.
#include "report.h"

#include "x_files.h"

typedef long HRESULT;
typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
typedef void **Object; // its first word is the table of methods
API HRESULT __stdcall DirectXFileCreate(void **);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int __stdcall DeleteFileA(const char *);

static const Guid POINT = {0x0f1e2d3c, 0x4b5a, 0x6978, {0x87, 0x96, 0xa5, 0xb4, 0xc3, 0xd2, 0xe1, 0xf0}}, BOX = {0x0f1e2d3c, 0x4b5a, 0x6978, {0x87, 0x96, 0xa5, 0xb4, 0xc3, 0xd2, 0xe1, 0xf1}};
static const Guid FIRST = {0x11223344, 0x5566, 0x7788, {0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x00}};
#define XFILE(a) {a, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}}
static const Guid DATA = XFILE(0x3d82ab44), REFERENCE = XFILE(0x3d82ab45);
enum { FROM_FILE, FROM_RESOURCE, FROM_MEMORY, FROM_URL = 8 };
static HRESULT problem(u32 code) { return (HRESULT)(0x88760000u | code); }
enum { BAD_VALUE = 851, NOT_FOUND = 855, NO_FILE = 857, NO_RESOURCE = 858, BAD_TYPE = 861, BAD_VERSION = 862, BAD_FLOATS = 863, BAD_FILE = 865, PARSE_ERROR = 866, NO_TEMPLATE = 867, BAD_ARRAY = 868,
       BAD_REFERENCE = 869, NO_MORE = 871 };

template <class... A> static HRESULT call(void *object, int method, A... a)
{
    return ((HRESULT(__stdcall *)(void *, A...))(*(Object *)object)[method])(object, a...);
}
template <int Slot, class R = int, class... A> static R call(void *object, A... a) { return ((R(__stdcall *)(void *, A...))(*(Object *)object)[Slot])(object, a...); }
#include "x_saved.h"
static bool same(const void *a, const void *b, u32 size)
{
    for (u32 i = 0; i < size; ++i) if (((const u8 *)a)[i] != ((const u8 *)b)[i]) return false;
    return true;
}
static u32 length(const char *text) { u32 n = 0; while (text[n]) ++n; return n; }

#pragma pack(push, 1)
struct Point { float x, y; double z; };
struct Box { u16 kind; Point corner; const char *picture; u32 count; Point points[2]; u8 grid[6]; };
#pragma pack(pop)
struct Memory { const void *at; u32 size; };
struct Resource { void *module; const char *name, *type; };

static bool named(void *object, const char *name)
{
    char text[40];
    u32 size = 0, small = 1, wanted = length(name) + 1;
    if (call(object, 3, (char *)nullptr, &size) || size != (wanted > 1 ? wanted : 0)) return false;
    if (!size) return true;
    if (call(object, 3, text, &small) != problem(BAD_VALUE) || small != wanted) return false;
    size = sizeof text;
    return !call(object, 3, text, &size) && size == wanted && same(text, name, wanted);
}

static void look(void *reader, const char *how, const void *source, u32 options)
{
    void *all = nullptr, *first = nullptr, *second = nullptr, *large = nullptr, *next = nullptr, *data = nullptr, *found = nullptr;
    OutputDebugStringA(how);
    OutputDebugStringA("\n");
    say("opens", !call(reader, 3, source, options, &all) && all);
    if (!all) return;
    const Guid *type = nullptr;
    Guid id = {};
    say("the first object", !call(all, 3, &first) && first && named(first, "first") && !call(first, 4, &id) && same(&id, &FIRST, 16) && !call(first, 6, &type) && same(type, &BOX, 16));
    if (!first) return;

    const Box expected = {7, {1.5f, -2.25f, 1000}, nullptr, 2, {{1, 2, 3}, {.5f, -.5f, 4}}, {1, 2, 3, 4, 5, 255}};
    Box *box = nullptr;
    u32 size = 0;
    say("its data", !call(first, 5, (const char *)nullptr, &size, &box) && size == sizeof *box && box->kind == 7 && same(&box->corner, &expected.corner, 16) && same(&box->count, &expected.count, 42));
    say("a text in it", box && same(box->picture, "models\\wall.png", 16));
    void *part = nullptr;
    say("a member of it", !call(first, 5, "points", &size, &part) && size == 32 && part == box->points && !call(first, 5, "grid", &size, &part) && size == 6 && part == box->grid);
    say("one that it does not have", call(first, 5, "color", &size, &part) == problem(BAD_VALUE) && !part);

    say("an object in it", !call(first, 7, &next) && next && named(next, "01_inside") && call(next, 0, &REFERENCE, &found) < 0 && !found && !call(next, 0, &DATA, &data) && data);
    float *point = nullptr;
    say("and its data", data && !call(data, 6, &type) && same(type, &POINT, 16) && !call(data, 5, (const char *)nullptr, &size, &point) && size == 16 && point[0] == 9 && point[1] == 8);
    if (data) call(data, 2);
    if (next) call(next, 2);
    next = data = nullptr;
    say("a reference by name", !call(first, 7, &next) && call(next, 0, &DATA, &found) < 0 && !call(next, 0, &REFERENCE, &found) && named(found, "second") && !call(found, 5, &data) && named(data, "second"));
    say("which can be let go of", data && !call(data, 2) && call(found, 2) == 1 && !call(next, 2));
    next = data = nullptr;
    say("a reference by its number", !call(first, 7, &next) && !call(next, 0, &REFERENCE, &found) && !call(found, 5, &data) && named(data, "first"));
    if (data) call(data, 2), call(found, 2), call(next, 2);
    next = data = nullptr;
    say("a reference to nothing", !call(first, 7, &next) && !call(next, 0, &REFERENCE, &found) && call(found, 5, &data) == problem(BAD_REFERENCE) && !data);
    if (next) call(found, 2), call(next, 2);
    say("no more in it", call(first, 7, &next) == problem(NO_MORE) && !next);

    Box *plain = nullptr;
    say("the second object", !call(all, 3, &second) && named(second, "second") && !call(second, 5, (const char *)nullptr, &size, &plain) && size == sizeof *plain - 32 && plain->kind == 65535 && !plain->count && !*plain->picture);
    u32 *numbers = nullptr;
    say("a long one without a name", !call(all, 3, &large) && named(large, "") && !call(large, 5, "numbers", &size, &numbers) && size == LONG_COUNT * 4);
    bool right = numbers != nullptr;
    for (u32 i = 0; right && i < LONG_COUNT; ++i) right = numbers[i] == (i * i & 0xffff);
    say("each of its numbers", right);
    say("no more objects", call(all, 3, &next) == problem(NO_MORE) && !next && call(all, 3, &next) == problem(NO_MORE));
    say("one by its name", !call(all, 5, "01_inside", &data) && named(data, "01_inside") && !call(data, 2) && call(all, 5, "none", &data) == problem(NOT_FOUND) && !data);
    say("one by its number", !call(all, 4, &FIRST, &data) && named(data, "first") && !call(data, 2) && call(all, 4, &BOX, &data) == problem(NOT_FOUND));
    say("the data outlives the reader", !call(all, 2) && box->kind == 7 && same(box->picture, "models", 6) && named(first, "first"));
    say("everything is given back", !call(first, 2) && !call(second, 2) && !call(large, 2));
}

static void *open_text(void *reader, const char *text, HRESULT *result)
{
    void *all = nullptr;
    const Memory memory = {text, length(text)};
    *result = call(reader, 3, &memory, FROM_MEMORY, &all);
    return all;
}
// What GetNextDataObject says about the object after the first few, or what CreateEnumObject says.
static HRESULT refusal(void *reader, const char *text, u32 good = 0)
{
    HRESULT result = 0;
    void *all = open_text(reader, text, &result), *object = nullptr;
    if (!all) return result;
    for (u32 i = 0; !(result = call(all, 3, &object)); ++i) call(object, 2), result = i < good ? 0 : 1;
    if (call(all, 3, &object) != result) result = 1; // it says so again
    call(all, 2);
    return result;
}

extern "C" void __stdcall start()
{
    void *reader = nullptr, *none = nullptr;
    say("the reader", !DirectXFileCreate(&reader) && reader);
    if (!reader) ExitProcess(failures);
#define BYTES(name) name, (u32)sizeof name
    say("templates of no format", call(reader, 5, "not at all a file", 17) == problem(BAD_TYPE));
    say("templates that end too soon", call(reader, 5, templates_binary, sizeof templates_binary - 30) == problem(PARSE_ERROR));
    say("no template yet", refusal(reader, "xof 0302txt 0032 Point { 1;2;3; }") == problem(NO_TEMPLATE));
    say("templates", !call(reader, 5, BYTES(templates_binary)));
    const Memory in_memory[] = {{BYTES(file_text)}, {BYTES(file_binary)}, {BYTES(file_wide)}, {BYTES(file_text_packed)}, {BYTES(file_binary_packed)}};
    look(reader, "-- text", &in_memory[0], FROM_MEMORY);
    look(reader, "-- binary", &in_memory[1], FROM_MEMORY);
    look(reader, "-- binary with floats of 64 bits", &in_memory[2], FROM_MEMORY);
    call(reader, 2);
    DirectXFileCreate(&reader);
    say("the same templates as text", !call(reader, 5, BYTES(templates_text)));
    look(reader, "-- text, packed", &in_memory[3], FROM_MEMORY);
    look(reader, "-- binary, packed", &in_memory[4], FROM_MEMORY);
    const Resource resource = {nullptr, (const char *)5, "MESH"}, missing = {nullptr, (const char *)6, "MESH"};
    look(reader, "-- a resource", &resource, FROM_RESOURCE);
    HANDLE file = CreateFileA("made.x", 0x40000000, 0, nullptr, 2, 0, nullptr);
    u32 written = 0;
    WriteFile(file, BYTES(file_text_packed), &written, nullptr);
    CloseHandle(file);
    look(reader, "-- a file", ".\\MADE.X", FROM_FILE);
    DeleteFileA("made.x");

    OutputDebugStringA("-- what cannot be read\n");
    say("a file that is not there", call(reader, 3, "none.x", FROM_FILE, &none) == problem(NO_FILE) && !none);
    say("a resource that is not there", call(reader, 3, &missing, FROM_RESOURCE, &none) == problem(NO_RESOURCE) && !none);
    say("from the web", call(reader, 3, "http://localhost/a.x", FROM_URL, &none) == problem(BAD_VALUE) && !none);
    say("other formats", refusal(reader, "xof 0302") == problem(BAD_TYPE) && refusal(reader, "xof 0302doc 0032") == problem(BAD_TYPE) && refusal(reader, "xof 0901txt 0032") == problem(BAD_VERSION)
        && refusal(reader, "xof 0302txt 0016") == problem(BAD_FLOATS));
    bool ends = true;
    for (u32 size = 16; size < sizeof file_text_packed; size += size < 60 ? 1 : 997) {
        const Memory cut = {file_text_packed, size};
        ends &= call(reader, 3, &cut, FROM_MEMORY, &none) == problem(BAD_FILE) && !none;
    }
    say("a packed file that ends too soon", ends);
#define X "xof 0302txt 0032 "
    say("an empty one", refusal(reader, X) == problem(NO_MORE));
    say("an object that ends too soon", refusal(reader, X "Point a { 1;2;3; } Point { 1;2", 1) == problem(PARSE_ERROR));
    say("one with a value too few", refusal(reader, X "Point { 1;2; }") == problem(PARSE_ERROR));
    say("one with a value too many", refusal(reader, X "Point { 1;2;3;4; }") == problem(PARSE_ERROR));
    say("a text for a number", refusal(reader, X "Point { 1;2;\"3\"; }") == problem(PARSE_ERROR));
    say("a text without an end", refusal(reader, X "Box { 1;1;2;3;\"abc") == problem(PARSE_ERROR));
    say("more numbers than there are", refusal(reader, X "Long { 4294967295; 1,2,3; }") == problem(PARSE_ERROR));
    say("an array of unknown size", refusal(reader, X "template Odd { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1ff> array DWORD a[b]; }") == problem(BAD_ARRAY));
    say("templates in a file are its own", refusal(reader, X "template Own { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1fe> DWORD a; } Own { 1; }", 1) == problem(NO_MORE) && refusal(reader, X "Own { 1; }") == problem(NO_TEMPLATE));
    saved::check(reader);
    say("the reader is given back", !call(reader, 2));
    ExitProcess(failures);
}
