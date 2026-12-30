// GDI+: pictures out of files and back into them, and the stream in memory that they come through.
#include "objects.h"

API void *SHCreateMemStream(const u8 *, u32);
API void *GetProcAddress(void *, const char *);
struct Input { u32 version; void *told; int no_thread, no_codecs; };
struct Bits { u32 width, height; int stride, format; u8 *first; u64 more; };
struct Part { int x, y, width, height; };
struct Codec { Guid id, format; const wchar_t *name, *library, *description, *extensions, *type; u32 flags, version, signatures, length; const u8 *pattern, *mask; };
struct Parameters { u32 count; Guid what; u32 values, type; const u32 *value; };
static_assert(sizeof(Input) == 24 && sizeof(Bits) == 32 && sizeof(Codec) == 104 && sizeof(Parameters) == 40, "as on 64-bit Windows");
API u32 GdiplusStartup(u64 *, const Input *, void *);
API void GdiplusShutdown(u64);
API u32 GdipCreateBitmapFromStream(void *, void **);
API u32 GdipCreateBitmapFromScan0(int, int, int, int, void *, void **);
API u32 GdipCloneImage(void *, void **);
API u32 GdipDisposeImage(void *);
API u32 GdipGetImageWidth(void *, u32 *);
API u32 GdipGetImageHeight(void *, u32 *);
API u32 GdipGetImagePixelFormat(void *, int *);
API u32 GdipBitmapLockBits(void *, const Part *, u32, int, Bits *);
API u32 GdipBitmapUnlockBits(void *, Bits *);
API u32 GdipGetImageEncodersSize(u32 *, u32 *);
API u32 GdipGetImageEncoders(u32, u32, Codec *);
API u32 GdipSaveImageToStream(void *, void *, const Guid *, const Parameters *);
enum : int { RGB24 = 0x21808, RGB32 = 0x22009, ARGB = 0x26200a, PARGB = 0xe200b };
enum : u32 { READ = 1, WRITE = 2, MINE_TOO = 4 };

// Red, a green that can hardly be seen, a blue that is half clear, and nothing.
static const u8 PNG[] = {
    137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,6,0,0,0,114,182,13,36,0,0,0,25,73,68,65,84,120,218,99,248,207,192,240,159,235,132,28,
    51,3,144,110,96,100,98,102,0,0,50,199,4,119,32,81,113,225,0,0,0,0,73,69,78,68,174,66,96,
    130};
static const u32 SEEN[4] = {0xffff0000, 0x030ac81e, 0x800000ff, 0x00010203};

static bool same_text(const wchar_t *a, const wchar_t *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static u64 place_after(void *stream, long long move, u32 origin)
{
    u64 place = ~0ull;
    call<5>(stream, move, origin, &place);
    return place;
}

static void streams()
{
    u8 text[8] = {};
    u32 done = 9;
    void *stream = SHCreateMemStream((const u8 *)"abcdef", 6), *copy = nullptr;
    say("a stream with six letters", stream && call<3>(stream, text, 4u, &done) == 0 && done == 4 && text[0] == 'a' && text[3] == 'd');
    say("a copy goes on from there", call<13>(stream, &copy) == 0 && copy && call<3>(copy, text, 2u, &done) == 0 && done == 2 && text[0] == 'e' && release(copy) == 0);
    say("the end", call<3>(stream, text, 4u, &done) == 1 && done == 2 && text[1] == 'f' && call<3>(stream, text, 4u, &done) == 1 && done == 0);
    say("it grows", place_after(stream, 2, 2) == 8 && call<4>(stream, "xy", 2u, &done) == 0 && done == 2 && place_after(stream, -4, 1) == 6 && call<3>(stream, text, 4u, &done) == 0 && !text[0] && !text[1] && text[2] == 'x');
    say("not before its beginning", call<5>(stream, -1ll, 0u, (u64 *)nullptr) < 0 && place_after(stream, 0, 1) == 10);
    say("it goes", release(stream) == 0);
    void *library = LoadLibraryA("shlwapi.dll");
    say("by its number, and empty", GetProcAddress(library, (const char *)12) && (stream = SHCreateMemStream(nullptr, 0)) && place_after(stream, 0, 2) == 0 && release(stream) == 0 && !SHCreateMemStream(nullptr, 4));
}

static bool holds(void *picture, int format, const u32 *wanted)
{
    Bits bits = {};
    if (GdipBitmapLockBits(picture, nullptr, READ, format, &bits) || bits.width != 2 || bits.height != 2 || bits.stride != 8) return false;
    bool good = true;
    for (int i = 0; i < 4; ++i) good &= ((const u32 *)(bits.first + i / 2 * bits.stride))[i % 2] == wanted[i];
    return GdipBitmapUnlockBits(picture, &bits) == 0 && good;
}

static void pictures(const Codec *png, const Codec *jpeg, const Codec *bmp)
{
    void *stream = SHCreateMemStream(PNG, sizeof PNG), *picture = nullptr, *twin = nullptr, *back = nullptr;
    u32 width = 0, height = 0;
    int format = 0;
    say("a picture from a file", GdipCreateBitmapFromStream(stream, &picture) == 0 && picture && release(stream) == 0);
    say("its size", GdipGetImageWidth(picture, &width) == 0 && GdipGetImageHeight(picture, &height) == 0 && width == 2 && height == 2 && GdipGetImagePixelFormat(picture, &format) == 0 && format == ARGB);
    say("its colours, as the file has them", holds(picture, ARGB, SEEN));
    static const u32 MULTIPLIED[4] = {0xffff0000, 0x03000200, 0x80000080, 0}, SOLID[4] = {0xffff0000, 0xff0ac81e, 0xff0000ff, 0xff010203};
    say("multiplied, and without alpha", holds(picture, PARGB, MULTIPLIED) && holds(picture, RGB32, SOLID));

    static u32 mine[4] = {0xff112233, 0x44556677, 0x8899aabb, 0xffccddee};
    say("a copy", GdipCloneImage(picture, &twin) == 0 && twin && twin != picture);
    Bits bits = {2, 2, 8, ARGB, (u8 *)mine, 0}, second = {};
    say("written from the program's memory", GdipBitmapLockBits(twin, nullptr, WRITE | MINE_TOO, ARGB, &bits) == 0 && bits.first == (u8 *)mine && GdipBitmapLockBits(twin, nullptr, READ, ARGB, &second) == 8
        && GdipBitmapUnlockBits(twin, &bits) == 0 && holds(twin, ARGB, mine) && holds(picture, ARGB, SEEN));
    const Part corner = {1, 1, 1, 1}, outside = {1, 1, 2, 1};
    say("one corner with three bytes", GdipBitmapLockBits(twin, &corner, READ | WRITE, RGB24, &bits) == 0 && bits.width == 1 && bits.stride == 4 && bits.first[0] == 0xee && bits.first[2] == 0xcc);
    bits.first[0] = 1;
    static const u32 CHANGED[4] = {0xff112233, 0x44556677, 0x8899aabb, 0xffccdd01};
    say("and changed", GdipBitmapUnlockBits(twin, &bits) == 0 && holds(twin, ARGB, CHANGED) && GdipBitmapUnlockBits(twin, &bits) == 8);
    say("not outside", GdipBitmapLockBits(twin, &outside, READ, ARGB, &bits) == 2);

    stream = SHCreateMemStream(nullptr, 0);
    say("into a file and back", GdipSaveImageToStream(twin, stream, &png->id, nullptr) == 0 && place_after(stream, 0, 1) > 60 && place_after(stream, 0, 0) == 0
        && GdipCreateBitmapFromStream(stream, &back) == 0 && holds(back, ARGB, CHANGED));
    GdipDisposeImage(back), release(stream);

    static u8 plain[2][8] = {{0, 0, 200, 0, 0, 200}, {0, 0, 200, 0, 0, 200}}; // 24 bits, red
    static const u32 RED[4] = {0xffc80000, 0xffc80000, 0xffc80000, 0xffc80000};
    void *red = nullptr;
    say("a picture over the program's memory", GdipCreateBitmapFromScan0(2, 2, 8, RGB24, plain, &red) == 0 && holds(red, ARGB, RED));
    stream = SHCreateMemStream(nullptr, 0);
    say("into a .bmp", GdipSaveImageToStream(red, stream, &bmp->id, nullptr) == 0 && place_after(stream, 0, 0) == 0 && GdipCreateBitmapFromStream(stream, &back) == 0 && holds(back, ARGB, RED));
    GdipDisposeImage(back), release(stream);
    static const u32 quality = 90;
    const Parameters how = {1, {0x1d5be4b5, 0xfa4a, 0x452d, {0x9c, 0xdd, 0x5d, 0xb3, 0x51, 0x05, 0xe7, 0xeb}}, 1, 4, &quality};
    stream = SHCreateMemStream(nullptr, 0);
    const bool saved = GdipSaveImageToStream(red, stream, &jpeg->id, &how) == 0 && place_after(stream, 0, 0) == 0 && GdipCreateBitmapFromStream(stream, &back) == 0;
    say("into a .jpg", saved && GdipBitmapLockBits(back, nullptr, READ, RGB24, &bits) == 0 && bits.first[2] > 190 && bits.first[2] < 210 && bits.first[0] < 10);
    GdipBitmapUnlockBits(back, &bits), GdipDisposeImage(back), release(stream);
    stream = SHCreateMemStream((const u8 *)"no picture", 10), back = nullptr;
    say("no picture in it", GdipCreateBitmapFromStream(stream, &back) != 0 && !back && GdipSaveImageToStream(red, stream, &MINE, nullptr) == 13 && release(stream) == 0);
    say("all of them go", GdipDisposeImage(red) == 0 && GdipDisposeImage(twin) == 0 && GdipDisposeImage(picture) == 0);
}

extern "C" void start()
{
    streams();
    u64 token = 0;
    void *none = &token;
    say("not before it is started", GdipCreateBitmapFromScan0(2, 2, 0, ARGB, nullptr, &none) == 18 && !none);
    const Input input = {1, nullptr, 0, 0}, later = {9, nullptr, 0, 0};
    say("GDI+ starts", GdiplusStartup(&token, &later, nullptr) == 17 && GdiplusStartup(&token, &input, nullptr) == 0 && token);
    static Codec all[8];
    u32 count = 0, bytes = 0;
    say("the kinds of files", GdipGetImageEncodersSize(&count, &bytes) == 0 && count >= 3 && count <= 8 && bytes >= count * sizeof *all && GdipGetImageEncoders(count, bytes, all) == 0);
    const Codec *png = nullptr, *jpeg = nullptr, *bmp = nullptr;
    for (u32 i = 0; i < count && i < 8; ++i) {
        if (same_text(all[i].type, L"image/png")) png = &all[i];
        if (same_text(all[i].type, L"image/jpeg")) jpeg = &all[i];
        if (same_text(all[i].type, L"image/bmp")) bmp = &all[i];
    }
    say("among them the three that everyone wants", png && jpeg && bmp && png->id.a == 0x557cf406);
    if (png && jpeg && bmp) pictures(png, jpeg, bmp);
    GdiplusShutdown(token);
    ExitProcess(failures);
}
