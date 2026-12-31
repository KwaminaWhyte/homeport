/* Where films come from: files, streams of the program's own, and the source that a resolver makes of them. macOS reads a film from a
 * file, so that a stream is copied to one first; games keep films of a few megabytes in theirs. */
#include "mf.h"

#include "../dshow/film.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <unistd.h>

extern "C" bool rr95_native_path(const char *path, char *out, size_t size);

namespace mf {

static std::string native_path(LPCWSTR url)
{
    char text[4 * MAX_PATH], path[4096];
    if (!url || !WideCharToMultiByte(CP_ACP, 0, url, -1, text, sizeof text, nullptr, nullptr)) return "";
    const char *name = !strncasecmp(text, "file:///", 8) ? text + 8 : !strncasecmp(text, "file://", 7) ? text + 7 : text;
    return rr95_native_path(name, path, sizeof path) ? path : "";
}

namespace {

/* What BeginRead and its like give the callback. */
class Result final : public IMFAsyncResult, public Counted {
  public:
    Result(IUnknown *object, IMFAsyncCallback *callback, IUnknown *state) : callback(callback), object_(object), state_(state) {}
    Held<IMFAsyncCallback> callback;
    ULONG count = 0;
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFAsyncResult) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFAsyncResult *>(this), more(), S_OK;
    }
    STDMETHODIMP GetState(IUnknown **state) override { return state_ ? *state = state_.given(), S_OK : (*state = nullptr, E_POINTER); }
    STDMETHODIMP GetStatus() override { return status_; }
    STDMETHODIMP SetStatus(HRESULT status) override { return status_ = status, S_OK; }
    STDMETHODIMP GetObject(IUnknown **object) override { return object_ ? *object = object_.given(), S_OK : (*object = nullptr, E_POINTER); }
    STDMETHODIMP_(IUnknown *) GetStateNoAddRef() override { return state_.get(); }

  private:
    Held<> object_, state_;
    HRESULT status_ = S_OK;
};

void tell(IMFAsyncResult *result, IMFAsyncCallback *callback)
{
    kit_mf_host()->known(result, &IID_IMFAsyncResult);
    call(callback, 4, result);
}

class FileStream final : public Attributes<IMFAttributes>, public IMFByteStream {
  public:
    FileStream(FILE *file, bool writes) : file_(file), writes_(writes) {}
    ~FileStream() override { Close(); }
    STDMETHODIMP_(ULONG) AddRef() override { return more(); }
    STDMETHODIMP_(ULONG) Release() override { return less(); }
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid == IID_IUnknown || iid == IID_IMFByteStream) *out = static_cast<IMFByteStream *>(this);
        else if (iid == IID_IMFAttributes) *out = static_cast<IMFAttributes *>(this);
        else return *out = nullptr, E_NOINTERFACE;
        return more(), S_OK;
    }
    STDMETHODIMP GetCapabilities(DWORD *capabilities) override { return *capabilities = MFBYTESTREAM_IS_READABLE | MFBYTESTREAM_IS_SEEKABLE | (writes_ ? MFBYTESTREAM_IS_WRITABLE : 0), S_OK; }
    STDMETHODIMP GetLength(QWORD *length) override
    {
        if (!file_) return MF_E_SHUTDOWN;
        const off_t at = ftello(file_);
        fseeko(file_, 0, SEEK_END), *length = static_cast<QWORD>(ftello(file_)), fseeko(file_, at, SEEK_SET);
        return S_OK;
    }
    STDMETHODIMP SetLength(QWORD length) override { return file_ && writes_ && !fflush(file_) && !ftruncate(fileno(file_), static_cast<off_t>(length)) ? S_OK : E_ACCESSDENIED; }
    STDMETHODIMP GetCurrentPosition(QWORD *position) override { return file_ ? *position = static_cast<QWORD>(ftello(file_)), S_OK : MF_E_SHUTDOWN; }
    STDMETHODIMP SetCurrentPosition(QWORD position) override { return file_ && !fseeko(file_, static_cast<off_t>(position), SEEK_SET) ? S_OK : E_INVALIDARG; }
    STDMETHODIMP IsEndOfStream(BOOL *end) override
    {
        QWORD at = 0, length = 0;
        const HRESULT result = GetCurrentPosition(&at);
        return result ? result : (GetLength(&length), *end = at >= length, S_OK);
    }
    STDMETHODIMP Read(BYTE *to, ULONG size, ULONG *got) override
    {
        if (!file_) return MF_E_SHUTDOWN;
        const size_t count = fread(to, 1, size, file_);
        return got ? *got = static_cast<ULONG>(count), S_OK : S_OK;
    }
    STDMETHODIMP Write(const BYTE *from, ULONG size, ULONG *put) override
    {
        if (!file_ || !writes_) return E_ACCESSDENIED;
        const size_t count = fwrite(from, 1, size, file_);
        if (put) *put = static_cast<ULONG>(count);
        return count == size ? S_OK : HRESULT_FROM_WIN32(ERROR_DISK_FULL);
    }
    STDMETHODIMP BeginRead(BYTE *to, ULONG size, IMFAsyncCallback *callback, IUnknown *state) override { return later(callback, state, [=](ULONG *n) { return Read(to, size, n); }); }
    STDMETHODIMP EndRead(IMFAsyncResult *result, ULONG *got) override { return ended(result, got); }
    STDMETHODIMP BeginWrite(const BYTE *from, ULONG size, IMFAsyncCallback *callback, IUnknown *state) override { return later(callback, state, [=](ULONG *n) { return Write(from, size, n); }); }
    STDMETHODIMP EndWrite(IMFAsyncResult *result, ULONG *put) override { return ended(result, put); }
    STDMETHODIMP Seek(MFBYTESTREAM_SEEK_ORIGIN origin, LONGLONG offset, DWORD, QWORD *position) override
    {
        if (!file_ || fseeko(file_, offset, origin == msoBegin ? SEEK_SET : SEEK_CUR)) return E_INVALIDARG;
        return position ? GetCurrentPosition(position) : S_OK;
    }
    STDMETHODIMP Flush() override { return file_ && !fflush(file_) ? S_OK : MF_E_SHUTDOWN; }
    STDMETHODIMP Close() override
    {
        if (file_) fclose(std::exchange(file_, nullptr));
        return S_OK;
    }

  private:
    template <class F> HRESULT later(IMFAsyncCallback *callback, IUnknown *state, F act)
    {
        auto *result = new Result(static_cast<IMFByteStream *>(this), callback, state);
        work([=] { result->SetStatus(act(&result->count)), tell(result, callback), result->Release(); });
        return S_OK;
    }
    static HRESULT ended(IMFAsyncResult *result, ULONG *count)
    {
        if (count) *count = static_cast<Result *>(result)->count;
        return result->GetStatus();
    }
    FILE *file_;
    bool writes_;
};

/* A film as an IMFMediaSource. The reader opens the file itself: nothing here plays. */
class Films final : public IMFMediaSource, public IMFGetService, public Counted {
  public:
    explicit Films(Opened opened, FilmFacts facts) : opened(std::move(opened)), facts(facts) { all().insert(this); }
    ~Films() override
    {
        all().erase(this);
        if (opened.ours) unlink(opened.path.c_str());
    }
    static std::set<IMFMediaSource *> &all() { static auto &films = *new std::set<IMFMediaSource *>; return films; }
    Opened opened;
    FilmFacts facts;
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid == IID_IUnknown || iid == IID_IMFMediaSource || iid == IID_IMFMediaEventGenerator) *out = static_cast<IMFMediaSource *>(this);
        else if (iid == IID_IMFGetService) *out = static_cast<IMFGetService *>(this);
        else return *out = nullptr, E_NOINTERFACE;
        return more(), S_OK;
    }
    STDMETHODIMP GetEvent(DWORD, IMFMediaEvent **) override { return MF_E_NO_EVENTS_AVAILABLE; }
    STDMETHODIMP BeginGetEvent(IMFAsyncCallback *, IUnknown *) override { return S_OK; }
    STDMETHODIMP EndGetEvent(IMFAsyncResult *, IMFMediaEvent **) override { return MF_E_NO_EVENTS_AVAILABLE; }
    STDMETHODIMP QueueEvent(MediaEventType, REFGUID, HRESULT, const PROPVARIANT *) override { return S_OK; }
    STDMETHODIMP GetCharacteristics(DWORD *characteristics) override { return *characteristics = MFMEDIASOURCE_CAN_SEEK | MFMEDIASOURCE_CAN_PAUSE, S_OK; }
    STDMETHODIMP CreatePresentationDescriptor(IMFPresentationDescriptor **descriptor) override;
    STDMETHODIMP Start(IMFPresentationDescriptor *, const GUID *, const PROPVARIANT *) override { return E_NOTIMPL; }
    STDMETHODIMP Stop() override { return S_OK; }
    STDMETHODIMP Pause() override { return S_OK; }
    STDMETHODIMP Shutdown() override { return S_OK; }
    STDMETHODIMP GetService(REFGUID, REFIID, void **object) override { return *object = nullptr, MF_E_UNSUPPORTED_SERVICE; }
};

class Handler final : public IMFMediaTypeHandler, public Counted {
  public:
    explicit Handler(IMFMediaType *type) : type_(type) {}
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFMediaTypeHandler) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFMediaTypeHandler *>(this), more(), S_OK;
    }
    STDMETHODIMP IsMediaTypeSupported(IMFMediaType *type, IMFMediaType **nearest) override
    {
        DWORD flags = 0;
        if (nearest) *nearest = nullptr;
        return !type ? E_POINTER : FAILED(type_.get()->IsEqual(type, &flags)) || !(flags & MF_MEDIATYPE_EQUAL_FORMAT_TYPES) ? MF_E_INVALIDMEDIATYPE : S_OK;
    }
    STDMETHODIMP GetMediaTypeCount(DWORD *count) override { return *count = 1, S_OK; }
    STDMETHODIMP GetMediaTypeByIndex(DWORD index, IMFMediaType **type) override { return index ? MF_E_NO_MORE_TYPES : GetCurrentMediaType(type); }
    STDMETHODIMP SetCurrentMediaType(IMFMediaType *type) override { return IsMediaTypeSupported(type, nullptr); }
    STDMETHODIMP GetCurrentMediaType(IMFMediaType **type) override { return *type = type_.given(), S_OK; }
    STDMETHODIMP GetMajorType(GUID *major) override { return type_.get()->GetMajorType(major); }

  private:
    Held<IMFMediaType> type_;
};

class Stream final : public Attributes<IMFStreamDescriptor> {
  public:
    Stream(DWORD number, IMFMediaType *type) : number_(number), type_(type) {}
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFAttributes && iid != IID_IMFStreamDescriptor) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFStreamDescriptor *>(this), more(), S_OK;
    }
    STDMETHODIMP GetStreamIdentifier(DWORD *identifier) override { return *identifier = number_ + 1, S_OK; }
    STDMETHODIMP GetMediaTypeHandler(IMFMediaTypeHandler **handler) override { return *handler = new Handler(type_.get()), S_OK; }

  private:
    DWORD number_;
    Held<IMFMediaType> type_;
};

class Presentation final : public Attributes<IMFPresentationDescriptor> {
  public:
    std::vector<std::pair<Held<IMFStreamDescriptor>, bool>> streams;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFAttributes && iid != IID_IMFPresentationDescriptor) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFPresentationDescriptor *>(this), more(), S_OK;
    }
    STDMETHODIMP GetStreamDescriptorCount(DWORD *count) override { return *count = static_cast<DWORD>(streams.size()), S_OK; }
    STDMETHODIMP GetStreamDescriptorByIndex(DWORD index, BOOL *selected, IMFStreamDescriptor **descriptor) override
    {
        if (index >= streams.size()) return E_INVALIDARG;
        return *selected = streams[index].second, *descriptor = streams[index].first.given(), S_OK;
    }
    STDMETHODIMP SelectStream(DWORD index) override { return index < streams.size() ? streams[index].second = true, S_OK : E_INVALIDARG; }
    STDMETHODIMP DeselectStream(DWORD index) override { return index < streams.size() ? streams[index].second = false, S_OK : E_INVALIDARG; }
    STDMETHODIMP Clone(IMFPresentationDescriptor **copy) override
    {
        auto *other = new Presentation;
        other->store = store, other->streams = streams;
        return *copy = other, S_OK;
    }
};

STDMETHODIMP Films::CreatePresentationDescriptor(IMFPresentationDescriptor **descriptor)
{
    auto *made = new Presentation;
    made->SetUINT64(MF_PD_DURATION, static_cast<UINT64>(facts.seconds * SECOND));
    DWORD number = 0;
    for (const bool picture : {true, false}) {
        if (!(picture ? facts.picture : facts.sound)) continue;
        IMFMediaType *type = film_type(facts, picture);
        made->streams.emplace_back(Held<IMFStreamDescriptor>(new Stream(number++, type), true), true);
        type->Release();
    }
    return *descriptor = made, S_OK;
}

class Resolver final : public IMFSourceResolver, public Counted {
  public:
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (iid != IID_IUnknown && iid != IID_IMFSourceResolver) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFSourceResolver *>(this), more(), S_OK;
    }
    STDMETHODIMP CreateObjectFromURL(LPCWSTR url, DWORD flags, IPropertyStore *, MF_OBJECT_TYPE *type, IUnknown **object) override { return make(nullptr, url, flags, type, object); }
    STDMETHODIMP CreateObjectFromByteStream(IMFByteStream *stream, LPCWSTR url, DWORD flags, IPropertyStore *, MF_OBJECT_TYPE *type, IUnknown **object) override { return stream ? make(stream, url, flags, type, object) : E_POINTER; }
    STDMETHODIMP BeginCreateObjectFromURL(LPCWSTR url, DWORD flags, IPropertyStore *, IUnknown **, IMFAsyncCallback *callback, IUnknown *state) override { return begin(nullptr, url, flags, callback, state); }
    STDMETHODIMP EndCreateObjectFromURL(IMFAsyncResult *result, MF_OBJECT_TYPE *type, IUnknown **object) override { return end(result, type, object); }
    STDMETHODIMP BeginCreateObjectFromByteStream(IMFByteStream *stream, LPCWSTR url, DWORD flags, IPropertyStore *, IUnknown **, IMFAsyncCallback *callback, IUnknown *state) override { return begin(stream, url, flags, callback, state); }
    STDMETHODIMP EndCreateObjectFromByteStream(IMFAsyncResult *result, MF_OBJECT_TYPE *type, IUnknown **object) override { return end(result, type, object); }
    STDMETHODIMP CancelObjectCreation(IUnknown *) override { return S_OK; }

  private:
    static HRESULT make(IMFByteStream *stream, LPCWSTR url, DWORD flags, MF_OBJECT_TYPE *type, IUnknown **object)
    {
        *object = nullptr;
        if (flags & MF_RESOLUTION_MEDIASOURCE) {
            IMFMediaSource *source = nullptr;
            const HRESULT result = open_source(stream, url, &source);
            if (!result) *type = MF_OBJECT_MEDIASOURCE, *object = source, kit_mf_host()->known(source, &IID_IMFMediaSource);
            return result;
        }
        IMFByteStream *made = nullptr;
        const HRESULT result = stream ? E_INVALIDARG : MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, 0, url, &made);
        if (!result) *type = MF_OBJECT_BYTESTREAM, *object = made, kit_mf_host()->known(made, &IID_IMFByteStream);
        return result;
    }
    HRESULT begin(IMFByteStream *stream, LPCWSTR url, DWORD flags, IMFAsyncCallback *callback, IUnknown *state)
    {
        MF_OBJECT_TYPE type = MF_OBJECT_INVALID;
        IUnknown *object = nullptr;
        const HRESULT status = make(stream, url, flags, &type, &object);
        auto *result = new Result(object, callback, state);
        if (object) object->Release();
        result->count = type, result->SetStatus(status);
        work([=] { tell(result, callback), result->Release(); });
        return S_OK;
    }
    static HRESULT end(IMFAsyncResult *result, MF_OBJECT_TYPE *type, IUnknown **object)
    {
        *object = nullptr;
        if (const HRESULT status = result->GetStatus()) return status;
        return *type = static_cast<MF_OBJECT_TYPE>(static_cast<Result *>(result)->count), result->GetObject(object);
    }
};

/* The rest of a stream in a file of its own, or "". The end of the name tells macOS the kind, and MPEG-4 and QuickTime are one for it. */
std::string copy_of(IMFByteStream *stream)
{
    char name[1024];
    const char *folder = getenv("TMPDIR");
    snprintf(name, sizeof name, "%s/film-XXXXXX.mp4", folder && *folder ? folder : "/tmp");
    const int file = mkstemps(name, 4);
    if (file < 0) return "";
    QWORD length = ~0ull; // a stream may answer a read past its end with an error
    if (static_cast<HRESULT>(call(stream, 4, &length))) length = ~0ull;
    std::vector<BYTE> part(1 << 20);
    bool good = !static_cast<HRESULT>(call(stream, 7, 0));
    ULONG got = 1;
    for (QWORD at = 0; good && got && at < length; at += got) {
        got = 0;
        const auto size = static_cast<ULONG>(std::min<QWORD>(part.size(), length - at));
        good = !static_cast<HRESULT>(call(stream, 9, part.data(), size, &got)) && got <= size && write(file, part.data(), got) == static_cast<ssize_t>(got);
    }
    close(file);
    if (!good) unlink(name);
    return good ? name : "";
}

}

HRESULT open_source(IMFByteStream *stream, LPCWSTR url, IMFMediaSource **out)
{
    Opened opened = {stream ? copy_of(stream) : native_path(url), stream != nullptr};
    if (opened.path.empty()) return stream ? E_FAIL : HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    FilmFacts facts = {};
    Film *film = film_open(opened.path.c_str(), &facts);
    if (film) film_close(film);
    else if (opened.ours) unlink(opened.path.c_str());
    return film ? *out = new Films(std::move(opened), facts), S_OK : MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
}

const Opened *opened_by(IMFMediaSource *source)
{
    return Films::all().count(source) ? &static_cast<Films *>(source)->opened : nullptr; // it may be the program's own
}

}

using namespace mf;

HRESULT WINAPI MFCreateSourceResolver(IMFSourceResolver **out) { return out ? *out = new Resolver, S_OK : E_POINTER; }

HRESULT WINAPI MFCreateFile(MF_FILE_ACCESSMODE access, MF_FILE_OPENMODE open, DWORD, LPCWSTR url, IMFByteStream **out)
{
    const std::string path = native_path(url);
    const bool writes = access != MF_ACCESSMODE_READ, there = !path.empty() && !::access(path.c_str(), F_OK);
    *out = nullptr;
    if (path.empty() || (!there && open == MF_OPENMODE_FAIL_IF_NOT_EXIST)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (there && open == MF_OPENMODE_FAIL_IF_EXIST) return HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
    FILE *file = fopen(path.c_str(), !writes ? "rb" : there && open != MF_OPENMODE_RESET_IF_EXIST ? "r+b" : "w+b");
    if (!file) return E_ACCESSDENIED;
    if (open == MF_OPENMODE_APPEND_IF_EXIST) fseeko(file, 0, SEEK_END);
    auto *stream = new FileStream(file, writes);
    stream->SetString(MF_BYTESTREAM_ORIGIN_NAME, url);
    return *out = stream, S_OK;
}

HRESULT WINAPI MFCreateAsyncResult(IUnknown *object, IMFAsyncCallback *callback, IUnknown *state, IMFAsyncResult **out) { return *out = new Result(object, callback, state), S_OK; }
HRESULT WINAPI MFInvokeCallback(IMFAsyncResult *result)
{
    auto *ours = static_cast<Result *>(result);
    if (!ours || !ours->callback) return E_POINTER;
    ours->AddRef();
    work([=] { tell(ours, ours->callback.get()), ours->Release(); });
    return S_OK;
}
HRESULT WINAPI MFPutWorkItem(DWORD, IMFAsyncCallback *callback, IUnknown *state)
{
    IMFAsyncResult *made = nullptr;
    MFCreateAsyncResult(nullptr, callback, state, &made);
    const HRESULT answer = MFInvokeCallback(made);
    return made->Release(), answer;
}
