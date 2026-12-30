// A 32-bit Windows program with calls that games of around 2000 make besides DirectX: pictures of 16 bits that they draw on themselves
// and copy to a surface, keys for menu commands, and sound packed as ADPCM. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
struct Info { u32 size; int width, height; u16 planes, bits; u32 packing, bytes; int across, down; u32 used, important, masks[3]; };
struct Bitmap { int type, width, height, stride; u16 planes, bits; void *pixels; };
#pragma pack(push, 2)
struct Key { u8 flags; u16 key, command; };
#pragma pack(pop)
#include "time_zones.h"
static_assert(sizeof(Info) == 52 && sizeof(Bitmap) == 24 && sizeof(Key) == 6, "as on Windows");
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API long __stdcall GetWindowLongA(HANDLE, int);
API HANDLE __stdcall GetModuleHandleA(const char *);
API HANDLE __stdcall CreateCompatibleDC(HANDLE);
API HANDLE __stdcall CreateCompatibleBitmap(HANDLE, int, int);
API HANDLE __stdcall CreateDIBSection(HANDLE, const Info *, u32, void **, HANDLE, u32);
API HANDLE __stdcall SelectObject(HANDLE, HANDLE);
API int __stdcall DeleteObject(HANDLE);
API int __stdcall DeleteDC(HANDLE);
API int __stdcall GetObjectA(HANDLE, int, void *);
API int __stdcall BitBlt(HANDLE, int, int, int, int, HANDLE, int, int, u32);
API u32 __stdcall GetPixel(HANDLE, int, int);
API u32 __stdcall SetBkColor(HANDLE, u32);
API int __stdcall ExtTextOutA(HANDLE, int, int, u32, const Rect *, const char *, u32, const int *);
API HANDLE __stdcall CreateAcceleratorTableA(const Key *, int);
API int __stdcall DestroyAcceleratorTable(HANDLE);
API int __stdcall TranslateAcceleratorA(HANDLE, HANDLE, const Message *);
API long __stdcall DirectDrawCreate(const void *, void **, void *);
enum : u32 { COPY = 0x00cc0020, OPAQUE_RECT = 2 };

static HANDLE window;
static u32 command;
static long __stdcall procedure(HANDLE hwnd, u32 message, u32 wparam, long lparam)
{
    if (message == 0x111) command = wparam;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static HANDLE section(int width, int height, u32 green, u16 **pixels) // 16 bits, its first row at the top
{
    Info info = {40, width, -height, 1, 16, 3, 0, 0, 0, 0, 0, {green == 0x7e0 ? 0xf800u : 0x7c00u, green, 0x1f}};
    return CreateDIBSection(nullptr, &info, 0, (void **)pixels, nullptr, 0);
}

static void pictures()
{
    u16 *in = nullptr, *out = nullptr, *other = nullptr;
    HANDLE from = CreateCompatibleDC(nullptr), to = CreateCompatibleDC(nullptr);
    HANDLE a = section(4, 2, 0x3e0, &in), b = section(4, 2, 0x3e0, &out), c = section(4, 2, 0x7e0, &other), d = CreateCompatibleBitmap(nullptr, 4, 2);
    say("the program reaches the pixels", in && out && other);
    if (!in || !out || !other) return;
    Bitmap about = {};
    say("and is told of them again", GetObjectA(a, sizeof about, &about) == 24 && about.pixels == in && about.bits == 16 && about.stride == 8);
    in[0] = 0xfc00, in[1] = 0x7c00, in[4] = 0x83e0, in[5] = 0x001f;
    HANDLE before = SelectObject(from, a), old = SelectObject(to, b);
    say("a copy in the same layout", BitBlt(to, 1, 0, 3, 2, from, 0, 0, COPY));
    say("keeps every bit", out[1] == 0xfc00 && out[2] == 0x7c00 && out[5] == 0x83e0 && out[6] == 0x001f && !out[0]);
    say("a point of it", GetPixel(to, 2, 0) == 0x0000ff && GetPixel(to, 6, 0) == 0xffffffff);
    SelectObject(to, c);
    say("a copy to another layout", BitBlt(to, 0, 0, 4, 2, from, 0, 0, COPY) && other[1] == 0xf800 && (other[4] == 0x07e0 || other[4] == 0x07c0) && other[5] == 0x001f);
    SelectObject(to, d);
    say("a copy to 32 bits", BitBlt(to, 0, 0, 4, 2, from, 0, 0, COPY) && GetPixel(to, 1, 0) == 0x0000ff && GetPixel(to, 1, 1) == 0xff0000);
    in[0] = 1, in[1] = 2, in[2] = 3, in[3] = 4;
    say("a copy onto itself", BitBlt(from, 1, 0, 3, 1, from, 0, 0, COPY) && in[0] == 1 && in[1] == 1 && in[2] == 2 && in[3] == 3);

    Rect box = {1, 0, 3, 1};
    SetBkColor(to, 0x00ff00);
    say("a box filled by ExtTextOut", ExtTextOutA(to, 0, 0, OPAQUE_RECT, &box, "", 0, nullptr) && GetPixel(to, 1, 0) == 0x00ff00 && GetPixel(to, 2, 0) == 0x00ff00 &&
        GetPixel(to, 3, 0) != 0x00ff00 && GetPixel(to, 1, 1) != 0x00ff00);
    SelectObject(from, before), SelectObject(to, old);
    say("all is given back", DeleteDC(from) && DeleteDC(to) && DeleteObject(a) && DeleteObject(b) && DeleteObject(c) && DeleteObject(d));
}

struct PixelFormat { u32 size, flags, code, bits, red, green, blue, alpha; };
struct Desc { u32 size, flags, height, width; int pitch; u32 back_buffers, refresh, alpha_bits, reserved; u8 *pixels; u32 keys[8]; PixelFormat format; u32 caps; };
static_assert(sizeof(Desc) == 108, "as on Windows");
template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }

static void surface() // textures get their pictures this way, and the bit that no color needs says what can be seen through
{
    void *ddraw = nullptr, *made = nullptr;
    HANDLE dc = nullptr, from = CreateCompatibleDC(nullptr);
    u16 *in = nullptr;
    HANDLE picture = section(8, 8, 0x3e0, &in), before = SelectObject(from, picture);
    Desc desc = {sizeof desc, 0x1007, 8, 8};
    desc.format = {sizeof desc.format, 0x41, 0, 16, 0x7c00, 0x3e0, 0x1f, 0x8000}, desc.caps = 0x840;
    say("a surface with alpha", DirectDrawCreate(nullptr, &ddraw, nullptr) == 0 && call(ddraw, 20, window, 8) == 0 && call(ddraw, 6, &desc, &made, nullptr) == 0);
    if (!made || !in) return;
    in[0] = 0xffff, in[1] = 0x7fff, in[9] = 0x8000;
    say("GetDC and a copy", call(made, 17, &dc) == 0 && BitBlt(dc, 0, 0, 8, 8, from, 0, 0, COPY) && call(made, 26, dc) == 0);
    Desc locked = {sizeof locked};
    bool right = call(made, 25, nullptr, &locked, 1, nullptr) == 0;
    const u16 *second = (const u16 *)(locked.pixels + locked.pitch), *first = (const u16 *)locked.pixels;
    say("the surface has every bit", right && first[0] == 0xffff && first[1] == 0x7fff && !first[2] && second[1] == 0x8000);
    call(made, 32, nullptr), call(made, 2), call(ddraw, 2);
    SelectObject(from, before), DeleteDC(from), DeleteObject(picture);
}

// A dialog with one button: style, size, no menu, no class, no title; then the button.
static const u16 dialog[] = {0x0000, 0x9000, 0, 0, 1, 10, 10, 60, 40, 0, 0, 0,  0, 0x5000, 0, 0, 5, 5, 40, 12, 7, 0xffff, 0x80, 'A', 0, 0};
typedef long (__stdcall *Procedure)(HANDLE, u32, u32, long);
API HANDLE __stdcall CreateDialogIndirectParamA(HANDLE, const void *, HANDLE, void *, long);
API int __stdcall DestroyWindow(HANDLE);
API long __stdcall SetWindowLongA(HANDLE, int, long);
API long __stdcall CallWindowProcA(Procedure, HANDLE, u32, u32, long);
API long __stdcall SendMessageA(HANDLE, u32, u32, long);
API int __stdcall PostMessageA(HANDLE, u32, u32, long);
API HANDLE __stdcall GetParent(HANDLE);
API HANDLE __stdcall GetDlgItem(HANDLE, int);
enum { PROCEDURE = -4, OF_DIALOG = 4, OWN_NUMBER = 8 };

static int own_messages, dialog_messages;
static Procedure before_ours;
static int __stdcall in_dialog(HANDLE, u32 message, u32, long) { return message == 0x400 ? ++dialog_messages : 0; }
static long __stdcall in_front(HANDLE hwnd, u32 message, u32 wparam, long lparam)
{
    ++own_messages;
    if (message == 2) SetWindowLongA(hwnd, PROCEDURE, (long)before_ours); // as it goes, and passed on all the same
    return CallWindowProcA(before_ours, hwnd, message, wparam, lparam);
}

static void a_procedure_in_front()
{
    HANDLE made = CreateDialogIndirectParamA(nullptr, dialog, window, (void *)in_dialog, 0);
    say("a dialog from memory", made && GetDlgItem(made, 7));
    say("its own number and procedure", SetWindowLongA(made, OWN_NUMBER, -5) == 0 && GetWindowLongA(made, OWN_NUMBER) == -5 && GetWindowLongA(made, OF_DIALOG) == (long)in_dialog);
    before_ours = (Procedure)GetWindowLongA(made, PROCEDURE);
    say("a procedure in front of it", before_ours && SetWindowLongA(made, PROCEDURE, (long)in_front) == (long)before_ours);
    SendMessageA(made, 0x400, 0, 0);
    say("hears first, and passes it on", own_messages == 1 && dialog_messages == 1);
    say("the dialog's put back as it goes", DestroyWindow(made) && own_messages >= 2);
    made = CreateDialogIndirectParamA(nullptr, dialog, window, (void *)in_dialog, 0);
    SetWindowLongA(made, PROCEDURE, (long)in_front), SetWindowLongA(made, PROCEDURE, (long)before_ours), own_messages = dialog_messages = 0;
    SendMessageA(made, 0x400, 0, 0);
    say("and hears alone after it is", !own_messages && dialog_messages == 1 && DestroyWindow(made));
}

struct Page { u32 size, flags; HANDLE program; const void *shape; HANDLE icon; const char *title; void *procedure; long own; void *event; u32 *count; u32 more; };
struct Sheet { u32 size, flags; HANDLE parent, program, icon; const char *title; u32 count, first; const HANDLE *pages; void *event; };
struct Notice { HANDLE from; u32 id, code; long more; };
static_assert(sizeof(Page) == 44 && sizeof(Sheet) == 40, "as on Windows, with 4 bytes of our own");
API HANDLE __stdcall CreatePropertySheetPageA(const Page *);
API int __stdcall PropertySheetA(const Sheet *);

static u32 sheet_seen, page_seen;
static int __stdcall in_page(HANDLE hwnd, u32 message, u32, long lparam)
{
    if (message == 0x110) {
        const Page *own = (const Page *)lparam;
        if (own->own == 1234 && own->more == 99 && own->procedure == (void *)in_page && GetDlgItem(hwnd, 7)) page_seen |= 1;
        return 1;
    }
    if (message != 0x4e) return 0;
    const Notice *notice = (const Notice *)lparam;
    if (notice->from != GetParent(hwnd)) page_seen |= 0x100;
    if (notice->code == (u32)-200) page_seen |= 2, PostMessageA(notice->from, 0x111, 1, 0); // it shows: press OK
    if (notice->code == (u32)-202) page_seen |= page_seen & 4 ? 8 : 4; // the first time, it is not done yet
    if (notice->code == (u32)-202 && !(page_seen & 8)) PostMessageA(notice->from, 0x111, 1, 0), SetWindowLongA(hwnd, 0, 2);
    else SetWindowLongA(hwnd, 0, 0);
    return 1;
}
static u32 __stdcall page_event(HANDLE, u32 message, const Page *own) { if (own->more == 99) page_seen |= 0x10 << message; return 1; }
static int __stdcall sheet_event(HANDLE hwnd, u32 message, const u16 *shape) { sheet_seen |= message == 2 && !hwnd && shape && shape[4] ? 1 : message == 1 && hwnd ? 2 : 0; return 0; }

static void settings()
{
    const Page page = {sizeof page, 1 | 8 | 0x80, nullptr, dialog, nullptr, "One", (void *)in_page, 1234, (void *)page_event, nullptr, 99};
    const HANDLE pages[] = {CreatePropertySheetPageA(&page)};
    const Sheet sheet = {sizeof sheet, 0x180, window, nullptr, nullptr, "Settings", 1, 0, pages, (void *)sheet_event};
    say("a property sheet", pages[0] && PropertySheetA(&sheet) > 0);
    say("its own procedure hears of it", sheet_seen == 3);
    say("so does the page, with what it keeps", page_seen == (1 | 2 | 4 | 8 | 0x20 | 0x40));
}

API u32 __stdcall DirectSoundEnumerateA(void *, void *);
API void *__stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(void *, const char *);
static int sound_devices, sound_right;
static int __stdcall hear_sound_device(const void *id, const char *description, const char *module, void *enough)
{
    sound_right += description && module && !!id == !!sound_devices; // only the primary device has no identifier
    return ++sound_devices != *(int *)enough;
}

static void sounds()
{
    int all = 9, one = 1;
    say("sound devices, the primary one first", DirectSoundEnumerateA((void *)hear_sound_device, &all) == 0 && sound_devices == 2 && sound_right == 2);
    sound_devices = 0;
    say("no more than are asked for", DirectSoundEnumerateA((void *)hear_sound_device, &one) == 0 && sound_devices == 1);
    say("to nobody", DirectSoundEnumerateA(nullptr, nullptr) == 0x80070057u);
    void *library = LoadLibraryA("dsound.dll");
    auto number = [library](u32 n) { return GetProcAddress(library, (const char *)n); };
    typedef u32(__stdcall * Each)(void *, void *);
    typedef u32(__stdcall * Make)(void *, void **, void *);
    const Each wide = (Each)number(3), record = (Each)number(7), record_wide = (Each)number(8);
    sound_devices = sound_right = 0;
    say("with wide names, by its number", wide && wide((void *)hear_sound_device, &all) == 0 && sound_devices == 2 && sound_right == 2);
    sound_devices = 0;
    say("nothing records", record && record_wide && record((void *)hear_sound_device, &all) == 0 && record_wide((void *)hear_sound_device, &all) == 0 && !sound_devices);
    static const u32 numbers[] = {6, 12};
    for (const u32 n : numbers) {
        void *made = (void *)1;
        const Make make = (Make)number(n);
        say("so there is nothing to record with", make && make(nullptr, &made, nullptr) == 0x88780078u && !made);
    }
}

static void keys()
{
    const Key wanted[] = {{1, 0x74, 500}, {1 | 8, 'S', 501}}; // F5, and Control with S
    HANDLE table = CreateAcceleratorTableA(wanted, 2);
    Message down = {window, 0x100, 0x74, 1};
    say("a key for a command", table && TranslateAcceleratorA(window, table, &down) && command == (500 | 1 << 16));
    command = 0, down.wparam = 'S';
    say("not without Control", !TranslateAcceleratorA(window, table, &down) && !command);
    down.message = 0x101, down.wparam = 0x74;
    say("not when it is let go", !TranslateAcceleratorA(window, table, &down) && !command);
    say("the table goes", DestroyAcceleratorTable(table));
}

#pragma pack(push, 1)
struct Format { u16 tag, channels; u32 rate, bytes; u16 block, bits, extra; };
struct Adpcm { Format format; u16 samples, count; short weights[7][2]; };
#pragma pack(pop)
struct Details { u32 size, type, compiler; u16 maker, product; u32 acm, driver, support, formats, filters, icon; char name[32], more[848]; };
struct Header { u32 size, status, user; const void *in; u32 in_size, in_used, in_user; void *out; u32 out_size, out_used, out_user, reserved[10]; };
static_assert(sizeof(Format) == 18 && sizeof(Adpcm) == 50 && sizeof(Details) == 920 && sizeof(Header) == 84, "as on Windows");
API u32 __stdcall acmMetrics(HANDLE, u32, void *);
API u32 __stdcall acmDriverEnum(void *, u32, u32);
API u32 __stdcall acmDriverDetailsA(HANDLE, Details *, u32);
API u32 __stdcall acmDriverOpen(HANDLE *, HANDLE, u32);
API u32 __stdcall acmDriverClose(HANDLE, u32);
API u32 __stdcall acmFormatSuggest(HANDLE, const void *, Format *, u32, u32);
API u32 __stdcall acmStreamOpen(HANDLE *, HANDLE, const void *, const Format *, void *, u32, u32, u32);
API u32 __stdcall acmStreamClose(HANDLE, u32);
API u32 __stdcall acmStreamSize(HANDLE, u32, u32 *, u32);
API u32 __stdcall acmStreamPrepareHeader(HANDLE, Header *, u32);
API u32 __stdcall acmStreamConvert(HANDLE, Header *, u32);
API u32 __stdcall acmStreamUnprepareHeader(HANDLE, Header *, u32);

static int __stdcall codec(HANDLE id, u32 found, u32)
{
    Details details = {sizeof details};
    const char *name = "MS-ADPCM", *at = details.name;
    if (acmDriverDetailsA(id, &details, 0)) return 1;
    while (*name && *name == *at) ++name, ++at;
    if (*name || *at) return 1;
    *(HANDLE *)found = id;
    return 0;
}

static void sound()
{
    HANDLE id = nullptr, driver = nullptr, stream = nullptr;
    u32 largest = 0, size = 0;
    Adpcm packed = {{2, 1, 22050, 11025, 8, 4, 32}, 4, 7, {{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}}};
    Format plain = {1};
    plain.bits = 16;
    say("the codec is listed", acmDriverEnum((void *)codec, (u32)&id, 0) == 0 && id && acmDriverOpen(&driver, id, 0) == 0);
    say("the largest format", acmMetrics(nullptr, 50, &largest) == 0 && largest >= sizeof packed);
    say("what it can give", acmFormatSuggest(driver, &packed, &plain, sizeof plain, 0x90000) == 0 && plain.channels == 1 && plain.rate == 22050 && plain.block == 2);
    say("a stream", acmStreamOpen(&stream, driver, &packed, &plain, nullptr, 0, 0, 0) == 0 && stream);
    if (!stream) return;
    say("how much comes out", acmStreamSize(stream, 16, &size, 0) == 0 && size == 16);
    // Each block: which weights, the step 16, the second sample 100, the first 50, then the codes 1 and -1.
    static const u8 in[16] = {0, 16, 0, 100, 0, 50, 0, 0x1f, 0, 16, 0, 0x9c, 0xff, 0xce, 0xff, 0x1f};
    short out[9] = {0, 0, 0, 0, 0, 0, 0, 0, 77};
    Header header = {sizeof header};
    header.in = in, header.in_size = sizeof in, header.out = out, header.out_size = 16;
    say("not before it is prepared", acmStreamConvert(stream, &header, 4) == 514);
    say("unpacked", acmStreamPrepareHeader(stream, &header, 0) == 0 && acmStreamConvert(stream, &header, 4) == 0 && header.in_used == 16 && header.out_used == 16 && header.status & 0x10000);
    say("the samples", out[0] == 50 && out[1] == 100 && out[2] == 116 && out[3] == 100 && out[4] == -50 && out[5] == -100 && out[6] == -84 && out[7] == -100 && out[8] == 77);
    say("all is closed", acmStreamUnprepareHeader(stream, &header, 0) == 0 && acmStreamClose(stream, 0) == 0 && acmDriverClose(driver, 0) == 0);
    packed.samples = 1; // a damaged file: no block has fewer than two
    say("a wrong count is not believed", acmStreamOpen(&stream, nullptr, &packed, &plain, nullptr, 0, 0, 0) == 0 && acmStreamSize(stream, 8, &size, 0) == 0 && size == 8 && acmStreamClose(stream, 0) == 0);
}

struct Spot { int x, y; };
API HANDLE __stdcall WindowFromPoint(Spot);
extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)procedure, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "around 2000"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "around 2000", "around 2000", 0x90000000u, 0, 0, 100, 100, nullptr, nullptr, kind.program, nullptr);
    say("a window and its program", window && (HANDLE)GetWindowLongA(window, -6) == kind.program);
    say("the window at a place", WindowFromPoint({50, 50}) == window && !WindowFromPoint({5000, 5000}));
    pictures(), surface(), a_procedure_in_front(), settings(), sounds(), keys(), sound(), zones::check_zones();
    ExitProcess(failures);
}
