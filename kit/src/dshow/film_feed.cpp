#include "film_feed.h"

#include "../window/kit.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace {

constexpr double UNITS = 1e7; // of a REFERENCE_TIME, in a second
constexpr LONG FEWEST_BUFFERS = 2, MOST_BUFFERS = 8;

// In the order a decoder offers them, best first. Rows go from the bottom up, as in every RGB format of DirectShow.
const struct Kind { const GUID *subtype; WORD bits; } KINDS[] = {
    {&MEDIASUBTYPE_RGB32, 32}, {&MEDIASUBTYPE_RGB24, 24}, {&MEDIASUBTYPE_RGB555, 16}};

AM_MEDIA_TYPE media_type(const GUID &subtype, VIDEOINFOHEADER *format)
{
    return {MEDIATYPE_Video, subtype, TRUE, FALSE, format->bmiHeader.biSizeImage, FORMAT_VideoInfo, nullptr, sizeof *format, reinterpret_cast<BYTE *>(format)};
}
REFERENCE_TIME units(double seconds) { return std::llround(seconds * UNITS); }

} // namespace

#define REFUSED(...) override { __VA_ARGS__; return E_NOTIMPL; }

// One buffer. It is free while nobody holds it, and stays for as long as its allocator.
struct Sample final : IMediaSample {
    BYTE *bytes = nullptr;
    size_t taken = 0; // from kit_take_memory
    LONG size = 0, length = 0;
    ULONG references = 0;
    REFERENCE_TIME start = 0, end = 0;
    bool jumped = false, timed = false;

    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IMediaSample)) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMediaSample *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override;
    ULONG WINAPI Release() override;
    HRESULT WINAPI GetPointer(BYTE **out) override { return out ? (*out = bytes, S_OK) : E_POINTER; }
    LONG WINAPI GetSize() override { return size; }
    HRESULT WINAPI GetTime(REFERENCE_TIME *from, REFERENCE_TIME *to) override
    {
        if (!from || !to) return E_POINTER;
        return timed ? (*from = start, *to = end, S_OK) : VFW_E_SAMPLE_TIME_NOT_SET;
    }
    HRESULT WINAPI SetTime(REFERENCE_TIME *from, REFERENCE_TIME *to) override
    {
        timed = from && to;
        if (timed) start = *from, end = *to;
        return S_OK;
    }
    HRESULT WINAPI IsSyncPoint() override { return S_OK; }
    HRESULT WINAPI SetSyncPoint(BOOL) override { return S_OK; }
    HRESULT WINAPI IsPreroll() override { return S_FALSE; }
    HRESULT WINAPI SetPreroll(BOOL) override { return S_OK; }
    LONG WINAPI GetActualDataLength() override { return length; }
    HRESULT WINAPI SetActualDataLength(LONG value) override { return value < 0 || value > size ? VFW_E_BUFFER_OVERFLOW : (length = value, S_OK); }
    HRESULT WINAPI GetMediaType(AM_MEDIA_TYPE **type) override { return type ? (*type = nullptr, S_FALSE) : E_POINTER; } // the one of the connection
    HRESULT WINAPI SetMediaType(AM_MEDIA_TYPE *) REFUSED()
    HRESULT WINAPI IsDiscontinuity() override { return jumped ? S_OK : S_FALSE; }
    HRESULT WINAPI SetDiscontinuity(BOOL is) override { return jumped = is != FALSE, S_OK; }
    HRESULT WINAPI GetMediaTime(LONGLONG *, LONGLONG *) override { return VFW_E_MEDIA_TIME_NOT_SET; }
    HRESULT WINAPI SetMediaTime(LONGLONG *, LONGLONG *) override { return S_OK; }

    struct Memory *owner = nullptr;
};

struct Memory final : IMemAllocator {
    std::vector<std::unique_ptr<Sample>> samples;
    ULONG references = 1;
    bool committed = false;

    ~Memory()
    {
        for (const auto &one : samples) {
            if (one->taken) kit_give_memory(one->bytes, one->taken);
            else std::free(one->bytes);
        }
    }
    bool make(LONG count, LONG size)
    {
        for (LONG i = 0; i < count; ++i) {
            auto one = std::make_unique<Sample>();
            one->owner = this, one->size = size;
            if (kit_take_memory) one->bytes = static_cast<BYTE *>(kit_take_memory(one->taken = static_cast<size_t>(size)));
            else one->bytes = static_cast<BYTE *>(std::calloc(1, static_cast<size_t>(size)));
            if (!one->bytes) return false;
            samples.push_back(std::move(one));
        }
        return true;
    }
    Sample *free_one() const
    {
        for (const auto &one : samples) if (!one->references) return one.get();
        return nullptr;
    }

    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IMemAllocator)) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMemAllocator *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT WINAPI SetProperties(ALLOCATOR_PROPERTIES *, ALLOCATOR_PROPERTIES *actual) override { return GetProperties(actual); } // what is there stays
    HRESULT WINAPI GetProperties(ALLOCATOR_PROPERTIES *out) override
    {
        return out ? (*out = {static_cast<LONG>(samples.size()), samples.front()->size, 1, 0}, S_OK) : E_POINTER;
    }
    HRESULT WINAPI Commit() override { return committed = true, S_OK; }
    HRESULT WINAPI Decommit() override { return committed = false, S_OK; }
    HRESULT WINAPI GetBuffer(IMediaSample **out, REFERENCE_TIME *, REFERENCE_TIME *, DWORD) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        Sample *one = free_one();
        if (!committed) return VFW_E_NOT_COMMITTED;
        return one ? (one->AddRef(), *out = one, S_OK) : VFW_E_TIMEOUT;
    }
    HRESULT WINAPI ReleaseBuffer(IMediaSample *) override { return S_OK; }
};

// A buffer that the program still holds keeps the memory there after the film has gone.
ULONG WINAPI Sample::AddRef()
{
    if (!references) owner->AddRef();
    return ++references;
}
ULONG WINAPI Sample::Release()
{
    ULONG left = --references;
    if (!left) owner->Release();
    return left;
}

// Our pin, for the filter to ask what it is connected to.
struct Output final : IPin {
    ULONG references = 1;
    IPin *other = nullptr;
    AM_MEDIA_TYPE type = {};
    VIDEOINFOHEADER format = {};

    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IPin)) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IPin *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT WINAPI Connect(IPin *, const AM_MEDIA_TYPE *) REFUSED()
    HRESULT WINAPI ReceiveConnection(IPin *, const AM_MEDIA_TYPE *) REFUSED()
    HRESULT WINAPI Disconnect() override { return S_OK; } // the feed does it, for both ends
    HRESULT WINAPI ConnectedTo(IPin **out) override
    {
        if (!out) return E_POINTER;
        if (!(*out = other)) return VFW_E_NOT_CONNECTED;
        return other->AddRef(), S_OK;
    }
    HRESULT WINAPI ConnectionMediaType(AM_MEDIA_TYPE *out) override
    {
        if (!out) return E_POINTER;
        if (!other) return *out = {}, VFW_E_NOT_CONNECTED;
        *out = type;
        out->pbFormat = static_cast<BYTE *>(CoTaskMemAlloc(sizeof format));
        if (!out->pbFormat) return *out = {}, E_OUTOFMEMORY;
        return std::memcpy(out->pbFormat, &format, sizeof format), S_OK;
    }
    HRESULT WINAPI QueryPinInfo(void *) REFUSED() // it would name a filter, and there is none on this side
    HRESULT WINAPI QueryDirection(PIN_DIRECTION *out) override { return out ? (*out = PINDIR_OUTPUT, S_OK) : E_POINTER; }
    HRESULT WINAPI QueryId(LPWSTR *out) REFUSED(if (out) *out = nullptr)
    HRESULT WINAPI QueryAccept(const AM_MEDIA_TYPE *) override { return S_FALSE; }
    HRESULT WINAPI EnumMediaTypes(IEnumMediaTypes **out) REFUSED(if (out) *out = nullptr)
    HRESULT WINAPI QueryInternalConnections(IPin **, ULONG *) REFUSED()
    HRESULT WINAPI EndOfStream() override { return E_UNEXPECTED; }
    HRESULT WINAPI BeginFlush() override { return E_UNEXPECTED; }
    HRESULT WINAPI EndFlush() override { return E_UNEXPECTED; }
    HRESULT WINAPI NewSegment(REFERENCE_TIME, REFERENCE_TIME, double) override { return S_OK; }
};

std::unique_ptr<FilmFeed> FilmFeed::to(IBaseFilter *filter, const FilmFacts &facts)
{
    IEnumPins *pins = nullptr;
    if (FAILED(filter->EnumPins(&pins)) || !pins) return nullptr;
    std::vector<IPin *> inputs;
    bool gives = false;
    for (IPin *pin = nullptr; pins->Next(1, &pin, nullptr) == S_OK && pin; pin = nullptr) {
        PIN_DIRECTION direction = PINDIR_OUTPUT;
        IPin *other = nullptr;
        const bool input = SUCCEEDED(pin->QueryDirection(&direction)) && direction == PINDIR_INPUT;
        gives |= !input;
        if (SUCCEEDED(pin->ConnectedTo(&other)) && other) other->Release(), pin->Release();
        else if (input) inputs.push_back(pin);
        else pin->Release();
        if (inputs.size() > 16) break; // pins that never end
    }
    pins->Release();
    std::unique_ptr<FilmFeed> found;
    for (IPin *pin : inputs) {
        if (!gives && !found) {
            found.reset(new FilmFeed);
            found->filter_ = filter;
            if (!found->connect(pin, facts)) found = nullptr;
        }
        pin->Release();
    }
    return found;
}

bool FilmFeed::connect(IPin *pin, const FilmFacts &facts)
{
    auto output = new Output;
    HRESULT accepted = E_FAIL;
    for (const Kind &kind : KINDS) {
        VIDEOINFOHEADER format = {};
        const LONG row = (facts.width * kind.bits + 31) / 32 * 4;
        format.rcSource = format.rcTarget = {0, 0, facts.width, facts.height};
        format.AvgTimePerFrame = units(facts.picture_seconds);
        format.bmiHeader = {sizeof format.bmiHeader, facts.width, facts.height, 1, kind.bits, BI_RGB, static_cast<DWORD>(row * facts.height), 0, 0, 0, 0};
        output->format = format, output->type = media_type(*kind.subtype, &output->format), output->other = pin;
        if (SUCCEEDED(accepted = pin->ReceiveConnection(output, &output->type))) break;
    }
    kit_trace("film", "a filter of the program's own %s", SUCCEEDED(accepted) ? "takes the pictures" : "takes no picture in a format of ours");
    if (FAILED(accepted)) return output->other = nullptr, output->Release(), false;
    pin->AddRef(), pin_ = pin, output_ = output, format_ = output->format;
    ALLOCATOR_PROPERTIES wanted = {};
    void *input = nullptr;
    if (FAILED(pin->QueryInterface(IID_IMemInputPin, &input)) || !input) return false;
    input_ = static_cast<IMemInputPin *>(input);
    if (FAILED(input_->GetAllocatorRequirements(&wanted))) wanted = {};
    memory_ = new Memory;
    if (!memory_->make(std::clamp(wanted.cBuffers, FEWEST_BUFFERS, MOST_BUFFERS), std::max(wanted.cbBuffer, static_cast<LONG>(format_.bmiHeader.biSizeImage)))) return false;
    if (FAILED(input_->NotifyAllocator(memory_, FALSE))) return false;
    memory_->Commit();
    pin_->NewSegment(0, units(facts.seconds), 1);
    return true;
}

FilmFeed::~FilmFeed()
{
    if (memory_) memory_->Decommit();
    if (pin_) pin_->Disconnect();
    if (output_) output_->other = nullptr, output_->Release();
    if (input_) input_->Release();
    if (pin_) pin_->Release();
    if (memory_) memory_->Release();
}

bool FilmFeed::ready() const { return !delivering_ && memory_->free_one(); }

void FilmFeed::picture(const FilmPicture &picture, double from, double to)
{
    Sample *sample = memory_->free_one();
    if (!sample) return;
    const BITMAPINFOHEADER &info = format_.bmiHeader;
    const int width = std::min<int>(picture.width, info.biWidth), height = std::min<int>(picture.height, info.biHeight);
    const size_t row = info.biSizeImage / static_cast<size_t>(info.biHeight);
    for (int y = 0; y < height; ++y) {
        const uint8_t *in = picture.pixels + static_cast<ptrdiff_t>(y) * picture.stride;
        BYTE *out = sample->bytes + static_cast<size_t>(info.biHeight - 1 - y) * row;
        if (info.biBitCount == 32) std::memcpy(out, in, static_cast<size_t>(width) * 4);
        else if (info.biBitCount == 24) for (int x = 0; x < width; ++x, in += 4, out += 3) out[0] = in[0], out[1] = in[1], out[2] = in[2];
        else for (int x = 0; x < width; ++x, in += 4, out += 2) {
            const auto color = static_cast<uint16_t>(in[2] >> 3 << 10 | in[1] >> 3 << 5 | in[0] >> 3);
            std::memcpy(out, &color, 2);
        }
    }
    sample->length = static_cast<LONG>(info.biSizeImage);
    sample->start = units(from), sample->end = units(to), sample->timed = true, sample->jumped = std::exchange(jumped_, false);
    sample->AddRef();
    delivering_ = true; // the filter may wait for a message, which moves films on
    input_->Receive(sample);
    delivering_ = false;
    sample->Release();
}

void FilmFeed::flush(double from, double to)
{
    pin_->BeginFlush();
    pin_->EndFlush();
    pin_->NewSegment(units(from), units(to), 1);
    jumped_ = true;
}
void FilmFeed::end() { pin_->EndOfStream(); }
