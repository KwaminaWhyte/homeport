/* The Windows Imaging Component: pictures read from files and memory, and changed to the layout and the size a program wants.
 * From Microsoft's documentation. The Mac reads the files (files.cpp). Only the first picture of a file is read, the palette of
 * one with 256 colours is already applied, and a resolution is always 96. */
#include "wic.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <string>

static const WicFormat FORMATS[] = {
    {&GUID_WICPixelFormat32bppBGRA, 4, 0, 1, 2, 3, false}, {&GUID_WICPixelFormat32bppPBGRA, 4, 0, 1, 2, 3, true},
    {&GUID_WICPixelFormat32bppBGR, 4, 0, 1, 2, -1, false}, {&GUID_WICPixelFormat24bppBGR, 3, 0, 1, 2, -1, false},
    {&GUID_WICPixelFormat24bppRGB, 3, 2, 1, 0, -1, false}, {&GUID_WICPixelFormat32bppRGBA, 4, 2, 1, 0, 3, false},
    {&GUID_WICPixelFormat32bppPRGBA, 4, 2, 1, 0, 3, true}, {&GUID_WICPixelFormat8bppGray, 1, 0, 0, 0, -1, false},
};

const WicFormat *kit_wic_format(REFGUID id)
{
    for (const WicFormat &format : FORMATS) if (*format.id == id) return &format;
    return nullptr;
}

void kit_wic_to_plain(const WicFormat &format, const BYTE *from, BYTE *to, size_t pixels)
{
    for (size_t i = 0; i < pixels; ++i, from += format.bytes, to += 4) {
        const unsigned alpha = format.alpha < 0 ? 255 : from[format.alpha];
        unsigned colours[] = {from[format.blue], from[format.green], from[format.red]};
        if (format.multiplied && alpha && alpha < 255) for (unsigned &colour : colours) colour = std::min(255u, (colour * 255 + alpha / 2) / alpha);
        for (int c = 0; c < 3; ++c) to[c] = BYTE(colours[c]);
        to[3] = BYTE(alpha);
    }
}

void kit_wic_from_plain(const WicFormat &format, const BYTE *from, BYTE *to, size_t pixels)
{
    for (size_t i = 0; i < pixels; ++i, from += 4, to += format.bytes) {
        if (format.bytes == 1) {
            to[0] = BYTE((from[0] * 114u + from[1] * 587u + from[2] * 299u + 500) / 1000);
            continue;
        }
        const unsigned alpha = from[3];
        BYTE colours[3];
        for (int c = 0; c < 3; ++c) colours[c] = format.multiplied ? BYTE((from[c] * alpha + 127) / 255) : from[c];
        if (format.bytes == 4) to[3] = format.alpha < 0 ? 255 : BYTE(alpha);
        to[format.blue] = colours[0], to[format.green] = colours[1], to[format.red] = colours[2];
    }
}

HRESULT kit_wic_refuse(const char *what, void **out)
{
    static std::mutex &mutex = *new std::mutex;
    static std::set<std::string> &said = *new std::set<std::string>;
    std::lock_guard<std::mutex> hold(mutex);
    if (said.insert(what).second) fprintf(stderr, "pictures (WIC): the kit does not have %s\n", what);
    if (out) *out = nullptr;
    return E_NOTIMPL;
}

bool kit_wic_read_all(IStream *stream, std::vector<BYTE> &bytes)
{
    enum : size_t { PART = 65536, LARGEST = 1u << 30 };
    for (;;) {
        const size_t had = bytes.size();
        if (had > LARGEST) return false;
        bytes.resize(had + PART);
        ULONG got = 0;
        const HRESULT result = stream->Read(bytes.data() + had, PART, &got);
        bytes.resize(had + std::min<size_t>(got, PART));
        if (FAILED(result)) return false;
        if (!got) return true;
    }
}

/* Where the part lies that is asked for, and whether there is place for it. */
static HRESULT check_copy(const WICRect *part, UINT width, UINT height, unsigned bytes, UINT stride, UINT size, const BYTE *out, WICRect &whole)
{
    whole = part ? *part : WICRect{0, 0, INT(width), INT(height)};
    if (!out || whole.X < 0 || whole.Y < 0 || whole.Width < 0 || whole.Height < 0) return E_INVALIDARG;
    if (uint64_t(whole.X) + uint64_t(whole.Width) > width || uint64_t(whole.Y) + uint64_t(whole.Height) > height) return E_INVALIDARG;
    const uint64_t row = uint64_t(whole.Width) * bytes;
    if (stride < row) return E_INVALIDARG;
    if (whole.Height && uint64_t(stride) * uint64_t(whole.Height - 1) + row > size) return WINCODEC_ERR_INSUFFICIENTBUFFER;
    return S_OK;
}

namespace {

class Frame final : public WicObject<IWICBitmapFrameDecode> {
  public:
    explicit Frame(std::shared_ptr<const FilePicture> picture)
        : WicObject({&IID_IWICBitmapFrameDecode, &IID_IWICBitmapSource}), picture_(std::move(picture)), format_(*kit_wic_format(picture_->clear ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR)) {}
    STDMETHODIMP GetSize(UINT *width, UINT *height) override
    {
        if (!width || !height) return E_INVALIDARG;
        *width = picture_->width, *height = picture_->height;
        return S_OK;
    }
    STDMETHODIMP GetPixelFormat(GUID *format) override { return format ? (*format = *format_.id, S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetResolution(double *x, double *y) override { return x && y ? (*x = *y = 96, S_OK) : E_INVALIDARG; }
    STDMETHODIMP CopyPalette(void *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    STDMETHODIMP CopyPixels(const WICRect *part, UINT stride, UINT size, BYTE *out) override
    {
        WICRect all;
        const HRESULT result = check_copy(part, picture_->width, picture_->height, format_.bytes, stride, size, out, all);
        if (FAILED(result)) return result;
        for (INT y = 0; y < all.Height; ++y)
            kit_wic_from_plain(format_, &picture_->pixels[(size_t(all.Y + y) * picture_->width + size_t(all.X)) * 4], out + size_t(y) * stride, size_t(all.Width));
        return S_OK;
    }
    STDMETHODIMP GetMetadataQueryReader(void **out) override { return kit_wic_refuse("the notes inside a picture file", out); }
    STDMETHODIMP GetColorContexts(UINT, void **, UINT *actual) override { return actual ? (*actual = 0, S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetThumbnail(IWICBitmapSource **out) override
    {
        if (out) *out = nullptr;
        return WINCODEC_ERR_CODECNOTHUMBNAIL;
    }

  private:
    std::shared_ptr<const FilePicture> picture_;
    const WicFormat &format_;
};

const GUID *container_of(const std::vector<BYTE> &file)
{
    static const struct { const char *start; size_t length; const GUID *id; } KINDS[] = {
        {"\x89PNG", 4, &GUID_ContainerFormatPng}, {"\xff\xd8\xff", 3, &GUID_ContainerFormatJpeg}, {"BM", 2, &GUID_ContainerFormatBmp},
        {"GIF8", 4, &GUID_ContainerFormatGif}, {"II*\0", 4, &GUID_ContainerFormatTiff}, {"MM\0*", 4, &GUID_ContainerFormatTiff},
    };
    for (const auto &kind : KINDS) if (file.size() > kind.length && !memcmp(file.data(), kind.start, kind.length)) return kind.id;
    return nullptr;
}

class Decoder final : public WicObject<IWICBitmapDecoder> {
  public:
    explicit Decoder(const GUID *only = nullptr) : WicObject({&IID_IWICBitmapDecoder}), only_(only) {}
    STDMETHODIMP QueryCapability(IStream *, DWORD *capability) override { return kit_wic_refuse("a decoder's QueryCapability"), capability ? *capability = 0 : 0, E_NOTIMPL; }
    STDMETHODIMP Initialize(IStream *stream, WICDecodeOptions) override
    {
        if (!stream) return E_INVALIDARG;
        if (picture_) return WINCODEC_ERR_WRONGSTATE;
        std::vector<BYTE> file;
        if (!kit_wic_read_all(stream, file)) return E_FAIL;
        const GUID *kind = container_of(file);
        if (!kind || (only_ && *only_ != *kind)) return only_ ? WINCODEC_ERR_BADIMAGE : WINCODEC_ERR_COMPONENTNOTFOUND;
        auto picture = std::make_shared<FilePicture>();
        if (!kit_picture_read(file.data(), file.size(), *picture)) return WINCODEC_ERR_BADIMAGE;
        picture_ = std::move(picture), kind_ = kind;
        return S_OK;
    }
    STDMETHODIMP GetContainerFormat(GUID *format) override
    {
        if (!format) return E_INVALIDARG;
        const GUID *id = kind_ ? kind_ : only_;
        return id ? (*format = *id, S_OK) : WINCODEC_ERR_NOTINITIALIZED;
    }
    STDMETHODIMP GetDecoderInfo(void **out) override { return kit_wic_refuse("the description of a decoder", out); }
    STDMETHODIMP CopyPalette(void *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    STDMETHODIMP GetMetadataQueryReader(void **out) override { return kit_wic_refuse("the notes inside a picture file", out); }
    STDMETHODIMP GetPreview(IWICBitmapSource **out) override
    {
        if (out) *out = nullptr;
        return HRESULT(0x88982f81); /* WINCODEC_ERR_UNSUPPORTEDOPERATION */
    }
    STDMETHODIMP GetColorContexts(UINT, void **, UINT *actual) override { return actual ? (*actual = 0, S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetThumbnail(IWICBitmapSource **out) override
    {
        if (out) *out = nullptr;
        return WINCODEC_ERR_CODECNOTHUMBNAIL;
    }
    STDMETHODIMP GetFrameCount(UINT *count) override { return count ? (*count = picture_ ? 1 : 0, S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetFrame(UINT index, IWICBitmapFrameDecode **out) override
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!picture_) return WINCODEC_ERR_NOTINITIALIZED;
        if (index) return WINCODEC_ERR_FRAMEMISSING;
        *out = new Frame(picture_);
        return S_OK;
    }

  private:
    const GUID *only_, *kind_ = nullptr;
    std::shared_ptr<const FilePicture> picture_;
};

class Converter final : public WicObject<IWICFormatConverter> {
  public:
    Converter() : WicObject({&IID_IWICFormatConverter, &IID_IWICBitmapSource}) {}
    STDMETHODIMP Initialize(IWICBitmapSource *source, REFGUID format, WICBitmapDitherType, void *, double, WICBitmapPaletteType) override
    {
        GUID had = {};
        if (!source) return E_INVALIDARG;
        if (source_) return WINCODEC_ERR_WRONGSTATE;
        const HRESULT result = source->GetPixelFormat(&had);
        if (FAILED(result)) return result;
        from_ = kit_wic_format(had), to_ = kit_wic_format(format);
        if (!from_ || !to_) return kit_wic_refuse("a change to this layout of pixels"), WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        source_.keep(source);
        return S_OK;
    }
    STDMETHODIMP CanConvert(REFGUID from, REFGUID to, BOOL *can) override { return can ? (*can = kit_wic_format(from) && kit_wic_format(to), S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetSize(UINT *width, UINT *height) override { return source_ ? source_->GetSize(width, height) : WINCODEC_ERR_NOTINITIALIZED; }
    STDMETHODIMP GetPixelFormat(GUID *format) override { return !format ? E_INVALIDARG : !source_ ? WINCODEC_ERR_NOTINITIALIZED : (*format = *to_->id, S_OK); }
    STDMETHODIMP GetResolution(double *x, double *y) override { return source_ ? source_->GetResolution(x, y) : WINCODEC_ERR_NOTINITIALIZED; }
    STDMETHODIMP CopyPalette(void *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    STDMETHODIMP CopyPixels(const WICRect *part, UINT stride, UINT size, BYTE *out) override
    {
        if (!source_) return WINCODEC_ERR_NOTINITIALIZED;
        UINT width = 0, height = 0;
        WICRect all;
        HRESULT result = source_->GetSize(&width, &height);
        if (SUCCEEDED(result)) result = check_copy(part, width, height, to_->bytes, stride, size, out, all);
        if (FAILED(result)) return result;
        const size_t pixels = size_t(all.Width), row = pixels * from_->bytes;
        std::vector<BYTE> had(row), plain(pixels * 4);
        for (INT y = 0; y < all.Height && pixels; ++y) {
            const WICRect line = {all.X, all.Y + y, all.Width, 1};
            result = source_->CopyPixels(&line, UINT(row), UINT(row), had.data());
            if (FAILED(result)) return result;
            kit_wic_to_plain(*from_, had.data(), plain.data(), pixels);
            kit_wic_from_plain(*to_, plain.data(), out + size_t(y) * stride, pixels);
        }
        return S_OK;
    }

  private:
    WicHeld<IWICBitmapSource> source_;
    const WicFormat *from_ = nullptr, *to_ = nullptr;
};

class Scaler final : public WicObject<IWICBitmapScaler> {
  public:
    Scaler() : WicObject({&IID_IWICBitmapScaler, &IID_IWICBitmapSource}) {}
    STDMETHODIMP Initialize(IWICBitmapSource *source, UINT width, UINT height, WICBitmapInterpolationMode mode) override
    {
        GUID id = {};
        if (!source || !width || !height || width > 32768 || height > 32768) return E_INVALIDARG;
        if (source_) return WINCODEC_ERR_WRONGSTATE;
        HRESULT result = source->GetPixelFormat(&id);
        if (SUCCEEDED(result)) result = source->GetSize(&from_width_, &from_height_);
        if (FAILED(result)) return result;
        if (!(format_ = kit_wic_format(id))) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        width_ = width, height_ = height, nearest_ = mode == WICBitmapInterpolationModeNearestNeighbor;
        source_.keep(source);
        return S_OK;
    }
    STDMETHODIMP GetSize(UINT *width, UINT *height) override
    {
        if (!width || !height) return E_INVALIDARG;
        return source_ ? (*width = width_, *height = height_, S_OK) : WINCODEC_ERR_NOTINITIALIZED;
    }
    STDMETHODIMP GetPixelFormat(GUID *format) override { return !format ? E_INVALIDARG : !source_ ? WINCODEC_ERR_NOTINITIALIZED : (*format = *format_->id, S_OK); }
    STDMETHODIMP GetResolution(double *x, double *y) override { return source_ ? source_->GetResolution(x, y) : WINCODEC_ERR_NOTINITIALIZED; }
    STDMETHODIMP CopyPalette(void *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    STDMETHODIMP CopyPixels(const WICRect *part, UINT stride, UINT size, BYTE *out) override
    {
        if (!source_) return WINCODEC_ERR_NOTINITIALIZED;
        WICRect all;
        HRESULT result = check_copy(part, width_, height_, format_->bytes, stride, size, out, all);
        if (SUCCEEDED(result)) result = scale();
        if (FAILED(result)) return result;
        const size_t bytes = format_->bytes;
        for (INT y = 0; y < all.Height; ++y) memcpy(out + size_t(y) * stride, &scaled_[(size_t(all.Y + y) * width_ + size_t(all.X)) * bytes], size_t(all.Width) * bytes);
        return S_OK;
    }

  private:
    struct Share { UINT at; float much; };
    /* Which places of the old line make each of the new: those it covers when it gets smaller, its two neighbours when larger. */
    std::vector<std::vector<Share>> shares(UINT from, UINT to) const
    {
        std::vector<std::vector<Share>> all(to);
        const double step = double(from) / to;
        for (UINT i = 0; i < to; ++i) {
            if (nearest_ || from == to) {
                all[i] = {{std::min(from - 1, UINT((i + 0.5) * step)), 1}};
            } else if (step > 1) {
                const double left = i * step, right = std::min<double>(from, left + step);
                for (UINT at = UINT(left); at < right; ++at) all[i].push_back({at, float((std::min<double>(at + 1, right) - std::max<double>(at, left)) / (right - left))});
            } else {
                const double centre = std::max(0.0, (i + 0.5) * step - 0.5);
                const UINT at = std::min(from - 1, UINT(centre)), next = std::min(from - 1, at + 1);
                all[i] = {{at, float(1 - (centre - at))}, {next, float(centre - at)}};
            }
        }
        return all;
    }
    HRESULT scale() /* once: programs ask for one line after the other */
    {
        if (!scaled_.empty()) return S_OK;
        const size_t bytes = format_->bytes, row = size_t(from_width_) * bytes;
        if (!from_width_ || !from_height_ || row * from_height_ > 0xffffffffu) return E_INVALIDARG;
        std::vector<BYTE> had(row * from_height_);
        const HRESULT result = source_->CopyPixels(nullptr, UINT(row), UINT(had.size()), had.data());
        if (FAILED(result)) return result;
        const auto across = shares(from_width_, width_), down = shares(from_height_, height_);
        std::vector<BYTE> done(size_t(width_) * height_ * bytes);
        std::vector<float> line(row);
        for (UINT y = 0; y < height_; ++y) {
            std::fill(line.begin(), line.end(), 0.0f);
            for (const Share &s : down[y]) for (size_t i = 0; i < row; ++i) line[i] += float(had[size_t(s.at) * row + i]) * s.much;
            for (UINT x = 0; x < width_; ++x) {
                for (size_t c = 0; c < bytes; ++c) {
                    float sum = 0.5f;
                    for (const Share &s : across[x]) sum += line[size_t(s.at) * bytes + c] * s.much;
                    done[(size_t(y) * width_ + x) * bytes + c] = BYTE(std::min(255.0f, sum));
                }
            }
        }
        scaled_ = std::move(done);
        return S_OK;
    }

    WicHeld<IWICBitmapSource> source_;
    const WicFormat *format_ = nullptr;
    UINT from_width_ = 0, from_height_ = 0, width_ = 0, height_ = 0;
    bool nearest_ = false;
    std::vector<BYTE> scaled_;
};

template <class I, class T> HRESULT give_new(I **out)
{
    if (!out) return E_INVALIDARG;
    *out = new T;
    return S_OK;
}

class Factory final : public WicObject<IWICImagingFactory> {
  public:
    Factory() : WicObject({&IID_IWICImagingFactory}) {}
    STDMETHODIMP CreateDecoderFromFilename(LPCWSTR file, const GUID *vendor, DWORD, WICDecodeOptions options, IWICBitmapDecoder **out) override
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        IWICStream *stream = kit_wic_stream();
        HRESULT result = stream->InitializeFromFilename(file, GENERIC_READ);
        if (SUCCEEDED(result)) result = CreateDecoderFromStream(stream, vendor, options, out);
        stream->Release();
        return result;
    }
    STDMETHODIMP CreateDecoderFromStream(IStream *stream, const GUID *, WICDecodeOptions options, IWICBitmapDecoder **out) override
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        auto *decoder = new Decoder;
        const HRESULT result = decoder->Initialize(stream, options);
        if (FAILED(result)) return decoder->Release(), result;
        *out = decoder;
        return S_OK;
    }
    STDMETHODIMP CreateDecoder(REFGUID container, const GUID *, IWICBitmapDecoder **out) override
    {
        static const GUID *const KNOWN[] = {&GUID_ContainerFormatPng, &GUID_ContainerFormatJpeg, &GUID_ContainerFormatBmp, &GUID_ContainerFormatGif, &GUID_ContainerFormatTiff};
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        for (const GUID *id : KNOWN) if (*id == container) return *out = new Decoder(id), S_OK;
        return WINCODEC_ERR_COMPONENTNOTFOUND;
    }
    STDMETHODIMP CreateEncoder(REFGUID container, const GUID *, IWICBitmapEncoder **out) override { return kit_wic_encoder(container, out); }
    STDMETHODIMP CreateFormatConverter(IWICFormatConverter **out) override { return give_new<IWICFormatConverter, Converter>(out); }
    STDMETHODIMP CreateBitmapScaler(IWICBitmapScaler **out) override { return give_new<IWICBitmapScaler, Scaler>(out); }
    STDMETHODIMP CreateStream(IWICStream **out) override { return out ? (*out = kit_wic_stream(), S_OK) : E_INVALIDARG; }

    STDMETHODIMP CreateDecoderFromFileHandle(ULONG_PTR, const GUID *, WICDecodeOptions, IWICBitmapDecoder **out) override { return kit_wic_refuse("CreateDecoderFromFileHandle", reinterpret_cast<void **>(out)); }
    STDMETHODIMP CreateComponentInfo(REFGUID, void **out) override { return kit_wic_refuse("CreateComponentInfo", out); }
    STDMETHODIMP CreatePalette(void **out) override { return kit_wic_refuse("CreatePalette", out); }
    STDMETHODIMP CreateBitmapClipper(void **out) override { return kit_wic_refuse("CreateBitmapClipper", out); }
    STDMETHODIMP CreateBitmapFlipRotator(void **out) override { return kit_wic_refuse("CreateBitmapFlipRotator", out); }
    STDMETHODIMP CreateColorContext(void **out) override { return kit_wic_refuse("CreateColorContext", out); }
    STDMETHODIMP CreateColorTransformer(void **out) override { return kit_wic_refuse("CreateColorTransformer", out); }
    STDMETHODIMP CreateBitmap(UINT, UINT, REFGUID, DWORD, void **out) override { return kit_wic_refuse("CreateBitmap", out); }
    STDMETHODIMP CreateBitmapFromSource(IWICBitmapSource *, DWORD, void **out) override { return kit_wic_refuse("CreateBitmapFromSource", out); }
    STDMETHODIMP CreateBitmapFromSourceRect(IWICBitmapSource *, UINT, UINT, UINT, UINT, void **out) override { return kit_wic_refuse("CreateBitmapFromSourceRect", out); }
    STDMETHODIMP CreateBitmapFromMemory(UINT, UINT, REFGUID, UINT, UINT, BYTE *, void **out) override { return kit_wic_refuse("CreateBitmapFromMemory", out); }
    STDMETHODIMP CreateBitmapFromHBITMAP(HBITMAP, HPALETTE, DWORD, void **out) override { return kit_wic_refuse("CreateBitmapFromHBITMAP", out); }
    STDMETHODIMP CreateBitmapFromHICON(HICON, void **out) override { return kit_wic_refuse("CreateBitmapFromHICON", out); }
    STDMETHODIMP CreateComponentEnumerator(DWORD, DWORD, void **out) override { return kit_wic_refuse("CreateComponentEnumerator", out); }
    STDMETHODIMP CreateFastMetadataEncoderFromDecoder(IWICBitmapDecoder *, void **out) override { return kit_wic_refuse("CreateFastMetadataEncoderFromDecoder", out); }
    STDMETHODIMP CreateFastMetadataEncoderFromFrameDecode(IWICBitmapFrameDecode *, void **out) override { return kit_wic_refuse("CreateFastMetadataEncoderFromFrameDecode", out); }
    STDMETHODIMP CreateQueryWriter(REFGUID, const GUID *, void **out) override { return kit_wic_refuse("CreateQueryWriter", out); }
    STDMETHODIMP CreateQueryWriterFromReader(void *, const GUID *, void **out) override { return kit_wic_refuse("CreateQueryWriterFromReader", out); }
};

} // namespace

/* For CoCreateInstance (com.c). type is the name of the table, for the converted programs' bridge. */
extern "C" HRESULT kit_make_wic_factory(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    auto *factory = new Factory;
    const HRESULT result = factory->QueryInterface(*iid, out);
    factory->Release();
    if (SUCCEEDED(result) && type) *type = "IWICImagingFactory";
    return result;
}
