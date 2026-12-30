// The Windows Imaging Component for 32-bit programs: the methods of kit/src/gdiplus/wic.cpp, in the order Windows has them.
#include "com_guest.h"

#include <wincodec.h>

#include <algorithm>
#include <atomic>

void kit_wic_option(IPropertyBag2 *options, const WCHAR *name, double value); // kit/src/gdiplus/wic_write.cpp
HRESULT kit_wic_refuse(const char *what, void **out);

COM_INTERFACE(IWICBitmapSource)
COM_INTERFACE(IWICBitmapFrameDecode)
COM_INTERFACE(IWICBitmapDecoder)
COM_INTERFACE(IWICFormatConverter)
COM_INTERFACE(IWICBitmapScaler)
COM_INTERFACE(IWICStream)
COM_INTERFACE(IWICBitmapEncoder)
COM_INTERFACE(IWICBitmapFrameEncode)
COM_INTERFACE(IPropertyBag2)
SAME_LAYOUT(WICRect, 16);

namespace {

template <class T> T *self(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
void done(Cpu *c, HRESULT result, size_t arguments) { finish(c, static_cast<uint32_t>(result), 1 + arguments); }
double number_at(const Cpu *c, size_t i)
{
    const uint64_t bits = argument(c, i) | static_cast<uint64_t>(argument(c, i + 1)) << 32;
    double number;
    std::memcpy(&number, &bits, sizeof number);
    return number;
}
uint64_t long_at(const Cpu *c, size_t i) { return argument(c, i) | static_cast<uint64_t>(argument(c, i + 1)) << 32; }

// A stream that is not of WIC: one of the program's own, or one in memory from CreateStreamOnHGlobal. Its methods are called in the program.
class ProgramStream final : public IStream {
  public:
    explicit ProgramStream(uint32_t object) : object_(object) { com_guest_call(object_, 1, nullptr, 0); }
    ProgramStream(const ProgramStream &) = delete;
    ProgramStream &operator=(const ProgramStream &) = delete;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override { return out ? *out = nullptr, E_NOINTERFACE : E_POINTER; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE Read(void *data, ULONG bytes, ULONG *read) override
    {
        const Place place(bytes);
        if (!place.at) return E_OUTOFMEMORY;
        const uint32_t arguments[] = {place.at + 8, bytes, place.at};
        const HRESULT result = call(3, arguments, 3);
        const ULONG got = std::min(static_cast<ULONG>(M32(place.at)), bytes);
        if (SUCCEEDED(result)) std::memcpy(data, &M8(place.at + 8), got);
        if (read) *read = SUCCEEDED(result) ? got : 0;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Write(const void *data, ULONG bytes, ULONG *written) override
    {
        const Place place(bytes);
        if (!place.at) return E_OUTOFMEMORY;
        std::memcpy(&M8(place.at + 8), data, bytes);
        const uint32_t arguments[] = {place.at + 8, bytes, place.at};
        const HRESULT result = call(4, arguments, 3);
        if (written) *written = M32(place.at);
        return result;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *position) override
    {
        const Place place(0);
        if (!place.at) return E_OUTOFMEMORY;
        const uint32_t arguments[] = {static_cast<uint32_t>(move.QuadPart), static_cast<uint32_t>(move.QuadPart >> 32), static_cast<uint32_t>(origin), place.at};
        const HRESULT result = call(5, arguments, 4);
        if (position) position->QuadPart = M64(place.at);
        return result;
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER size) override
    {
        const uint32_t arguments[] = {static_cast<uint32_t>(size.QuadPart), static_cast<uint32_t>(size.QuadPart >> 32)};
        return call(6, arguments, 2);
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD flags) override
    {
        const uint32_t arguments[] = {static_cast<uint32_t>(flags)};
        return call(8, arguments, 1);
    }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG *, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Clone(IStream **) override { return E_NOTIMPL; }

  private:
    struct Place { // eight bytes for the answer, then those that are read or written
        explicit Place(uint32_t bytes) : at(guest_alloc(bytes + 8)) { if (at) M64(at) = 0; }
        Place(const Place &) = delete;
        Place &operator=(const Place &) = delete;
        ~Place() { if (at) guest_free(at); }
        uint32_t at;
    };
    ~ProgramStream() { com_guest_call(object_, 2, nullptr, 0); }
    HRESULT call(uint32_t slot, const uint32_t *arguments, int count) const
    {
        uint32_t result = 0;
        return com_guest_call(object_, slot, arguments, count, &result) ? static_cast<HRESULT>(static_cast<int32_t>(result)) : E_FAIL;
    }
    uint32_t object_;
    std::atomic<ULONG> references_{1};
};

class StreamOf { // the stream at an address of the program, for one call
  public:
    explicit StreamOf(uint32_t address)
    {
        if (!address) return;
        const char *type = com_type(address);
        if (type && !std::strcmp(type, "IWICStream")) stream_ = static_cast<IWICStream *>(com_object(address)), stream_->AddRef();
        else if (com_guest_is_object(address)) stream_ = new ProgramStream(address);
    }
    StreamOf(const StreamOf &) = delete;
    StreamOf &operator=(const StreamOf &) = delete;
    ~StreamOf() { if (stream_) stream_->Release(); }
    IStream *get() const { return stream_; }

  private:
    IStream *stream_ = nullptr;
};

template <size_t Arguments, bool Out = true> void refused(Cpu *c) // the last says where an object would go
{
    if (Out && argument(c, Arguments)) M32(argument(c, Arguments)) = 0;
    done(c, kit_wic_refuse("this method, asked for by a 32-bit program", nullptr), Arguments);
}
template <size_t Arguments, uint32_t Result = 0> void answered(Cpu *c) { finish(c, Result, 1 + Arguments); }

void factory_from_stream(Cpu *c)
{
    IWICBitmapDecoder *decoder = nullptr;
    const uint32_t out = argument(c, 4);
    const HRESULT result = self<IWICImagingFactory>(c)->CreateDecoderFromStream(StreamOf(argument(c, 1)).get(), nullptr, static_cast<WICDecodeOptions>(argument(c, 3)), out ? &decoder : nullptr);
    if (out) M32(out) = decoder ? com_number(decoder, "IWICBitmapDecoder") : 0;
    done(c, result, 4);
}
template <class T> void coder_initialize(Cpu *c)
{
    using How = std::conditional_t<std::is_same_v<T, IWICBitmapDecoder>, WICDecodeOptions, WICBitmapEncoderCacheOption>;
    done(c, self<T>(c)->Initialize(StreamOf(argument(c, 1)).get(), static_cast<How>(argument(c, 2))), 2);
}
template <class T> void no_colours(Cpu *c)
{
    done(c, self<T>(c)->GetColorContexts(argument(c, 1), nullptr, pointer<UINT>(argument(c, 3))), 3);
}
void converter_initialize(Cpu *c)
{
    const uint32_t format = argument(c, 2);
    done(c, format ? self<IWICFormatConverter>(c)->Initialize(static_cast<IWICBitmapSource *>(com_object(argument(c, 1))), *pointer<GUID>(format), WICBitmapDitherTypeNone, nullptr, number_at(c, 5),
                                                             WICBitmapPaletteTypeCustom) : E_INVALIDARG, 7);
}
void frame_resolution(Cpu *c) { done(c, self<IWICBitmapFrameEncode>(c)->SetResolution(number_at(c, 1), number_at(c, 3)), 4); }

void stream_from_stream(Cpu *c) { done(c, self<IWICStream>(c)->InitializeFromIStream(StreamOf(argument(c, 1)).get()), 1); }
void stream_seek(Cpu *c)
{
    LARGE_INTEGER move;
    move.QuadPart = static_cast<LONGLONG>(long_at(c, 1));
    ULARGE_INTEGER position = {};
    const HRESULT result = self<IWICStream>(c)->Seek(move, argument(c, 3), &position);
    if (argument(c, 4) && SUCCEEDED(result)) M64(argument(c, 4)) = position.QuadPart;
    done(c, result, 4);
}
void stream_set_size(Cpu *c)
{
    ULARGE_INTEGER size;
    size.QuadPart = long_at(c, 1);
    done(c, self<IWICStream>(c)->SetSize(size), 2);
}
void stream_copy_to(Cpu *c)
{
    ULARGE_INTEGER bytes, read = {}, written = {};
    bytes.QuadPart = long_at(c, 2);
    const HRESULT result = self<IWICStream>(c)->CopyTo(StreamOf(argument(c, 1)).get(), bytes, &read, &written);
    if (argument(c, 4)) M64(argument(c, 4)) = read.QuadPart;
    if (argument(c, 5)) M64(argument(c, 5)) = written.QuadPart;
    done(c, result, 5);
}
void stream_stat(Cpu *c)
{
    enum : uint32_t { SIZE_ = 72 };
    STATSTG stat = {};
    const uint32_t out = argument(c, 1);
    const HRESULT result = self<IWICStream>(c)->Stat(out ? &stat : nullptr, argument(c, 2));
    if (out) std::memset(&M8(out), 0, SIZE_), M32(out + 4) = stat.type, M64(out + 8) = stat.cbSize.QuadPart;
    done(c, result, 2);
}

void options_write(Cpu *c) // PROPBAG2 has 32 bytes here, and its name at 12; VARIANT has 16
{
    const uint32_t names = argument(c, 2), values = argument(c, 3);
    if (!names || !values) return done(c, E_POINTER, 3);
    for (uint32_t i = 0; i < argument(c, 1); ++i) {
        const uint32_t name = M32(names + i * 32 + 12), value = values + i * 16;
        double number = -1;
        if (M16(value) == 4) {
            float small;
            std::memcpy(&small, &M8(value + 8), sizeof small);
            number = small;
        } else if (M16(value) == 5) {
            std::memcpy(&number, &M8(value + 8), sizeof number);
        }
        kit_wic_option(self<IPropertyBag2>(c), pointer<WCHAR>(name), number);
    }
    done(c, S_OK, 3);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define SOURCE(I) \
    UNKNOWN(I), {#I "::GetSize", automatic_method<IWICBitmapSource, &IWICBitmapSource::GetSize>}, {#I "::GetPixelFormat", automatic_method<IWICBitmapSource, &IWICBitmapSource::GetPixelFormat>}, \
    {#I "::GetResolution", automatic_method<IWICBitmapSource, &IWICBitmapSource::GetResolution>}, {#I "::CopyPalette", answered<1, 0x88982f45u>}, \
    {#I "::CopyPixels", automatic_method<IWICBitmapSource, &IWICBitmapSource::CopyPixels>}
#define REFUSED(I, name, arguments) {#I "::" #name, refused<arguments>}
#define FACTORY(name, arguments) REFUSED(IWICImagingFactory, name, arguments)

BRIDGE_TABLE(guest_bridge_wic) {
    UNKNOWN(IWICImagingFactory),
    METHOD(IWICImagingFactory, CreateDecoderFromFilename), {"IWICImagingFactory::CreateDecoderFromStream", factory_from_stream}, FACTORY(CreateDecoderFromFileHandle, 4), FACTORY(CreateComponentInfo, 2),
    METHOD(IWICImagingFactory, CreateDecoder), METHOD(IWICImagingFactory, CreateEncoder), FACTORY(CreatePalette, 1), METHOD(IWICImagingFactory, CreateFormatConverter),
    METHOD(IWICImagingFactory, CreateBitmapScaler), FACTORY(CreateBitmapClipper, 1), FACTORY(CreateBitmapFlipRotator, 1), METHOD(IWICImagingFactory, CreateStream),
    FACTORY(CreateColorContext, 1), FACTORY(CreateColorTransformer, 1), FACTORY(CreateBitmap, 5), FACTORY(CreateBitmapFromSource, 3), FACTORY(CreateBitmapFromSourceRect, 6),
    FACTORY(CreateBitmapFromMemory, 7), FACTORY(CreateBitmapFromHBITMAP, 4), FACTORY(CreateBitmapFromHICON, 2), FACTORY(CreateComponentEnumerator, 3),
    FACTORY(CreateFastMetadataEncoderFromDecoder, 2), FACTORY(CreateFastMetadataEncoderFromFrameDecode, 2), FACTORY(CreateQueryWriter, 3), FACTORY(CreateQueryWriterFromReader, 3),
    SOURCE(IWICBitmapSource),
    SOURCE(IWICBitmapFrameDecode), REFUSED(IWICBitmapFrameDecode, GetMetadataQueryReader, 1), {"IWICBitmapFrameDecode::GetColorContexts", no_colours<IWICBitmapFrameDecode>}, METHOD(IWICBitmapFrameDecode, GetThumbnail),
    SOURCE(IWICFormatConverter), {"IWICFormatConverter::Initialize", converter_initialize}, METHOD(IWICFormatConverter, CanConvert),
    SOURCE(IWICBitmapScaler), METHOD(IWICBitmapScaler, Initialize),
    UNKNOWN(IWICStream), {"IWICStream::Read", automatic_method<IWICStream, &IWICStream::Read, 1>}, {"IWICStream::Write", automatic_method<IWICStream, &IWICStream::Write>}, {"IWICStream::Seek", stream_seek},
    {"IWICStream::SetSize", stream_set_size}, {"IWICStream::CopyTo", stream_copy_to}, METHOD(IWICStream, Commit), METHOD(IWICStream, Revert), {"IWICStream::LockRegion", answered<5, 0x80004001u>},
    {"IWICStream::UnlockRegion", answered<5, 0x80004001u>}, {"IWICStream::Stat", stream_stat}, REFUSED(IWICStream, Clone, 1),
    {"IWICStream::InitializeFromIStream", stream_from_stream}, METHOD(IWICStream, InitializeFromFilename), METHOD(IWICStream, InitializeFromMemory), {"IWICStream::InitializeFromIStreamRegion", refused<5, false>},
    UNKNOWN(IWICBitmapDecoder), REFUSED(IWICBitmapDecoder, QueryCapability, 2), {"IWICBitmapDecoder::Initialize", coder_initialize<IWICBitmapDecoder>}, METHOD(IWICBitmapDecoder, GetContainerFormat),
    REFUSED(IWICBitmapDecoder, GetDecoderInfo, 1), {"IWICBitmapDecoder::CopyPalette", answered<1, 0x88982f45u>}, REFUSED(IWICBitmapDecoder, GetMetadataQueryReader, 1), METHOD(IWICBitmapDecoder, GetPreview),
    {"IWICBitmapDecoder::GetColorContexts", no_colours<IWICBitmapDecoder>}, METHOD(IWICBitmapDecoder, GetThumbnail), METHOD(IWICBitmapDecoder, GetFrameCount), METHOD(IWICBitmapDecoder, GetFrame),
    UNKNOWN(IPropertyBag2), {"IPropertyBag2::Read", refused<5, false>}, {"IPropertyBag2::Write", options_write}, METHOD(IPropertyBag2, CountProperties), REFUSED(IPropertyBag2, GetPropertyInfo, 4),
    {"IPropertyBag2::LoadObject", refused<4, false>},
    UNKNOWN(IWICBitmapFrameEncode), {"IWICBitmapFrameEncode::Initialize", answered<1>}, METHOD(IWICBitmapFrameEncode, SetSize), {"IWICBitmapFrameEncode::SetResolution", frame_resolution},
    METHOD(IWICBitmapFrameEncode, SetPixelFormat), {"IWICBitmapFrameEncode::SetColorContexts", answered<2>}, {"IWICBitmapFrameEncode::SetPalette", answered<1>}, METHOD(IWICBitmapFrameEncode, SetThumbnail),
    METHOD(IWICBitmapFrameEncode, WritePixels), METHOD(IWICBitmapFrameEncode, WriteSource), METHOD(IWICBitmapFrameEncode, Commit), REFUSED(IWICBitmapFrameEncode, GetMetadataQueryWriter, 1),
    UNKNOWN(IWICBitmapEncoder), {"IWICBitmapEncoder::Initialize", coder_initialize<IWICBitmapEncoder>}, METHOD(IWICBitmapEncoder, GetContainerFormat), REFUSED(IWICBitmapEncoder, GetEncoderInfo, 1),
    {"IWICBitmapEncoder::SetColorContexts", answered<2>}, {"IWICBitmapEncoder::SetPalette", answered<1>}, METHOD(IWICBitmapEncoder, SetThumbnail), METHOD(IWICBitmapEncoder, SetPreview),
    METHOD(IWICBitmapEncoder, CreateNewFrame), METHOD(IWICBitmapEncoder, Commit), REFUSED(IWICBitmapEncoder, GetMetadataQueryWriter, 1),
    {nullptr, nullptr}};
