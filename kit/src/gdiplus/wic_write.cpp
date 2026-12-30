/* The Windows Imaging Component: its stream, and pictures written to files. From Microsoft's documentation. */
#include "wic.h"
#include "wic_quality.h"

#include <algorithm>
#include <cstring>

static const GUID ID_SEQUENTIAL = {0x0c733a30, 0x2a1c, 0x11ce, {0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d}};
static const GUID ID_STREAM = {0x0000000c, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const HRESULT INVALID_FUNCTION = HRESULT(0x80030001), MEDIUM_FULL = HRESULT(0x80030070); /* STG_E_... */

static HRESULT last_error()
{
    const DWORD error = GetLastError();
    return error ? HRESULT((error & 0xffff) | 0x80070000u) : E_FAIL;
}

namespace {

/* Over a file, over the program's own memory, or over another stream. */
class Stream final : public WicObject<IWICStream> {
  public:
    Stream() : WicObject({&IID_IWICStream, &ID_STREAM, &ID_SEQUENTIAL}) {}
    STDMETHODIMP InitializeFromIStream(IStream *stream) override
    {
        if (!stream) return E_INVALIDARG;
        if (ready()) return WINCODEC_ERR_WRONGSTATE;
        other_.keep(stream);
        return S_OK;
    }
    STDMETHODIMP InitializeFromFilename(LPCWSTR name, DWORD access) override
    {
        if (!name) return E_INVALIDARG;
        if (ready()) return WINCODEC_ERR_WRONGSTATE;
        file_ = CreateFileW(name, access, FILE_SHARE_READ, nullptr, access & GENERIC_WRITE ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        return file_ == INVALID_HANDLE_VALUE ? last_error() : S_OK;
    }
    STDMETHODIMP InitializeFromMemory(BYTE *bytes, DWORD size) override
    {
        if (!bytes || !size) return E_INVALIDARG;
        if (ready()) return WINCODEC_ERR_WRONGSTATE;
        bytes_ = bytes, size_ = size;
        return S_OK;
    }
    STDMETHODIMP InitializeFromIStreamRegion(IStream *, ULARGE_INTEGER, ULARGE_INTEGER) override { return kit_wic_refuse("a stream over a part of another"); }

    STDMETHODIMP Read(void *data, ULONG bytes, ULONG *read) override
    {
        if (read) *read = 0;
        if (!ready()) return WINCODEC_ERR_NOTINITIALIZED;
        if (!data) return E_INVALIDARG;
        if (other_) return other_->Read(data, bytes, read);
        DWORD got = 0;
        if (bytes_) {
            got = DWORD(std::min<uint64_t>(bytes, size_ - place_));
            memcpy(data, bytes_ + place_, got);
            place_ += got;
        } else if (!ReadFile(file_, data, bytes, &got, nullptr)) {
            return last_error();
        }
        if (read) *read = got;
        return got == bytes ? S_OK : S_FALSE;
    }
    STDMETHODIMP Write(const void *data, ULONG bytes, ULONG *written) override
    {
        if (written) *written = 0;
        if (!ready()) return WINCODEC_ERR_NOTINITIALIZED;
        if (!data) return E_INVALIDARG;
        if (other_) return other_->Write(data, bytes, written);
        DWORD done = 0;
        if (bytes_) {
            if (bytes > size_ - place_) return MEDIUM_FULL; /* the program's memory does not grow */
            memcpy(bytes_ + place_, data, done = bytes);
            place_ += bytes;
        } else if (!WriteFile(file_, data, bytes, &done, nullptr)) {
            return last_error();
        }
        if (written) *written = done;
        return S_OK;
    }
    STDMETHODIMP Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *position) override
    {
        if (!ready()) return WINCODEC_ERR_NOTINITIALIZED;
        if (origin > STREAM_SEEK_END) return INVALID_FUNCTION;
        if (other_) return other_->Seek(move, origin, position);
        if (bytes_) {
            const int64_t from = origin == STREAM_SEEK_SET ? 0 : int64_t(origin == STREAM_SEEK_CUR ? place_ : size_), to = from + move.QuadPart;
            if (to < 0 || to > int64_t(size_)) return E_INVALIDARG;
            place_ = uint64_t(to);
            if (position) position->QuadPart = place_;
            return S_OK;
        }
        LARGE_INTEGER now = {};
        if (!SetFilePointerEx(file_, move, &now, origin)) return last_error();
        if (position) position->QuadPart = ULONGLONG(now.QuadPart);
        return S_OK;
    }
    STDMETHODIMP SetSize(ULARGE_INTEGER size) override { return other_ ? other_->SetSize(size) : kit_wic_refuse("SetSize of a picture stream"); }
    STDMETHODIMP CopyTo(IStream *to, ULARGE_INTEGER bytes, ULARGE_INTEGER *read, ULARGE_INTEGER *written) override
    {
        if (!to) return E_INVALIDARG;
        uint64_t left = bytes.QuadPart, in = 0, out = 0;
        HRESULT result = S_OK;
        std::vector<BYTE> part(65536);
        while (left && SUCCEEDED(result)) {
            ULONG got = 0, done = 0;
            result = Read(part.data(), ULONG(std::min<uint64_t>(left, part.size())), &got);
            if (FAILED(result) || !got) break;
            result = to->Write(part.data(), got, &done);
            in += got, out += done, left -= got;
        }
        if (read) read->QuadPart = in;
        if (written) written->QuadPart = out;
        return FAILED(result) ? result : S_OK;
    }
    STDMETHODIMP Commit(DWORD flags) override { return other_ ? other_->Commit(flags) : S_OK; }
    STDMETHODIMP Revert() override { return E_NOTIMPL; }
    STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP Stat(STATSTG *stat, DWORD flags) override
    {
        if (!stat) return E_INVALIDARG;
        if (!ready()) return WINCODEC_ERR_NOTINITIALIZED;
        if (other_) return other_->Stat(stat, flags);
        LARGE_INTEGER size = {};
        size.QuadPart = LONGLONG(size_);
        if (!bytes_ && !GetFileSizeEx(file_, &size)) return last_error();
        *stat = {};
        stat->type = 2; /* STGTY_STREAM */
        stat->cbSize.QuadPart = ULONGLONG(size.QuadPart);
        return S_OK;
    }
    STDMETHODIMP Clone(IStream **copy) override
    {
        if (copy) *copy = nullptr;
        return E_NOTIMPL;
    }

  private:
    ~Stream() override { if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_); }
    bool ready() const { return other_ || bytes_ || file_ != INVALID_HANDLE_VALUE; }

    WicHeld<IStream> other_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
    BYTE *bytes_ = nullptr;
    uint64_t size_ = 0, place_ = 0;
};

/* What a program may ask of the writer: only how good a JPEG shall be. */
class Options final : public WicObject<IPropertyBag2> {
  public:
    Options() : WicObject({&IID_IPropertyBag2}) {}
    STDMETHODIMP Read(ULONG, void *, void *, void *, HRESULT *) override { return kit_wic_refuse("reading back the options of a picture's writer"); }
    STDMETHODIMP Write(ULONG count, void *names, void *values) override
    {
        struct Name { DWORD type; WORD kind, clipboard; DWORD hint; LPCWSTR name; CLSID id; }; /* PROPBAG2 */
        struct Value { WORD kind, more[3]; union { float number; double wide; }; void *second; }; /* VARIANT */
        if (!names || !values) return E_POINTER;
        for (ULONG i = 0; i < count; ++i) {
            const Name &name = static_cast<const Name *>(names)[i];
            const Value &value = static_cast<const Value *>(values)[i];
            kit_wic_option(this, name.name, value.kind == 4 ? value.number : value.kind == 5 ? value.wide : -1);
        }
        return S_OK;
    }
    STDMETHODIMP CountProperties(ULONG *count) override { return count ? (*count = 0, S_OK) : E_POINTER; }
    STDMETHODIMP GetPropertyInfo(ULONG, ULONG, void *, ULONG *found) override { return found ? *found = 0 : 0, kit_wic_refuse("the list of a picture writer's options"); }
    STDMETHODIMP LoadObject(LPCWSTR, DWORD, IUnknown *, void *) override { return E_NOTIMPL; }
    double quality = -1;
};

struct Written { /* what the frame hands to its encoder */
    FilePicture picture;
    bool finished = false;
};

class FrameWriter final : public WicObject<IWICBitmapFrameEncode> {
  public:
    FrameWriter(std::shared_ptr<Written> written, bool keeps_alpha) : WicObject({&IID_IWICBitmapFrameEncode}), written_(std::move(written)), keeps_alpha_(keeps_alpha) {}
    STDMETHODIMP Initialize(IPropertyBag2 *) override { return S_OK; } /* the encoder reads the options that it made itself */
    STDMETHODIMP SetSize(UINT width, UINT height) override
    {
        if (!width || !height || width > 32768 || height > 32768) return E_INVALIDARG;
        if (line_) return WINCODEC_ERR_WRONGSTATE;
        written_->picture.width = width, written_->picture.height = height;
        return S_OK;
    }
    STDMETHODIMP SetResolution(double, double) override { return S_OK; }
    STDMETHODIMP SetPixelFormat(GUID *format) override /* answers with the nearest that it can write */
    {
        if (!format) return E_INVALIDARG;
        if (line_) return WINCODEC_ERR_WRONGSTATE;
        const WicFormat *wanted = kit_wic_format(*format);
        if (!wanted || (wanted->alpha >= 0 && !keeps_alpha_)) wanted = kit_wic_format(keeps_alpha_ && !wanted ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR);
        format_ = wanted, *format = *wanted->id;
        written_->picture.clear = wanted->alpha >= 0;
        return S_OK;
    }
    STDMETHODIMP SetColorContexts(UINT, void **) override { return S_OK; }
    STDMETHODIMP SetPalette(void *) override { return S_OK; }
    STDMETHODIMP SetThumbnail(IWICBitmapSource *) override { return HRESULT(0x88982f81); /* WINCODEC_ERR_UNSUPPORTEDOPERATION */ }
    STDMETHODIMP WritePixels(UINT lines, UINT stride, UINT size, BYTE *pixels) override
    {
        FilePicture &to = written_->picture;
        if (!to.width || !format_) return WINCODEC_ERR_WRONGSTATE;
        const uint64_t row = uint64_t(to.width) * format_->bytes;
        if (!pixels || !lines || stride < row || lines > to.height - line_) return E_INVALIDARG;
        if (uint64_t(stride) * (lines - 1) + row > size) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        to.pixels.resize(size_t(to.width) * to.height * 4);
        for (UINT y = 0; y < lines; ++y, ++line_) kit_wic_to_plain(*format_, pixels + size_t(y) * stride, &to.pixels[size_t(line_) * to.width * 4], to.width);
        return S_OK;
    }
    STDMETHODIMP WriteSource(IWICBitmapSource *source, const WICRect *part) override
    {
        if (!source) return E_INVALIDARG;
        GUID id = {};
        UINT width = 0, height = 0;
        HRESULT result = source->GetPixelFormat(&id);
        if (SUCCEEDED(result)) result = source->GetSize(&width, &height);
        if (FAILED(result)) return result;
        const WICRect all = part ? *part : WICRect{0, 0, INT(width), INT(height)};
        const WicFormat *from = kit_wic_format(id);
        FilePicture &to = written_->picture;
        if (!from) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        if (all.Width <= 0 || all.Height <= 0) return E_INVALIDARG;
        if (!to.width && FAILED(result = SetSize(UINT(all.Width), UINT(all.Height)))) return result;
        if (!format_ && FAILED(result = SetPixelFormat(&id))) return result;
        if (UINT(all.Width) != to.width || UINT(all.Height) > to.height - line_) return E_INVALIDARG;
        to.pixels.resize(size_t(to.width) * to.height * 4);
        std::vector<BYTE> row(size_t(to.width) * from->bytes);
        for (INT y = 0; y < all.Height; ++y, ++line_) {
            const WICRect line = {all.X, all.Y + y, all.Width, 1};
            if (FAILED(result = source->CopyPixels(&line, UINT(row.size()), UINT(row.size()), row.data()))) return result;
            kit_wic_to_plain(*from, row.data(), &to.pixels[size_t(line_) * to.width * 4], to.width);
        }
        return S_OK;
    }
    STDMETHODIMP Commit() override
    {
        if (!line_ || line_ != written_->picture.height || written_->finished) return WINCODEC_ERR_WRONGSTATE;
        written_->finished = true;
        return S_OK;
    }
    STDMETHODIMP GetMetadataQueryWriter(void **out) override { return kit_wic_refuse("writing notes into a picture file", out); }

  private:
    std::shared_ptr<Written> written_;
    const bool keeps_alpha_;
    const WicFormat *format_ = nullptr;
    UINT line_ = 0;
};

class Encoder final : public WicObject<IWICBitmapEncoder> {
  public:
    Encoder(const GUID &container, FileKind kind) : WicObject({&IID_IWICBitmapEncoder}), container_(container), kind_(kind) {}
    STDMETHODIMP Initialize(IStream *stream, WICBitmapEncoderCacheOption) override
    {
        if (!stream) return E_INVALIDARG;
        if (stream_) return WINCODEC_ERR_WRONGSTATE;
        stream_.keep(stream);
        return S_OK;
    }
    STDMETHODIMP GetContainerFormat(GUID *format) override { return format ? (*format = container_, S_OK) : E_INVALIDARG; }
    STDMETHODIMP GetEncoderInfo(void **out) override { return kit_wic_refuse("the description of an encoder", out); }
    STDMETHODIMP SetColorContexts(UINT, void **) override { return S_OK; }
    STDMETHODIMP SetPalette(void *) override { return S_OK; }
    STDMETHODIMP SetThumbnail(IWICBitmapSource *) override { return HRESULT(0x88982f81); }
    STDMETHODIMP SetPreview(IWICBitmapSource *) override { return HRESULT(0x88982f81); }
    STDMETHODIMP CreateNewFrame(IWICBitmapFrameEncode **out, IPropertyBag2 **options) override
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (options) *options = nullptr;
        if (!stream_) return WINCODEC_ERR_NOTINITIALIZED;
        if (written_) return kit_wic_refuse("more than one picture in a file");
        written_ = std::make_shared<Written>();
        *out = new FrameWriter(written_, kind_ == FileKind::png || kind_ == FileKind::tiff);
        if (options) {
            auto *made = new Options;
            options_.keep(made);
            *options = made; /* the one reference it was made with is the program's */
        }
        return S_OK;
    }
    STDMETHODIMP Commit() override
    {
        std::vector<uint8_t> file;
        if (!stream_ || !written_ || !written_->finished || done_) return WINCODEC_ERR_WRONGSTATE;
        const double quality = options_ ? options_.get()->quality : -1;
        if (!kit_picture_write(written_->picture, kind_, quality, file)) return E_FAIL;
        for (size_t at = 0; at < file.size();) {
            ULONG written = 0;
            const HRESULT result = stream_->Write(file.data() + at, ULONG(file.size() - at), &written);
            if (FAILED(result)) return result;
            if (!written) return MEDIUM_FULL;
            at += written;
        }
        done_ = true;
        stream_.keep(nullptr); /* the file is closed when the program lets go of its stream */
        return S_OK;
    }
    STDMETHODIMP GetMetadataQueryWriter(void **out) override { return kit_wic_refuse("writing notes into a picture file", out); }

  private:
    const GUID container_;
    const FileKind kind_;
    WicHeld<IStream> stream_;
    WicHeld<Options> options_;
    std::shared_ptr<Written> written_;
    bool done_ = false;
};

} // namespace

void kit_wic_option(IPropertyBag2 *options, const WCHAR *name, double value)
{
    static const char QUALITY[] = "ImageQuality";
    size_t i = 0;
    while (name && i < sizeof QUALITY && name[i] == WCHAR(QUALITY[i]) && QUALITY[i]) ++i;
    if (name && i == sizeof QUALITY - 1 && !name[i] && value >= 0 && value <= 1) static_cast<Options *>(options)->quality = value;
}

IWICStream *kit_wic_stream() { return new Stream; }

HRESULT kit_wic_encoder(REFGUID container, IWICBitmapEncoder **out)
{
    static const struct { const GUID *id; FileKind kind; } KINDS[] = {{&GUID_ContainerFormatPng, FileKind::png}, {&GUID_ContainerFormatJpeg, FileKind::jpeg},
        {&GUID_ContainerFormatBmp, FileKind::bmp}, {&GUID_ContainerFormatGif, FileKind::gif}, {&GUID_ContainerFormatTiff, FileKind::tiff}};
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    for (const auto &kind : KINDS) if (*kind.id == container) return *out = new Encoder(container, kind.kind), S_OK;
    return WINCODEC_ERR_COMPONENTNOTFOUND;
}
