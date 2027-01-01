/* IMFSourceReader: the pictures and the sound of a film one after the other, as uncompressed data. macOS decodes. With a callback
 * each answer comes later, on the thread of Media Foundation's own work. */
#include "mf.h"

#include "../dshow/film.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

namespace mf {

static LONGLONG in_units(double seconds) { return std::llround(seconds * SECOND); }

static void describe_picture(IMFMediaType *type, const FilmFacts &facts, REFGUID kind)
{
    const auto width = static_cast<UINT32>(facts.width), height = static_cast<UINT32>(facts.height);
    const double rate = facts.picture_seconds > 0 ? 1 / facts.picture_seconds : 30;
    const bool whole = std::fabs(rate - std::round(rate)) < .001;
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), type->SetGUID(MF_MT_SUBTYPE, kind);
    type->SetUINT64(MF_MT_FRAME_SIZE, pair(width, height)), type->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, pair(1, 1));
    type->SetUINT64(MF_MT_FRAME_RATE, whole ? pair(static_cast<UINT32>(std::lround(rate)), 1) : pair(static_cast<UINT32>(std::lround(rate * 1001 / 1000) * 1000), 1001));
    type->SetUINT32(MF_MT_INTERLACE_MODE, 2); /* none */
    type->SetUINT32(MF_MT_YUV_MATRIX, facts.old_colors ? 2 : 1), type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, 2); /* BT.601 or BT.709, 16 to 235 */
    type->SetUINT32(MF_MT_VIDEO_PRIMARIES, 2), type->SetUINT32(MF_MT_TRANSFER_FUNCTION, 5);
}
static void describe_sound(IMFMediaType *type, REFGUID kind, UINT32 bits)
{
    const UINT32 frame = FILM_CHANNELS * bits / 8;
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), type->SetGUID(MF_MT_SUBTYPE, kind);
    type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, FILM_CHANNELS), type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, FILM_RATE);
    type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, bits), type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, frame);
    type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, frame * FILM_RATE), type->SetUINT32(MF_MT_AUDIO_CHANNEL_MASK, 3);
}

IMFMediaType *film_type(const FilmFacts &facts, bool picture)
{
    auto *type = new MediaType;
    if (!picture) return describe_sound(type, MFAudioFormat_AAC, 16), type;
    GUID kind = MFVideoFormat_H264; /* the kinds differ in their first number: four letters */
    char letters[5] = {};
    memcpy(letters, &facts.picture_kind, 4);
    if (!strcasecmp(letters, "hvc1") || !strcasecmp(letters, "hev1")) kind = MFVideoFormat_HEVC;
    else if (facts.picture_kind && strncasecmp(letters, "avc", 3)) {
        for (int i = 0; i < 4; ++i) kind.Data1 = (kind.Data1 & ~(0xffu << 8 * i)) | static_cast<uint32_t>(static_cast<unsigned char>(toupper(letters[i]))) << 8 * i;
    }
    return describe_picture(type, facts, kind), type;
}

namespace {

enum { PICTURES, SOUND, STREAMS, SOUND_FRAMES = 2048 };

class Reader final : public IMFSourceReader, public Counted {
  public:
    Reader(Film *film, const FilmFacts &facts, IMFMediaSource *source, IMFSourceReaderCallback *callback) : film_(film), facts_(facts), source_(source), callback_(callback)
    {
        if (facts.picture) streams_.push_back(PICTURES);
        if (facts.sound) streams_.push_back(SOUND);
        for (const int which : streams_) types_[which] = Held<IMFMediaType>(film_type(facts, which == PICTURES), true);
    }
    ~Reader() override { film_close(film_); }
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFSourceReader) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFSourceReader *>(this), more(), S_OK;
    }

    STDMETHODIMP GetStreamSelection(DWORD stream, BOOL *selected) override
    {
        const int which = which_of(stream);
        return which < 0 ? MF_E_INVALIDSTREAMNUMBER : (*selected = selected_[which], S_OK);
    }
    STDMETHODIMP SetStreamSelection(DWORD stream, BOOL selected) override
    {
        const int which = which_of(stream);
        if (stream == MF_SOURCE_READER_ALL_STREAMS) return selected_[PICTURES] = selected_[SOUND] = selected, S_OK;
        return which < 0 ? MF_E_INVALIDSTREAMNUMBER : (selected_[which] = selected, S_OK);
    }
    STDMETHODIMP GetNativeMediaType(DWORD stream, DWORD index, IMFMediaType **type) override
    {
        const int which = which_of(stream);
        *type = nullptr;
        if (which < 0) return MF_E_INVALIDSTREAMNUMBER;
        if (index && index != MF_SOURCE_READER_CURRENT_TYPE_INDEX) return MF_E_NO_MORE_TYPES;
        return *type = film_type(facts_, which == PICTURES), S_OK;
    }
    STDMETHODIMP GetCurrentMediaType(DWORD stream, IMFMediaType **type) override
    {
        const int which = which_of(stream);
        *type = nullptr;
        if (which < 0) return MF_E_INVALIDSTREAMNUMBER;
        auto *copy = new MediaType;
        types_[which].get()->CopyAllItems(copy);
        return *type = copy, S_OK;
    }
    STDMETHODIMP SetCurrentMediaType(DWORD stream, DWORD *, IMFMediaType *type) override;
    STDMETHODIMP SetCurrentPosition(REFGUID, REFPROPVARIANT position) override
    {
        const std::lock_guard<std::mutex> lock(decoding_);
        const auto time = static_cast<LONGLONG>(position.uhVal.QuadPart);
        if (position.vt != 20 && position.vt != 21) return MF_E_INVALIDTYPE; /* VT_I8 */
        film_seek(film_, static_cast<double>(time) / static_cast<double>(SECOND));
        heard_ = std::max<LONGLONG>(time, 0) * FILM_RATE / SECOND;
        ended_[PICTURES] = ended_[SOUND] = false;
        return S_OK;
    }
    STDMETHODIMP ReadSample(DWORD stream, DWORD, DWORD *actual, DWORD *flags, LONGLONG *time, IMFSample **sample) override;
    STDMETHODIMP Flush(DWORD stream) override
    {
        const int which = which_of(stream);
        if (which < 0 && stream != MF_SOURCE_READER_ALL_STREAMS) return MF_E_INVALIDSTREAMNUMBER;
        for (const int each : streams_) if (which < 0 || each == which) ++flushed_[each];
        if (!callback_) return S_OK;
        AddRef();
        work([=] { call(callback_.get(), 4, stream), Release(); });
        return S_OK;
    }
    STDMETHODIMP GetServiceForStream(DWORD stream, REFGUID, REFIID iid, void **object) override
    {
        return stream == MF_SOURCE_READER_MEDIASOURCE && source_ ? static_cast<HRESULT>(call(source_.get(), 0, &iid, object)) : (*object = nullptr, MF_E_UNSUPPORTED_SERVICE);
    }
    STDMETHODIMP GetPresentationAttribute(DWORD stream, REFGUID key, PROPVARIANT *value) override
    {
        Value found;
        if (stream != MF_SOURCE_READER_MEDIASOURCE) {
            const int which = which_of(stream);
            return which < 0 ? MF_E_INVALIDSTREAMNUMBER : MF_E_ATTRIBUTENOTFOUND;
        }
        if (key == MF_PD_DURATION) found.type = MF_ATTRIBUTE_UINT64, found.number = static_cast<UINT64>(in_units(facts_.seconds));
        else if (key == MF_SOURCE_READER_MEDIASOURCE_CHARACTERISTICS) found.number = MFMEDIASOURCE_CAN_SEEK | MFMEDIASOURCE_CAN_PAUSE;
        else return MF_E_ATTRIBUTENOTFOUND;
        return to_variant(found, value);
    }

  private:
    int which_of(DWORD stream) const
    {
        const int which = stream == MF_SOURCE_READER_FIRST_VIDEO_STREAM ? PICTURES : stream == MF_SOURCE_READER_FIRST_AUDIO_STREAM ? SOUND : stream < streams_.size() ? streams_[stream] : -1;
        return std::find(streams_.begin(), streams_.end(), which) == streams_.end() ? -1 : which;
    }
    DWORD number_of(int which) const { return static_cast<DWORD>(std::find(streams_.begin(), streams_.end(), which) - streams_.begin()); }
    double heard_seconds() const { return static_cast<double>(heard_) / FILM_RATE; }
    int next_stream() const; /* for whoever takes any */
    HRESULT read(int which, DWORD *flags, LONGLONG *time, IMFSample **sample);
    IMFSample *next_picture(LONGLONG *time);
    IMFSample *next_sound(LONGLONG *time);

    Film *film_;
    FilmFacts facts_;
    Held<IMFMediaSource> source_;
    Held<IMFSourceReaderCallback> callback_;
    HRESULT problem_ = S_OK; /* why there is no picture or sound, when the film has not ended */
    std::vector<int> streams_; /* by the numbers that the program knows */
    Held<IMFMediaType> types_[STREAMS];
    GUID kind_[STREAMS] = {};
    bool selected_[STREAMS] = {true, true}, ended_[STREAMS] = {}, planes_ = false;
    std::atomic<int> flushed_[STREAMS] = {};
    LONGLONG heard_ = 0; /* frames */
    std::mutex decoding_;
};

STDMETHODIMP Reader::SetCurrentMediaType(DWORD stream, DWORD *, IMFMediaType *type)
{
    const int which = which_of(stream);
    GUID major = {}, kind = {};
    if (which < 0) return MF_E_INVALIDSTREAMNUMBER;
    if (!type || call(type, 10, &MF_MT_MAJOR_TYPE, &major) || call(type, 10, &MF_MT_SUBTYPE, &kind)) return MF_E_INVALIDMEDIATYPE;
    if (major != (which == PICTURES ? MFMediaType_Video : MFMediaType_Audio)) return MF_E_INVALIDMEDIATYPE;
    auto *made = new MediaType;
    Held<IMFMediaType> held(made, true);
    const auto width = static_cast<UINT32>(facts_.width), height = static_cast<UINT32>(facts_.height);
    if (which == PICTURES) {
        const bool planes = kind == MFVideoFormat_NV12 || kind == MFVideoFormat_YV12 || kind == MFVideoFormat_IYUV || kind == MFVideoFormat_I420;
        if (!planes && kind != MFVideoFormat_RGB32 && kind != MFVideoFormat_ARGB32) return MF_E_TOPO_CODEC_NOT_FOUND;
        if (planes && (width % 2 || height % 2)) return MF_E_TOPO_CODEC_NOT_FOUND;
        const std::lock_guard<std::mutex> lock(decoding_);
        if (planes != planes_) {
            if (planes_ || !film_in_planes(film_)) return MF_E_TOPO_CODEC_NOT_FOUND;
            planes_ = true, heard_ = 0;
        }
        describe_picture(made, facts_, kind);
        made->SetUINT32(MF_MT_DEFAULT_STRIDE, planes ? width : width * 4);
        made->SetUINT32(MF_MT_SAMPLE_SIZE, planes ? width * height * 3 / 2 : width * height * 4);
        if (!planes) made->DeleteItem(MF_MT_YUV_MATRIX), made->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, 1);
    } else {
        UINT32 bits = 0, channels = 0, rate = 0;
        if (kind != MFAudioFormat_PCM && kind != MFAudioFormat_Float) return MF_E_TOPO_CODEC_NOT_FOUND;
        if ((!call(type, 7, &MF_MT_AUDIO_NUM_CHANNELS, &channels) && channels != FILM_CHANNELS) || (!call(type, 7, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate) && rate != FILM_RATE)
            || (!call(type, 7, &MF_MT_AUDIO_BITS_PER_SAMPLE, &bits) && bits != (kind == MFAudioFormat_PCM ? 16 : 32))) return MF_E_INVALIDMEDIATYPE;
        describe_sound(made, kind, kind == MFAudioFormat_PCM ? 16 : 32);
    }
    made->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE), made->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, TRUE);
    return types_[which] = held, kind_[which] = kind, S_OK;
}

int Reader::next_stream() const
{
    const bool pictures = facts_.picture && selected_[PICTURES] && !ended_[PICTURES], sound = facts_.sound && selected_[SOUND] && !ended_[SOUND];
    if (pictures && sound) return film_next_picture(film_) <= heard_seconds() ? PICTURES : SOUND;
    return pictures ? PICTURES : sound ? SOUND : streams_.front();
}

void copy_lines(BYTE *to, size_t pitch, const uint8_t *from, int stride, size_t bytes, int lines)
{
    for (int y = 0; y < lines; ++y) memcpy(to + static_cast<size_t>(y) * pitch, from + static_cast<ptrdiff_t>(y) * stride, bytes);
}

IMFSample *Reader::next_picture(LONGLONG *time)
{
    const double due = film_next_picture(film_);
    FilmPicture picture = {};
    if (due < 0 || !film_picture(film_, due, &picture)) return nullptr;
    const auto width = static_cast<size_t>(picture.width), height = static_cast<size_t>(picture.height), light = width * height;
    const bool planes = picture.colors != nullptr;
    IMFMediaBuffer *buffer = make_buffer(planes ? light * 3 / 2 : light * 4, static_cast<LONG>(planes ? width : width * 4));
    BYTE *to = nullptr;
    if (!buffer) return problem_ = E_OUTOFMEMORY, nullptr;
    buffer->Lock(&to, nullptr, nullptr);
    copy_lines(to, planes ? width : width * 4, picture.pixels, picture.stride, planes ? width : width * 4, picture.height);
    if (planes && kind_[PICTURES] == MFVideoFormat_NV12) copy_lines(to + light, width, picture.colors, picture.colors_stride, width, picture.height / 2);
    else if (planes) { /* the blue ones, then the red ones; YV12 has them the other way round */
        BYTE *blue = to + light, *red = blue + light / 4;
        if (kind_[PICTURES] == MFVideoFormat_YV12) std::swap(blue, red);
        for (size_t y = 0; y < height / 2; ++y) {
            const uint8_t *from = picture.colors + y * static_cast<size_t>(picture.colors_stride);
            for (size_t x = 0; x < width / 2; ++x) *blue++ = from[2 * x], *red++ = from[2 * x + 1];
        }
    } else for (size_t i = 3; i < light * 4; i += 4) to[i] = 0xff;
    buffer->SetCurrentLength(static_cast<DWORD>(planes ? light * 3 / 2 : light * 4));
    buffer->Unlock();
    const double after = film_next_picture(film_);
    *time = in_units(due);
    return make_sample(buffer, *time, after > due ? in_units(after) - *time : in_units(facts_.picture_seconds));
}

IMFSample *Reader::next_sound(LONGLONG *time)
{
    int16_t from[SOUND_FRAMES * FILM_CHANNELS];
    const size_t frames = film_sound(film_, from, sizeof from) / (FILM_CHANNELS * sizeof *from), count = frames * FILM_CHANNELS;
    if (!frames) return nullptr;
    const bool real = kind_[SOUND] == MFAudioFormat_Float;
    const size_t size = count * (real ? sizeof(float) : sizeof *from);
    IMFMediaBuffer *buffer = make_buffer(size);
    BYTE *to = nullptr;
    if (!buffer) return problem_ = E_OUTOFMEMORY, nullptr;
    buffer->Lock(&to, nullptr, nullptr);
    if (real) std::transform(from, from + count, reinterpret_cast<float *>(to), [](int16_t v) { return static_cast<float>(v) / 32768.0f; });
    else memcpy(to, from, size);
    buffer->SetCurrentLength(static_cast<DWORD>(size)), buffer->Unlock();
    *time = heard_ * SECOND / FILM_RATE, heard_ += static_cast<LONGLONG>(frames);
    return make_sample(buffer, *time, static_cast<LONGLONG>(frames) * SECOND / FILM_RATE);
}

HRESULT Reader::read(int which, DWORD *flags, LONGLONG *time, IMFSample **sample)
{
    const std::lock_guard<std::mutex> lock(decoding_);
    *flags = 0, *time = 0;
    *sample = ended_[which] ? nullptr : which == PICTURES ? next_picture(time) : next_sound(time);
    if (problem_) return *flags = MF_SOURCE_READERF_ERROR, std::exchange(problem_, S_OK);
    if (!*sample) ended_[which] = true, *flags = MF_SOURCE_READERF_ENDOFSTREAM;
    return S_OK;
}

STDMETHODIMP Reader::ReadSample(DWORD stream, DWORD, DWORD *actual, DWORD *flags, LONGLONG *time, IMFSample **sample)
{
    const int asked = which_of(stream);
    if (asked < 0 && stream != MF_SOURCE_READER_ANY_STREAM) return MF_E_INVALIDSTREAMNUMBER;
    if (asked >= 0 && !selected_[asked]) return MF_E_INVALIDREQUEST;
    if (callback_) {
        if (actual || flags || time || sample) return E_INVALIDARG;
        const int before[STREAMS] = {flushed_[PICTURES], flushed_[SOUND]};
        AddRef();
        work([=, before = std::vector<int>(before, before + STREAMS)] {
            const int which = asked >= 0 ? asked : next_stream();
            if (flushed_[which] == before[static_cast<size_t>(which)]) {
                DWORD marks = 0;
                LONGLONG at = 0;
                IMFSample *made = nullptr;
                const HRESULT result = read(which, &marks, &at, &made);
                if (made) kit_mf_host()->known(made, &IID_IMFSample);
                call(callback_.get(), 3, static_cast<UINT32>(result), number_of(which), marks, at, made);
                if (made) made->Release();
            }
            Release();
        });
        return S_OK;
    }
    if (!flags || !sample) return E_POINTER;
    const int which = asked >= 0 ? asked : next_stream();
    LONGLONG at = 0;
    if (actual) *actual = number_of(which);
    const HRESULT result = read(which, flags, &at, sample);
    if (time) *time = at;
    return result;
}

HRESULT make_reader(const char *path, IMFMediaSource *source, IMFAttributes *attributes, IMFSourceReader **reader)
{
    FilmFacts facts = {};
    IMFSourceReaderCallback *callback = nullptr;
    Film *film = film_open(path, &facts);
    if (!film) return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
    if (attributes) call(attributes, 17, &MF_SOURCE_READER_ASYNC_CALLBACK, &IID_IMFSourceReaderCallback, &callback);
    *reader = new Reader(film, facts, source, callback);
    if (callback) call(callback, 2);
    return S_OK;
}

HRESULT open_reader(IMFByteStream *stream, LPCWSTR url, IMFAttributes *attributes, IMFSourceReader **reader)
{
    IMFMediaSource *source = nullptr;
    if (!reader) return E_POINTER;
    *reader = nullptr;
    HRESULT result = open_source(stream, url, &source);
    if (result) return result;
    result = make_reader(opened_by(source)->path.c_str(), source, attributes, reader);
    return source->Release(), result;
}

}

}

using namespace mf;

HRESULT WINAPI MFCreateSourceReaderFromURL(LPCWSTR url, IMFAttributes *attributes, IMFSourceReader **reader) { return open_reader(nullptr, url, attributes, reader); }
HRESULT WINAPI MFCreateSourceReaderFromByteStream(IMFByteStream *stream, IMFAttributes *attributes, IMFSourceReader **reader) { return stream ? open_reader(stream, nullptr, attributes, reader) : E_POINTER; }
HRESULT WINAPI MFCreateSourceReaderFromMediaSource(IMFMediaSource *source, IMFAttributes *attributes, IMFSourceReader **reader)
{
    if (!source || !reader) return E_POINTER;
    const Opened *opened = opened_by(source);
    return *reader = nullptr, opened ? make_reader(opened->path.c_str(), source, attributes, reader) : MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
}
HRESULT WINAPI MFCreateSinkWriterFromURL(LPCWSTR, IMFByteStream *, IMFAttributes *, IUnknown **writer) { return writer ? *writer = nullptr, E_NOTIMPL : E_POINTER; }
