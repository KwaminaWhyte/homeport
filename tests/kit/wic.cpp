/* The Windows Imaging Component: a picture is written to a file, read back, and changed to other layouts and sizes. */
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <cstdio>
#include <cstring>
#include <vector>

static int failures;
#define CHECK(x) do { if (!(x)) printf("line %d: %s\n", __LINE__, #x), ++failures; } while (0)

enum { WIDTH = 6, HEIGHT = 4 };
static BYTE colour(int x, int y, int c) { return BYTE(c == 3 ? (x < 3 ? 255 : 128) : x * 30 + y * 7 + c * 60); }

static void write_picture(IWICImagingFactory *factory, IStream *stream, REFGUID kind)
{
    IWICBitmapEncoder *encoder = nullptr;
    IWICBitmapFrameEncode *frame = nullptr;
    IPropertyBag2 *options = nullptr;
    CHECK(factory->CreateEncoder(kind, nullptr, &encoder) == S_OK && encoder);
    CHECK(encoder->Commit() == WINCODEC_ERR_WRONGSTATE);
    CHECK(encoder->Initialize(stream, WICBitmapEncoderNoCache) == S_OK);
    CHECK(encoder->CreateNewFrame(&frame, &options) == S_OK && frame && options);
    CHECK(frame->Initialize(options) == S_OK);
    CHECK(frame->SetSize(WIDTH, HEIGHT) == S_OK);
    GUID format = GUID_WICPixelFormat32bppBGRA;
    CHECK(frame->SetPixelFormat(&format) == S_OK);
    const bool alpha = format == GUID_WICPixelFormat32bppBGRA;
    CHECK(alpha == (kind == GUID_ContainerFormatPng));
    const int step = alpha ? 4 : 3;
    BYTE pixels[WIDTH * HEIGHT * 4];
    for (int y = 0; y < HEIGHT; ++y) for (int x = 0; x < WIDTH; ++x) for (int c = 0; c < step; ++c) pixels[(y * WIDTH + x) * step + c] = colour(x, y, c);
    CHECK(frame->Commit() == WINCODEC_ERR_WRONGSTATE); /* no lines yet */
    CHECK(frame->WritePixels(1, WIDTH * step, WIDTH * step - 1, pixels) == WINCODEC_ERR_INSUFFICIENTBUFFER);
    CHECK(frame->WritePixels(1, WIDTH * step, WIDTH * step, pixels) == S_OK);
    CHECK(frame->WritePixels(HEIGHT, WIDTH * step, sizeof pixels, pixels) == E_INVALIDARG); /* more than are left */
    CHECK(frame->WritePixels(HEIGHT - 1, WIDTH * step, WIDTH * step * (HEIGHT - 1), pixels + WIDTH * step) == S_OK);
    CHECK(frame->Commit() == S_OK && encoder->Commit() == S_OK);
    options->Release(), frame->Release(), encoder->Release();
}

static void read_picture(IWICImagingFactory *factory, IWICBitmapDecoder *decoder)
{
    UINT count = 0, width = 0, height = 0;
    GUID format = {};
    IWICBitmapFrameDecode *frame = nullptr, *none = nullptr;
    CHECK(decoder->GetFrameCount(&count) == S_OK && count == 1);
    CHECK(decoder->GetContainerFormat(&format) == S_OK && format == GUID_ContainerFormatPng);
    CHECK(decoder->GetFrame(1, &none) == WINCODEC_ERR_FRAMEMISSING && !none);
    CHECK(decoder->GetFrame(0, &frame) == S_OK && frame);
    CHECK(frame->GetSize(&width, &height) == S_OK && width == WIDTH && height == HEIGHT);
    CHECK(frame->GetPixelFormat(&format) == S_OK && format == GUID_WICPixelFormat32bppBGRA);

    BYTE all[WIDTH * HEIGHT * 4] = {};
    CHECK(frame->CopyPixels(nullptr, WIDTH * 4 - 1, sizeof all, all) == E_INVALIDARG);
    CHECK(frame->CopyPixels(nullptr, WIDTH * 4, sizeof all - 1, all) == WINCODEC_ERR_INSUFFICIENTBUFFER);
    CHECK(frame->CopyPixels(nullptr, WIDTH * 4, sizeof all, all) == S_OK);
    bool same = true;
    for (int y = 0; y < HEIGHT; ++y) for (int x = 0; x < WIDTH; ++x) for (int c = 0; c < 4; ++c) same = same && all[(y * WIDTH + x) * 4 + c] == colour(x, y, c);
    CHECK(same);

    /* A part of it, in another layout, with room at the end of each line that stays as it is. */
    IWICFormatConverter *converter = nullptr;
    BOOL can = FALSE;
    CHECK(factory->CreateFormatConverter(&converter) == S_OK && converter);
    CHECK(converter->CanConvert(GUID_WICPixelFormat32bppBGRA, GUID_WICPixelFormat24bppRGB, &can) == S_OK && can);
    CHECK(converter->GetSize(&width, &height) == WINCODEC_ERR_NOTINITIALIZED);
    CHECK(converter->Initialize(frame, GUID_WICPixelFormat24bppRGB, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom) == S_OK);
    CHECK(converter->Initialize(frame, GUID_WICPixelFormat24bppRGB, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom) == WINCODEC_ERR_WRONGSTATE);
    BYTE part[2][8];
    memset(part, 0xee, sizeof part);
    const WICRect where = {1, 2, 2, 2}, outside = {5, 0, 2, 1};
    CHECK(converter->CopyPixels(&outside, 8, sizeof part, part[0]) == E_INVALIDARG);
    CHECK(converter->CopyPixels(&where, 8, sizeof part, part[0]) == S_OK);
    CHECK(part[0][0] == colour(1, 2, 2) && part[0][1] == colour(1, 2, 1) && part[0][2] == colour(1, 2, 0) && part[1][3] == colour(2, 3, 2));
    CHECK(part[0][6] == 0xee && part[1][7] == 0xee);
    converter->Release();

    CHECK(factory->CreateFormatConverter(&converter) == S_OK); /* colours multiplied by alpha */
    CHECK(converter->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom) == S_OK);
    CHECK(converter->CopyPixels(nullptr, WIDTH * 4, sizeof all, all) == S_OK);
    CHECK(all[0] == colour(0, 0, 0) && all[4 * 4 + 2] == (colour(4, 0, 2) * 128 + 127) / 255 && all[4 * 4 + 3] == 128);

    /* Half as large, over the converter: each place is the mean of four. */
    IWICBitmapScaler *scaler = nullptr;
    CHECK(factory->CreateBitmapScaler(&scaler) == S_OK && scaler);
    CHECK(scaler->Initialize(frame, WIDTH / 2, HEIGHT / 2, WICBitmapInterpolationModeFant) == S_OK);
    CHECK(scaler->GetSize(&width, &height) == S_OK && width == WIDTH / 2 && height == HEIGHT / 2);
    CHECK(scaler->CopyPixels(nullptr, WIDTH / 2 * 4, WIDTH / 2 * 4 * (HEIGHT / 2), all) == S_OK);
    const int mean = (colour(0, 0, 1) + colour(1, 0, 1) + colour(0, 1, 1) + colour(1, 1, 1)) / 4;
    CHECK(all[1] >= mean - 1 && all[1] <= mean + 1);
    scaler->Release(), converter->Release(), frame->Release();
}

int main()
{
    IWICImagingFactory *factory = nullptr;
    CHECK(CoInitialize(nullptr) == S_OK);
    CHECK(CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void **>(&factory)) == S_OK && factory);
    if (!factory) return 1;
    factory->Release();
    CHECK(CoCreateInstance(CLSID_WICImagingFactory1, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void **>(&factory)) == S_OK && factory);

    static const WCHAR prefix[] = {'w', 'i', 'c', 0};
    WCHAR folder[MAX_PATH], name[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, folder) && GetTempFileNameW(folder, prefix, 0, name));
    IWICStream *stream = nullptr;
    IWICBitmapDecoder *decoder = nullptr;
    CHECK(factory->CreateStream(&stream) == S_OK && stream);
    ULONG count = 0;
    CHECK(stream->Write("x", 1, &count) == WINCODEC_ERR_NOTINITIALIZED);
    CHECK(stream->InitializeFromFilename(name, GENERIC_WRITE) == S_OK);
    write_picture(factory, stream, GUID_ContainerFormatPng);
    stream->Release(); /* closes the file */

    CHECK(factory->CreateDecoderFromFilename(name, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder) == S_OK && decoder);
    if (decoder) read_picture(factory, decoder), decoder->Release();

    /* The same bytes from memory, through a stream; it does not grow. */
    std::vector<BYTE> bytes(100000);
    HANDLE file = CreateFileW(name, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD got = 0;
    CHECK(ReadFile(file, bytes.data(), DWORD(bytes.size()), &got, nullptr) && got > 50);
    CloseHandle(file);
    CHECK(factory->CreateStream(&stream) == S_OK && stream->InitializeFromMemory(bytes.data(), got) == S_OK);
    CHECK(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder) == S_OK && decoder);
    if (decoder) read_picture(factory, decoder), decoder->Release();
    CHECK(stream->Write("x", 1, &count) == HRESULT(0x80030070)); /* at its end */
    stream->Release();

    /* A JPEG has no alpha. */
    std::vector<BYTE> room(100000);
    CHECK(factory->CreateStream(&stream) == S_OK && stream->InitializeFromMemory(room.data(), DWORD(room.size())) == S_OK);
    write_picture(factory, stream, GUID_ContainerFormatJpeg);
    LARGE_INTEGER start = {};
    CHECK(room[0] == 0xff && room[1] == 0xd8 && stream->Seek(start, STREAM_SEEK_SET, nullptr) == S_OK);
    CHECK(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder) == S_OK && decoder);
    if (decoder) decoder->Release();
    stream->Release();

    memset(bytes.data(), 1, 100);
    CHECK(factory->CreateStream(&stream) == S_OK && stream->InitializeFromMemory(bytes.data(), 100) == S_OK);
    CHECK(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder) == WINCODEC_ERR_COMPONENTNOTFOUND && !decoder);
    stream->Release();
    DeleteFileW(name);
    CHECK(factory->CreateDecoderFromFilename(name, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder) == HRESULT(0x80070002) && !decoder);
    factory->Release();
    CoUninitialize();
    printf(failures ? "%d failures\n" : "ok\n", failures);
    return failures != 0;
}
