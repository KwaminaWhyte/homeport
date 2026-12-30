// Controls that a call makes, the dialogs for a color, a font and a folder, and SHFileOperation. The run presses Return in the first two
// dialogs and answers the third one by its title. The exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
struct ToolButton { int picture, command; unsigned char state, style, room[2]; u32 data; long text; };
struct AddPictures { HANDLE from; u32 bitmap; };
struct UpDownNotice { HANDLE from; u32 id, code; int position, step; };
struct ColorChoice { u32 size; HANDLE owner, instance; u32 color; u32 *own; u32 flags, data; void *hook; const char *name; };
struct Font { long height, width, escapement, orientation, weight; unsigned char italic, underline, strike, set, out, clip, quality, pitch; char face[32]; };
struct FontChoice { u32 size; HANDLE owner, dc; Font *font; int points; u32 flags, color, data; void *hook; const char *name; HANDLE instance; char *style; u16 kind, room; int least, most; };
struct Browse { HANDLE owner; void *root; char *name; const char *title; u32 flags; void *function; long data; int picture; };
#pragma pack(push, 1)
struct FileOperation { HANDLE window; u32 kind; const void *from, *to; u16 flags; int aborted; void *names; const char *title; };
#pragma pack(pop)
static_assert(sizeof(ToolButton) == 20 && sizeof(ColorChoice) == 36 && sizeof(FontChoice) == 60 && sizeof(Browse) == 32 && sizeof(FileOperation) == 30, "as on Windows");

API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DestroyWindow(HANDLE);
API long __stdcall SendMessageA(HANDLE, u32, u32, long);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API long __stdcall SetWindowLongA(HANDLE, int, long);
API int __stdcall GetWindowTextA(HANDLE, char *, int);
API HANDLE __stdcall CreateStatusWindowA(long, const char *, HANDLE, u32);
API HANDLE __stdcall CreateToolbarEx(HANDLE, u32, u32, int, HANDLE, u32, const ToolButton *, int, int, int, int, int, u32);
API HANDLE __stdcall CreateUpDownControl(u32, int, int, int, int, HANDLE, int, HANDLE, HANDLE, int, int, int);
API int __stdcall ChooseColorA(ColorChoice *);
API int __stdcall ChooseFontA(FontChoice *);
API u32 __stdcall CommDlgExtendedError();
API void *__stdcall SHBrowseForFolderA(Browse *);
API int __stdcall SHGetPathFromIDListA(const void *, char *);
API int __stdcall SHFileOperationA(FileOperation *);
API int __stdcall SHFileOperationW(FileOperation *);
API u32 __stdcall GetTempPathA(u32, char *);
API int __stdcall CreateDirectoryA(const char *, void *);
API u32 __stdcall GetFileAttributesA(const char *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall CloseHandle(HANDLE);

template <class T> static long l(T *value) { return reinterpret_cast<long>(value); }
static bool same(const char *one, const char *other)
{
    for (; *one && *one == *other; ++one, ++other) {}
    return *one == *other;
}
// Two texts one after the other, and a second zero at the end: a list with one name.
static const char *name_in(char *out, const char *folder, const char *name)
{
    char *at = out;
    while (*folder) *at++ = *folder++;
    while (*name) *at++ = *name++;
    at[0] = at[1] = 0;
    return out;
}

static HANDLE frame;
static int asked, command;
static long __stdcall procedure(HANDLE window, u32 message, u32 wparam, long lparam)
{
    if (message == 0x111) command = static_cast<int>(wparam & 0xffff);
    if (message == 0x4e && reinterpret_cast<UpDownNotice *>(lparam)->code == 0u - 722) {
        auto notice = reinterpret_cast<UpDownNotice *>(lparam);
        asked = notice->position, notice->step *= 10; // the program makes larger steps
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void controls()
{
    char text[32];
    long right[3] = {50, 120, -1}, place[4] = {}, back[3] = {};
    HANDLE bar = CreateStatusWindowA(0x50000000, "fine", frame, 3);
    say("a status bar", bar && SendMessageA(bar, 0x404, 3, l(right)) && SendMessageA(bar, 0x406, 3, l(back)) == 3 && back[1] == 120);
    say("its words", SendMessageA(bar, 0x40b, 1, l(L"wide")) && SendMessageA(bar, 0x402, 1, l(text)) == 4 && same(text, "wide") && SendMessageA(bar, 0x402, 0, l(text)) == 4 && same(text, "fine"));
    say("where a part is", SendMessageA(bar, 0x40a, 1, l(place)) && place[0] == 52 && place[2] == 120 && DestroyWindow(bar));

    const ToolButton buttons[] = {{0, 11, 4, 0, {}, 77, -1}, {0, 0, 0, 1, {}, 0, 0}, {1, 12, 4, 0, {}, 0, l("Go")}};
    ToolButton read = {};
    bar = CreateToolbarEx(frame, 0x10000000, 4, 0, nullptr, 0, buttons, 3, 0, 0, 16, 15, 20);
    say("a tool bar", bar && SendMessageA(bar, 0x418, 0, 0) == 3 && SendMessageA(bar, 0x417, 0, l(&read)) && read.command == 11 && read.data == 77);
    say("its text", SendMessageA(bar, 0x42d, 12, l(text)) == 2 && same(text, "Go") && SendMessageA(bar, 0x41d, 2, l(place)) && place[2] > place[0]);
    SendMessageA(bar, 0x201, 1, (place[1] + 4) << 16 | (place[0] + 4)), SendMessageA(bar, 0x202, 0, (place[1] + 4) << 16 | (place[0] + 4));
    say("pressed", command == 12 && DestroyWindow(bar));

    HANDLE field = CreateWindowExA(0, "Edit", "", 0x50000000, 10, 60, 60, 20, frame, reinterpret_cast<HANDLE>(5), nullptr, nullptr);
    HANDLE pair = CreateUpDownControl(0x50000006, 0, 0, 0, 0, frame, 6, nullptr, field, 100, -100, 7);
    long low = 0, high = 0;
    SendMessageA(pair, 0x470, static_cast<u32>(l(&low)), l(&high));
    say("an up-down control", pair && low == -100 && high == 100 && GetWindowTextA(field, text, 32) == 1 && same(text, "7"));
    say("its field", SendMessageA(pair, 0x46a, 0, 0) == l(field));
    SendMessageA(pair, 0x201, 1, 4 << 16 | 4), SendMessageA(pair, 0x202, 0, 4 << 16 | 4);
    say("the program changes the step", asked == 7 && GetWindowTextA(field, text, 32) == 2 && same(text, "17") && DestroyWindow(pair) && DestroyWindow(field));
}

static void dialogs()
{
    static u32 own[16];
    ColorChoice color = {36, frame, nullptr, 0x123456, own, 1};
    say("a color", ChooseColorA(&color) == 1 && color.color == 0x123456 && !CommDlgExtendedError());
    color.size = 8;
    say("a structure that is too small", !ChooseColorA(&color) && CommDlgExtendedError() == 1);
    Font font = {-20, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "Arial"};
    FontChoice about = {60, frame, nullptr, &font, 0, 0x41};
    say("a font", ChooseFontA(&about) == 1 && about.points > 0 && font.height == -20 && same(font.face, "Arial") && about.kind == 0x400);
    static char name[260], path[260];
    Browse browse = {frame, nullptr, name, "Where to"};
    const void *place = SHBrowseForFolderA(&browse);
    say("a folder", place && SHGetPathFromIDListA(place, path) && path[1] == ':' && same(name, "private"));
    browse.title = "Another one";
    say("nobody chooses", !SHBrowseForFolderA(&browse));
}

static void files()
{
    static char folder[260], first[300], second[300], third[300];
    say("a place for them", GetTempPathA(260, folder) > 0);
    CreateDirectoryA(name_in(first, folder, "made_by_call"), nullptr);
    say("a folder", GetFileAttributesA(first) != ~0u);
    CloseHandle(CreateFileA(name_in(second, folder, "made_by_call\\a.txt"), 0x40000000, 0, nullptr, 2, 0x80, nullptr));
    FileOperation about = {frame, 2, first, name_in(third, folder, "made_by_call_too"), 0x14, 9};
    say("copied", SHFileOperationA(&about) == 0 && !about.aborted && GetFileAttributesA(name_in(second, folder, "made_by_call_too\\a.txt")) != ~0u);
    about.kind = 3, about.from = third, about.to = nullptr;
    say("deleted", SHFileOperationA(&about) == 0 && GetFileAttributesA(third) == ~0u);
    static u16 wide[300];
    int i = 0;
    for (; first[i]; ++i) wide[i] = static_cast<unsigned char>(first[i]);
    wide[i] = wide[i + 1] = 0, about.from = wide;
    say("and by its wide name", SHFileOperationW(&about) == 0 && GetFileAttributesA(first) == ~0u);
    say("what is not there", SHFileOperationW(&about) == 2);
}

extern "C" void start()
{
    frame = CreateWindowExA(0, "Static", "frame", 0x10cf0000, 0, 0, 400, 300, nullptr, nullptr, nullptr, nullptr);
    SetWindowLongA(frame, -4, l(procedure));
    controls(), files(), dialogs();
    DestroyWindow(frame);
    ExitProcess(failures);
}
