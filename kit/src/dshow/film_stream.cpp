// DirectShow's multimedia streaming, as games of around 2000 use it: they open a film, have its sound played, and ask for one
// picture after another on a DirectDraw surface of their own. The graph in film_graph.cpp reads the file and keeps the time.
// Not there: sound on the program's own buffers, streams of the program's own making, and writing.
#include "film_graph.h"

#include <windows.h>
#include <amstream.h>
#include <ddstream.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "../window/clock.h"
#include "../window/kit.h"

namespace {

constexpr double UNITS = 1e7; // STREAM_TIME in a second
#define NOT_HERE(...) override { __VA_ARGS__; return E_NOTIMPL; }

STREAM_TIME units(double seconds) { return std::llround(seconds * UNITS); }

struct Media;

struct MultiStream final : IAMMultiMediaStream {
    ULONG references = 1;
    IGraphBuilder *graph = nullptr;
    bool opened = false, sound = false;
    std::vector<Media *> streams;
    HANDLE ended = CreateEventA(nullptr, TRUE, FALSE, nullptr);

    ~MultiStream();
    HRESULT control(HRESULT (WINAPI IMediaControl::*method)())
    {
        IMediaControl *control = nullptr;
        HRESULT result = graph ? graph->QueryInterface(IID_IMediaControl, reinterpret_cast<void **>(&control)) : MS_E_NOTINIT;
        if (FAILED(result)) return result;
        result = (control->*method)();
        control->Release();
        return result;
    }
    bool running() const
    {
        OAFilterState state = State_Stopped;
        IMediaControl *control = nullptr;
        if (graph && SUCCEEDED(graph->QueryInterface(IID_IMediaControl, reinterpret_cast<void **>(&control)))) control->GetState(0, &state), control->Release();
        return state == State_Running;
    }

    HRESULT WINAPI QueryInterface(REFIID iid, void **object) override
    {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IMultiMediaStream) && !IsEqualGUID(iid, IID_IAMMultiMediaStream)) return E_NOINTERFACE;
        return *object = static_cast<IAMMultiMediaStream *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }

    HRESULT WINAPI GetInformation(DWORD *flags, STREAM_TYPE *type) override
    {
        if (flags) *flags = MMSSF_HASCLOCK | MMSSF_SUPPORTSEEK;
        if (type) *type = STREAMTYPE_READ;
        return S_OK;
    }
    HRESULT WINAPI GetMediaStream(REFMSPID id, IMediaStream **stream) override;
    HRESULT WINAPI EnumMediaStreams(long index, IMediaStream **stream) override;
    HRESULT WINAPI GetState(STREAM_STATE *state) override { return state ? (*state = running() ? STREAMSTATE_RUN : STREAMSTATE_STOP, S_OK) : E_POINTER; }
    HRESULT WINAPI SetState(STREAM_STATE state) override
    {
        if (state != STREAMSTATE_RUN && state != STREAMSTATE_STOP) return E_INVALIDARG;
        if (!opened) return MS_E_NOTINIT;
        if (state == STREAMSTATE_RUN) return control(&IMediaControl::Run);
        return control(&IMediaControl::Stop);
    }
    HRESULT WINAPI GetTime(STREAM_TIME *time) override
    {
        if (!time) return E_POINTER;
        *time = opened ? units(film_graph_time(graph)) : 0;
        return opened && running() ? S_OK : S_FALSE;
    }
    HRESULT WINAPI GetDuration(STREAM_TIME *duration) override
    {
        if (!duration) return E_POINTER;
        *duration = opened ? units(film_graph_facts(graph).seconds) : 0;
        return opened ? S_OK : MS_E_NOTINIT;
    }
    HRESULT WINAPI Seek(STREAM_TIME time) override
    {
        IMediaSeeking *seeking = nullptr;
        if (!opened) return MS_E_NOTINIT;
        HRESULT result = graph->QueryInterface(IID_IMediaSeeking, reinterpret_cast<void **>(&seeking));
        if (FAILED(result)) return result;
        LONGLONG to = time;
        result = seeking->SetPositions(&to, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning);
        seeking->Release();
        ResetEvent(ended);
        return result;
    }
    HRESULT WINAPI GetEndOfStreamEventHandle(HANDLE *event) override { return event ? (*event = ended, S_OK) : E_POINTER; }

    HRESULT WINAPI Initialize(STREAM_TYPE type, DWORD, IGraphBuilder *own) override
    {
        if (type != STREAMTYPE_READ) return MS_E_INVALIDSTREAMTYPE;
        if (graph) return own && own != graph ? MS_E_SOURCEALREADYDEFINED : S_OK;
        if (own) return (graph = own)->AddRef(), S_OK;
        return kit_make_film_graph(&IID_IGraphBuilder, nullptr, reinterpret_cast<void **>(&graph), nullptr);
    }
    HRESULT WINAPI GetFilterGraph(IGraphBuilder **out) override
    {
        if (!out) return E_POINTER;
        if ((*out = graph)) graph->AddRef();
        return S_OK; // with nothing there before Initialize
    }
    HRESULT WINAPI GetFilter(IMediaStreamFilter **filter) NOT_HERE(*filter = nullptr)
    HRESULT WINAPI AddMediaStream(IUnknown *object, const MSPID *id, DWORD flags, IMediaStream **stream) override;
    HRESULT WINAPI OpenFile(LPCWSTR file, DWORD flags) override
    {
        if (!file) return E_POINTER;
        if (opened) return MS_E_SOURCEALREADYDEFINED;
        HRESULT result = Initialize(STREAMTYPE_READ, 0, nullptr);
        if (FAILED(result)) return result;
        film_graph_stream(graph, sound || (flags & AMMSF_RENDERTYPEMASK) == AMMSF_RENDERALLSTREAMS, ended);
        result = graph->RenderFile(file, nullptr);
        if (FAILED(result)) return result;
        opened = true;
        return flags & AMMSF_RUN ? SetState(STREAMSTATE_RUN) : S_OK;
    }
    HRESULT WINAPI OpenMoniker(IBindCtx *, IMoniker *, DWORD) NOT_HERE()
    HRESULT WINAPI Render(DWORD) override { return opened ? S_OK : MS_E_NOTINIT; }
};

// The film's pictures, or its sound. The sound only has a name: the graph plays it.
struct Media final : IDirectDrawMediaStream {
    ULONG references = 1;
    MultiStream *owner; // cleared when that goes first
    const bool pictures;
    IDirectDraw *ddraw = nullptr;
    DDPIXELFORMAT format = {sizeof format, DDPF_RGB, 0, {32}, {0xff0000}, {0xff00}, {0xff}, {0}};

    Media(MultiStream *stream, bool shows) : owner(stream), pictures(shows) {}
    ~Media() { if (ddraw) ddraw->Release(); }

    bool ready() const { return owner && owner->opened && film_graph_facts(owner->graph).picture; }

    HRESULT WINAPI QueryInterface(REFIID iid, void **object) override
    {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IMediaStream) && !(pictures && IsEqualGUID(iid, IID_IDirectDrawMediaStream))) return E_NOINTERFACE;
        return *object = static_cast<IDirectDrawMediaStream *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }

    HRESULT WINAPI GetMultiMediaStream(IMultiMediaStream **stream) override
    {
        if (!stream) return E_POINTER;
        if (!(*stream = owner)) return MS_E_NOSTREAM;
        return owner->AddRef(), S_OK;
    }
    HRESULT WINAPI GetInformation(MSPID *id, STREAM_TYPE *type) override
    {
        if (id) *id = pictures ? MSPID_PrimaryVideo : MSPID_PrimaryAudio;
        if (type) *type = STREAMTYPE_READ;
        return S_OK;
    }
    HRESULT WINAPI SetSameFormat(IMediaStream *, DWORD) NOT_HERE()
    HRESULT WINAPI AllocateSample(DWORD flags, IStreamSample **sample) override
    {
        IDirectDrawStreamSample *made = nullptr;
        HRESULT result = sample ? CreateSample(nullptr, nullptr, flags, &made) : E_POINTER;
        if (sample) *sample = made;
        return result;
    }
    HRESULT WINAPI CreateSharedSample(IStreamSample *, DWORD, IStreamSample **) NOT_HERE()
    HRESULT WINAPI SendEndOfStream(DWORD) override { return S_OK; } // a stream that is read has its own end

    HRESULT WINAPI GetFormat(DDSURFACEDESC *current, IDirectDrawPalette **palette, DDSURFACEDESC *desired, DWORD *flags) override
    {
        if (!ready()) return MS_E_NOSTREAM;
        if (palette) *palette = nullptr;
        if (flags) *flags = 0;
        const FilmFacts &facts = film_graph_facts(owner->graph);
        for (DDSURFACEDESC *desc : {current, desired}) {
            if (!desc) continue;
            if (desc->dwSize != sizeof *desc) return E_INVALIDARG;
            *desc = {};
            desc->dwSize = sizeof *desc, desc->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
            desc->dwWidth = static_cast<DWORD>(facts.width), desc->dwHeight = static_cast<DWORD>(facts.height);
            desc->ddpfPixelFormat = format, desc->ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        }
        return S_OK;
    }
    HRESULT WINAPI SetFormat(const DDSURFACEDESC *desc, IDirectDrawPalette *) override
    {
        if (!desc) return E_POINTER;
        if (!(desc->dwFlags & DDSD_PIXELFORMAT)) return S_OK;
        const DDPIXELFORMAT &wanted = desc->ddpfPixelFormat;
        if (!(wanted.dwFlags & DDPF_RGB) || wanted.dwRGBBitCount < 16 || wanted.dwFlags & (DDPF_PALETTEINDEXED4 | DDPF_PALETTEINDEXED8)) return DDERR_INVALIDPIXELFORMAT;
        return format = wanted, S_OK;
    }
    HRESULT WINAPI GetDirectDraw(IDirectDraw **out) override
    {
        if (!out) return E_POINTER;
        if ((*out = ddraw)) ddraw->AddRef();
        return S_OK;
    }
    HRESULT WINAPI SetDirectDraw(IDirectDraw *own) override
    {
        if (own) own->AddRef();
        if (ddraw) ddraw->Release();
        return ddraw = own, S_OK;
    }
    HRESULT WINAPI CreateSample(IDirectDrawSurface *surface, const RECT *rect, DWORD flags, IDirectDrawStreamSample **sample) override;
    HRESULT WINAPI GetTimePerFrame(STREAM_TIME *time) override
    {
        if (!time) return E_POINTER;
        return ready() ? (*time = units(film_graph_facts(owner->graph).picture_seconds), S_OK) : MS_E_NOSTREAM;
    }
};

// Puts an 8-bit color part where the mask has its place.
DWORD placed(DWORD part, DWORD mask)
{
    if (!mask) return 0;
    int low = __builtin_ctz(mask), bits = __builtin_popcount(mask);
    return (bits >= 8 ? part << (low + bits - 8) : part >> (8 - bits) << low) & mask;
}

struct Sample final : IDirectDrawStreamSample {
    ULONG references = 1;
    Media *media;
    IDirectDrawSurface *surface;
    RECT place;
    HRESULT state = S_OK;
    double start = 0, end = 0;
    bool continuous = false;
    HANDLE told = nullptr;
    Sample *next;

    static Sample *first; // those that wait for a picture are moved on with the films
    static Uint64 (*films)();

    Sample(Media *from, IDirectDrawSurface *to, const RECT &rect) : media(from), surface(to), place(rect), next(first)
    {
        media->AddRef(), surface->AddRef();
        first = this;
        if (kit_film_step != step_all) films = kit_film_step, kit_film_step = step_all;
    }
    ~Sample()
    {
        for (Sample **at = &first; *at; at = &(*at)->next) if (*at == this) { *at = next; break; }
        surface->Release(), media->Release();
    }

    static Uint64 step_all()
    {
        Uint64 due = films ? films() : 250;
        for (Sample *at = first; at; at = at->next) if (at->state == MS_S_PENDING) at->step(), due = std::min<Uint64>(due, 1);
        return due;
    }
    // One picture, once its time has come. A program that is late gets the newest and not each one that it missed.
    void step()
    {
        if (!media->ready()) return finish(MS_E_NOSTREAM);
        if (!media->owner->running()) return;
        IGraphBuilder *graph = media->owner->graph;
        double due = film_graph_next(graph), now = film_graph_time(graph);
        if (due < 0) return finish(MS_S_ENDOFSTREAM);
        if (due > now) return;
        FilmPicture picture;
        if (!film_graph_picture(graph, now, &picture)) return;
        start = due, end = due + film_graph_facts(graph).picture_seconds;
        finish(draw(picture));
        if (continuous && state == S_OK) state = MS_S_PENDING;
    }
    void finish(HRESULT result)
    {
        state = result;
        if (told) SetEvent(told);
    }
    HRESULT draw(const FilmPicture &picture)
    {
        DDSURFACEDESC desc = {};
        desc.dwSize = sizeof desc;
        HRESULT result = surface->Lock(&place, &desc, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr);
        if (FAILED(result)) return result;
        const DDPIXELFORMAT &format = desc.ddpfPixelFormat;
        const DWORD bytes = format.dwRGBBitCount / 8;
        const int width = place.right - place.left, height = place.bottom - place.top;
        if (!(format.dwFlags & DDPF_RGB) || bytes < 2 || bytes > 4) result = DDERR_INVALIDPIXELFORMAT;
        DWORD red[256], green[256], blue[256];
        for (DWORD i = 0; i < 256; ++i) red[i] = placed(i, format.dwRBitMask), green[i] = placed(i, format.dwGBitMask), blue[i] = placed(i, format.dwBBitMask);
        const DWORD solid = format.dwFlags & DDPF_ALPHAPIXELS ? format.dwRGBAlphaBitMask : 0;
        for (int y = 0; y < height && SUCCEEDED(result); ++y) {
            const uint8_t *in = picture.pixels + static_cast<ptrdiff_t>(y * picture.height / height) * picture.stride;
            uint8_t *out = static_cast<uint8_t *>(desc.lpSurface) + static_cast<ptrdiff_t>(y) * desc.lPitch;
            for (int x = 0; x < width; ++x, out += bytes) {
                const uint8_t *from = in + x * picture.width / width * 4;
                DWORD pixel = blue[from[0]] | green[from[1]] | red[from[2]] | solid;
                std::memcpy(out, &pixel, bytes);
            }
        }
        surface->Unlock(nullptr);
        return result;
    }

    HRESULT WINAPI QueryInterface(REFIID iid, void **object) override
    {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (!IsEqualGUID(iid, IID_IUnknown) && !IsEqualGUID(iid, IID_IStreamSample) && !IsEqualGUID(iid, IID_IDirectDrawStreamSample)) return E_NOINTERFACE;
        return *object = static_cast<IDirectDrawStreamSample *>(this), ++references, S_OK;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT WINAPI GetMediaStream(IMediaStream **stream) override { return stream ? (*stream = media, media->AddRef(), S_OK) : E_POINTER; }
    HRESULT WINAPI GetSampleTimes(STREAM_TIME *from, STREAM_TIME *to, STREAM_TIME *current) override
    {
        if (from) *from = units(start);
        if (to) *to = units(end);
        if (current) *current = media->ready() ? units(film_graph_time(media->owner->graph)) : 0;
        return S_OK;
    }
    HRESULT WINAPI SetSampleTimes(const STREAM_TIME *, const STREAM_TIME *) NOT_HERE() // for writing
    HRESULT WINAPI Update(DWORD flags, HANDLE event, PAPCFUNC callback, DWORD_PTR) override
    {
        if (callback) return E_NOTIMPL;
        if (state == MS_S_PENDING) return MS_E_BUSY;
        if (!media->ready()) return MS_E_NOSTREAM;
        if (film_graph_next(media->owner->graph) < 0) return state = MS_S_ENDOFSTREAM;
        const bool wait = !event && !(flags & (SSUPDATE_ASYNC | SSUPDATE_CONTINUOUS));
        if (wait && !media->owner->running()) return MS_E_NOTRUNNING;
        continuous = flags & SSUPDATE_CONTINUOUS, told = event, state = MS_S_PENDING;
        step();
        return wait ? CompletionStatus(COMPSTAT_WAIT, INFINITE) : state;
    }
    HRESULT WINAPI CompletionStatus(DWORD flags, DWORD milliseconds) override
    {
        const Uint64 from = kit_ticks();
        if (flags & (COMPSTAT_NOUPDATEOK | COMPSTAT_ABORT)) continuous = false;
        while (state == MS_S_PENDING && flags & COMPSTAT_WAIT && media->ready() && media->owner->running()) {
            kit_pump(); // this sample moves on in there
            if (state != MS_S_PENDING || (milliseconds != INFINITE && kit_ticks() - from >= milliseconds)) break;
            Sleep(1);
        }
        if (state == MS_S_PENDING && flags & (COMPSTAT_NOUPDATEOK | COMPSTAT_ABORT)) finish(MS_S_NOUPDATE);
        return state;
    }
    HRESULT WINAPI GetSurface(IDirectDrawSurface **out, RECT *rect) override
    {
        if (rect) *rect = place;
        if (out) *out = surface, surface->AddRef();
        return S_OK;
    }
    HRESULT WINAPI SetRect(const RECT *rect) override
    {
        if (!rect) return E_POINTER;
        if (state == MS_S_PENDING) return MS_E_BUSY;
        return place = *rect, S_OK;
    }
};
Sample *Sample::first;
Uint64 (*Sample::films)();

HRESULT WINAPI Media::CreateSample(IDirectDrawSurface *surface, const RECT *rect, DWORD, IDirectDrawStreamSample **sample)
{
    if (!sample) return E_POINTER;
    *sample = nullptr;
    if (!ready() || !pictures) return MS_E_NOSTREAM;
    const FilmFacts &facts = film_graph_facts(owner->graph);
    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    IDirectDrawSurface *made = nullptr;
    if (!surface) {
        if (!ddraw) return MS_E_SAMPLEALLOC;
        desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
        desc.dwWidth = static_cast<DWORD>(facts.width), desc.dwHeight = static_cast<DWORD>(facts.height);
        desc.ddpfPixelFormat = format, desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        HRESULT result = ddraw->CreateSurface(&desc, &made, nullptr);
        if (FAILED(result)) return result;
        surface = made;
    } else if (HRESULT result = surface->GetSurfaceDesc(&desc); FAILED(result)) return result;
    RECT all = {0, 0, static_cast<LONG>(desc.dwWidth), static_cast<LONG>(desc.dwHeight)};
    const bool fits = !rect || (rect->left >= 0 && rect->top >= 0 && rect->right <= all.right && rect->bottom <= all.bottom && rect->right > rect->left && rect->bottom > rect->top);
    if (fits) *sample = new Sample(this, surface, rect ? *rect : all);
    if (made) made->Release();
    return fits ? S_OK : E_INVALIDARG;
}

MultiStream::~MultiStream()
{
    for (Media *stream : streams) stream->owner = nullptr, stream->Release();
    if (opened) control(&IMediaControl::Stop);
    if (graph) film_graph_stream(graph, sound, nullptr), graph->Release();
    CloseHandle(ended);
}
HRESULT WINAPI MultiStream::GetMediaStream(REFMSPID id, IMediaStream **stream)
{
    if (!stream) return E_POINTER;
    for (Media *one : streams) if (IsEqualGUID(id, one->pictures ? MSPID_PrimaryVideo : MSPID_PrimaryAudio)) return *stream = one, one->AddRef(), S_OK;
    return *stream = nullptr, MS_E_NOSTREAM;
}
HRESULT WINAPI MultiStream::EnumMediaStreams(long index, IMediaStream **stream)
{
    if (!stream) return E_POINTER;
    *stream = nullptr;
    if (index < 0 || static_cast<size_t>(index) >= streams.size()) return S_FALSE;
    return *stream = streams[static_cast<size_t>(index)], streams[static_cast<size_t>(index)]->AddRef(), S_OK;
}
HRESULT WINAPI MultiStream::AddMediaStream(IUnknown *object, const MSPID *id, DWORD flags, IMediaStream **stream)
{
    if (stream) *stream = nullptr;
    if (!id) return E_POINTER;
    if (opened) return MS_E_SOURCEALREADYDEFINED;
    const bool shows = IsEqualGUID(*id, MSPID_PrimaryVideo);
    if (!shows && !IsEqualGUID(*id, MSPID_PrimaryAudio)) return MS_E_PURPOSEID;
    if (!shows) { // the graph plays it; the program's own sound buffers are not filled
        if (!(flags & AMMSF_ADDDEFAULTRENDERER)) return E_NOTIMPL;
        return stream ? E_INVALIDARG : (sound = true, S_OK);
    }
    if (flags & AMMSF_ADDDEFAULTRENDERER) return E_NOTIMPL;
    Media *made = new Media(this, true);
    if (object && FAILED(object->QueryInterface(IID_IDirectDraw, reinterpret_cast<void **>(&made->ddraw)))) made->ddraw = nullptr;
    streams.push_back(made);
    if (stream) *stream = made, made->AddRef();
    return S_OK;
}

} // namespace

extern "C" HRESULT kit_make_film_stream(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    MultiStream *stream = new MultiStream;
    HRESULT result = stream->QueryInterface(*iid, out);
    stream->Release();
    if (type) *type = "IAMMultiMediaStream";
    return result;
}
