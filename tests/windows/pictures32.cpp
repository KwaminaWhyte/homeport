// GDI+ in a 32-bit program: pictures out of files and memory, their pixels, GDI's bitmaps, and drawing with alpha. pictures.cpp of the
// 64-bit tests goes further into the kinds of pixels.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct Input { u32 version; void *told; int no_thread, no_codecs; };
struct Bits { u32 width, height; int stride, format; u8 *first; u32 more; };
struct Part { int x, y, width, height; };
struct Codec { Guid id, format; const wchar_t *name, *library, *description, *extensions, *type; u32 flags, version, signatures, length; const u8 *pattern, *mask; };
static_assert(sizeof(Input) == 16 && sizeof(Bits) == 24 && sizeof(Codec) == 76, "as on 32-bit Windows");
API u32 __stdcall GdiplusStartup(u32 *, const Input *, void *);
API void __stdcall GdiplusShutdown(u32);
API void *__stdcall GdipAlloc(u32);
API void __stdcall GdipFree(void *);
API u32 __stdcall GdipCreateBitmapFromStream(void *, void **);
API u32 __stdcall GdipCreateBitmapFromFile(const wchar_t *, void **);
API u32 __stdcall GdipLoadImageFromFile(const wchar_t *, void **);
API u32 __stdcall GdipSaveImageToStream(void *, void *, const Guid *, const void *);
API u32 __stdcall GdipSaveImageToFile(void *, const wchar_t *, const Guid *, const void *);
API u32 __stdcall GdipCreateBitmapFromScan0(int, int, int, int, void *, void **);
API u32 __stdcall GdipCreateBitmapFromHBITMAP(HANDLE, HANDLE, void **);
API u32 __stdcall GdipCreateHBITMAPFromBitmap(void *, HANDLE *, u32);
API u32 __stdcall GdipCloneImage(void *, void **);
API u32 __stdcall GdipDisposeImage(void *);
API u32 __stdcall GdipGetImageWidth(void *, u32 *);
API u32 __stdcall GdipGetImageHeight(void *, u32 *);
API u32 __stdcall GdipGetImagePixelFormat(void *, int *);
API u32 __stdcall GdipBitmapLockBits(void *, const Part *, u32, int, Bits *);
API u32 __stdcall GdipBitmapUnlockBits(void *, Bits *);
API u32 __stdcall GdipGetImageEncodersSize(u32 *, u32 *);
API u32 __stdcall GdipGetImageEncoders(u32, u32, Codec *);
API u32 __stdcall GdipCreateFromHDC(HANDLE, void **);
API u32 __stdcall GdipDeleteGraphics(void *);
API u32 __stdcall GdipDrawImageI(void *, void *, int, int);
API u32 __stdcall GdipDrawImageRectI(void *, void *, int, int, int, int);
API u32 __stdcall GdipGetImageGraphicsContext(void *, void **);
API u32 __stdcall GdipSetInterpolationMode(void *, int);
API u32 __stdcall GdipGetImagePaletteSize(void *, int *);
API u32 __stdcall GdipGetImagePalette(void *, u32 *, int);
API long __stdcall CreateStreamOnHGlobal(HANDLE, int, void **);
API HANDLE __stdcall CreateCompatibleDC(HANDLE);
API HANDLE __stdcall SelectObject(HANDLE, HANDLE);
API u32 __stdcall SetPixel(HANDLE, int, int, u32);
API u32 __stdcall GetPixel(HANDLE, int, int);
API int __stdcall DeleteFileW(const wchar_t *);
API u32 __stdcall GetTempPathW(u32, wchar_t *);
API int __stdcall SetCurrentDirectoryW(const wchar_t *);
enum : int { RGB24 = 0x21808, ARGB = 0x26200a };
enum : u32 { READ = 1, WRITE = 2, MINE_TOO = 4 };
static u32 mine[4] = {0xffff0000, 0x030ac81e, 0x800000ff, 0x00010203};

static bool holds(void *picture, const u32 *wanted)
{
    Bits bits = {};
    if (GdipBitmapLockBits(picture, nullptr, READ, ARGB, &bits) || bits.width != 2 || bits.height != 2 || bits.stride != 8) return false;
    bool good = true;
    for (int i = 0; i < 4; ++i) good &= ((const u32 *)(bits.first + i / 2 * bits.stride))[i % 2] == wanted[i];
    return !GdipBitmapUnlockBits(picture, &bits) && good;
}
static void back_to_start(void *stream) { (*(long(__stdcall ***)(void *, long long, u32, void *))stream)[5](stream, 0, 0, nullptr); }

extern "C" void start()
{
    u32 token = 0, count = 0, bytes = 0, width = 0, height = 0;
    void *picture = &token, *twin = nullptr, *back = nullptr, *stream = nullptr, *graphics = nullptr;
    say("not before it is started", GdipCreateBitmapFromScan0(2, 2, 0, ARGB, nullptr, &picture) == 18 && !picture);
    const Input input = {1, nullptr, 0, 0};
    say("GDI+ starts", !GdiplusStartup(&token, &input, nullptr) && token);
    static Codec all[24]; // with room for the texts behind the list
    say("the kinds of files", !GdipGetImageEncodersSize(&count, &bytes) && count == 5 && bytes > count * sizeof *all && bytes <= sizeof all && !GdipGetImageEncoders(count, bytes, all));
    const Codec *png = nullptr;
    for (u32 i = 0; i < count; ++i) if (all[i].type && all[i].type[6] == 'p') png = &all[i];
    say("one for .png", png && png->id.a == 0x557cf406 && png->extensions[2] == 'P');

    say("a picture over the program's memory", !GdipCreateBitmapFromScan0(2, 2, 8, ARGB, mine, &picture) && holds(picture, mine));
    mine[3] = 0xff445566;
    int format = 0;
    say("which it follows", holds(picture, mine) && !GdipGetImageWidth(picture, &width) && !GdipGetImageHeight(picture, &height) && width == 2 && height == 2 && !GdipGetImagePixelFormat(picture, &format) && format == ARGB);
    Bits bits = {};
    const Part corner = {1, 1, 1, 1};
    say("a copy, and one corner with three bytes", !GdipCloneImage(picture, &twin) && !GdipBitmapLockBits(twin, &corner, READ | WRITE, RGB24, &bits) && bits.first[0] == 0x66 && bits.first[2] == 0x44);
    bits.first[0] = 1;
    static const u32 CHANGED[4] = {0xffff0000, 0x030ac81e, 0x800000ff, 0xff445501};
    say("changed, and not in the other", !GdipBitmapUnlockBits(twin, &bits) && holds(twin, CHANGED) && holds(picture, mine));

    say("into a stream and back", !CreateStreamOnHGlobal(nullptr, 1, &stream) && !GdipSaveImageToStream(twin, stream, &png->id, nullptr) && (back_to_start(stream), !GdipCreateBitmapFromStream(stream, &back)) && holds(back, CHANGED) && !GdipDisposeImage(back));
    wchar_t folder[260];
    GetTempPathW(260, folder), SetCurrentDirectoryW(folder);
    say("into a file and back", !GdipSaveImageToFile(twin, L"pictures32.png", &png->id, nullptr) && !GdipCreateBitmapFromFile(L"pictures32.png", &back) && holds(back, CHANGED) && !GdipDisposeImage(back));
    say("no such file", DeleteFileW(L"pictures32.png") && GdipLoadImageFromFile(L"pictures32.png", &back) == 10 && !back);

    // Drawn with alpha: half of blue over white, and nothing where it is clear.
    HANDLE bitmap = nullptr, dc = CreateCompatibleDC(nullptr);
    void *white = nullptr;
    GdipCreateBitmapFromScan0(8, 8, 0, ARGB, nullptr, &white);
    say("a bitmap of GDI", !GdipCreateHBITMAPFromBitmap(white, &bitmap, 0xffffffff) && bitmap && SelectObject(dc, bitmap) && GetPixel(dc, 7, 7) == 0xffffff);
    say("drawn into it", !GdipCreateFromHDC(dc, &graphics) && !GdipDrawImageI(graphics, twin, 1, 1) && GetPixel(dc, 1, 1) == 0x0000ff && GetPixel(dc, 1, 2) == 0xff7f7f && GetPixel(dc, 0, 0) == 0xffffff);
    say("larger", !GdipDrawImageRectI(graphics, twin, 4, 4, 4, 4) && GetPixel(dc, 4, 4) == 0x0000ff && GetPixel(dc, 7, 7) == 0x015544 && !GdipDeleteGraphics(graphics));
    SetPixel(dc, 0, 0, 0x332211);
    Bits seen = {};
    say("and back into a picture", !GdipCreateBitmapFromHBITMAP(bitmap, nullptr, &back) && !GdipBitmapLockBits(back, nullptr, READ, ARGB, &seen) && *(u32 *)seen.first == 0xff112233 && !GdipDisposeImage(back));
    // A small picture made larger in another one, as MFC makes the pictures of its bars.
    void *large = nullptr;
    int length = 0;
    u32 palette[3] = {7, 7, 7};
    say("another picture to draw in", !GdipCreateBitmapFromScan0(4, 4, 0, ARGB, nullptr, &large) && !GdipGetImageGraphicsContext(large, &graphics) && !GdipSetInterpolationMode(graphics, 5) && GdipSetInterpolationMode(graphics, 99) == 2);
    say("the nearest pixels", !GdipDrawImageRectI(graphics, twin, 0, 0, 4, 4) && !GdipBitmapLockBits(large, nullptr, READ, ARGB, &seen) && ((u32 *)seen.first)[0] == 0xffff0000 && ((u32 *)seen.first)[5] == 0xffff0000 &&
        ((u32 *)seen.first)[8] == 0x800000ff && ((u32 *)seen.first)[15] == 0xff445501 && !GdipBitmapUnlockBits(large, &seen));
    say("and mixed ones", !GdipSetInterpolationMode(graphics, 7) && !GdipDrawImageRectI(graphics, white, 0, 0, 4, 4) && !GdipDrawImageRectI(graphics, twin, 0, 0, 4, 4) && !GdipBitmapLockBits(large, nullptr, READ, ARGB, &seen) &&
        ((u32 *)seen.first)[0] == 0xffff0000 && ((u32 *)seen.first)[15] == 0xff445501 && ((u32 *)seen.first)[5] != 0xffff0000 && !GdipBitmapUnlockBits(large, &seen) && !GdipDeleteGraphics(graphics) && !GdipDisposeImage(large));
    say("no palette", !GdipGetImagePaletteSize(twin, &length) && length == 12 && !GdipGetImagePalette(twin, palette, length) && !palette[1]);
    void *memory = GdipAlloc(40);
    say("memory of its own", memory && ((u8 *)memory)[39] == ((u8 *)memory)[39]);
    GdipFree(memory);
    say("all of them go", !GdipDisposeImage(white) && !GdipDisposeImage(twin) && !GdipDisposeImage(picture));
    GdiplusShutdown(token);
    ExitProcess(failures);
}
