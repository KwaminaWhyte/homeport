// DirectShow's filter graph, as games use it: it plays one film file into their window and tells them when it is over.
// A filter that the program wrote itself and added before it opened the film gets the pictures, and the window does not. There are no
// other filters to look at or connect. Calls that need them say E_NOTIMPL.
#include "film.h"
#include "film_feed.h"
#include "film_graph.h"

#include <windows.h>
#include <dshow.h>
#include <oleauto.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <memory>
#include <utility>
#include <vector>

#include "../window/clock.h"
#include "../window/kit.h"
#include "../window/sound_shared.h"
extern "C" bool rr95_native_path(const char *path, char *out, size_t size);
extern "C" SDL_Window *kit_shown(void);

namespace {

constexpr double UNITS = 1e7; // of IMediaSeeking, in a second
#define NOT_HERE(...) override { __VA_ARGS__; return E_NOTIMPL; }

struct Event { LONG code; LONG_PTR one, two; };

struct Graph final : IGraphBuilder, IMediaControl, IMediaEventEx, IMediaSeeking, IMediaPosition, IVideoWindow, IBasicVideo, IBasicAudio, IMediaEventSink {
    ULONG references = 1;
    Film *film = nullptr;
    FilmFacts facts = {};
    OAFilterState state = State_Stopped;
    double from = 0, rate = 1; // the place at the moment `since`
    Uint64 since = 0;
    bool over = false, sound_over = false, shown = false;
    double stop_at = -1; // where the program lets it end; below 0: at its end
    double sound_at = 0; // the place of the sound that is read next
    void (*at_end)(void *) = nullptr;
    void *at_end_user = nullptr;
    bool streamed = false, muted = false; // a stream takes the pictures; nobody asked for the sound
    HANDLE ended = nullptr;               // the stream's, set at the end
    SDL_AudioStream *stream = nullptr;
    LONG volume = 0, balance = 0;
    std::deque<Event> events;
    HANDLE ready = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    HWND told = nullptr, owner = nullptr, drain = nullptr;
    UINT message = 0;
    LONG_PTR data = 0;
    LONG flags = 0, visible = OATRUE, auto_show = OATRUE, style = 0, ex_style = 0, border = 0, full_screen = OAFALSE, window_state = SW_SHOW, hidden_cursor = OAFALSE;
    RECT place = {}; // left, top, and beyond them right and bottom
    bool placed = false;
    std::vector<uint8_t> last; // the newest picture, for a --shot and for repainting
    FilmPicture picture = {};
    Graph *next;

    struct Own { IBaseFilter *filter; std::vector<WCHAR> name; };
    std::vector<Own> filters; // the program's
    std::unique_ptr<FilmFeed> feed; // to one of them

    static Graph *first;

    Graph() : next(first) { first = this, kit_film_step = step_all, kit_film_shot = shot; }
    ~Graph()
    {
        for (Graph **at = &first; *at; at = &(*at)->next) if (*at == this) { *at = next; break; }
        shut();
        while (!filters.empty()) RemoveFilter(filters.back().filter);
        CloseHandle(ready);
    }

    void shut()
    {
        hide();
        for (const Own &own : filters) own.filter->Stop();
        feed = nullptr;
        kit_sound_end(stream);
        film_close(film);
        stream = nullptr, film = nullptr, facts = {}, state = State_Stopped, from = sound_at = 0, stop_at = -1, over = sound_over = false, picture = {};
    }

    // -- Time, sound and pictures

    double position() const
    {
        // A stream's clock goes on after its last picture, as programs that count time by it expect.
        double at = state == State_Running && (!over || streamed) ? from + static_cast<double>(kit_ticks() - since) / 1000 * rate : from;
        return facts.seconds > 0 && !streamed ? std::min(at, end()) : at;
    }
    double end() const { return stop_at >= 0 ? std::min(stop_at, facts.seconds) : facts.seconds; }
    void mark(double at) { from = at, since = kit_ticks(); }

    void open_sound()
    {
        SDL_AudioSpec spec = {SDL_AUDIO_S16LE, FILM_CHANNELS, FILM_RATE};
        if (!facts.sound || muted || !kit_sound_there() || !(stream = SDL_CreateAudioStream(&spec, nullptr))) return;
        loudness();
        if (!kit_sound_play(stream)) kit_sound_end(stream), stream = nullptr;
    }
    void loudness() { if (stream) SDL_SetAudioStreamGain(stream, volume <= -10000 ? 0 : std::pow(10.0f, static_cast<float>(volume) / 2000)); }
    void feed_sound()
    {
        constexpr int ahead = FILM_RATE * FILM_CHANNELS * 2 / 3; // a third of a second, for a game that is busy for a while
        while (stream && !sound_over && SDL_GetAudioStreamQueued(stream) < ahead) {
            char part[16384];
            size_t got = film_sound(film, part, sizeof part);
            if (stop_at >= 0) { // no sound of what comes after it
                const double left = std::max(0.0, std::round((stop_at - sound_at) * FILM_RATE)) * FILM_CHANNELS * 2;
                if (static_cast<double>(got) > left) got = static_cast<size_t>(left);
            }
            sound_at += static_cast<double>(got) / (FILM_CHANNELS * 2) / FILM_RATE;
            if (got) SDL_PutAudioStreamData(stream, part, static_cast<int>(got));
            else sound_over = true, SDL_FlushAudioStream(stream);
        }
    }

    // Returns the milliseconds until something is due.
    Uint64 step()
    {
        if (!film || state != State_Running || over) return 250;
        feed_sound();
        double now = position();
        FilmPicture newer;
        const bool shows = facts.picture && !streamed;
        if (feed) {
            if (!feed->ready()) return 1;
            if (film_picture(film, now, &newer)) feed->picture(newer, now, std::max(now, film_next_picture(film)));
            if (!film || state != State_Running) return 250; // the filter may do anything meanwhile
        } else if (shows && film_picture(film, now, &newer)) keep(newer), show();
        double due = shows ? film_next_picture(film) : -1, end = this->end();
        if (due < 0 || (stop_at >= 0 && due >= stop_at)) {
            due = end;
            // The length in some files is a guess: the end is there when nothing is left to show or to hear.
            // Test time runs ahead of the sound, so there the length alone counts.
            if (now >= end && (!stream || sound_over || kit_clock_is_virtual())) return finish(), 0;
            if (now >= end) return 10;
        }
        return static_cast<Uint64>(std::max(1.0, std::ceil((due - now) * 1000 / rate)));
    }
    void finish()
    {
        if (!streamed) from = end();
        over = true;
        if (feed) feed->end();
        if (ended) SetEvent(ended);
        if (at_end) at_end(at_end_user); // it may start the film again
        else tell({EC_COMPLETE, S_OK, 0});
    }
    void tell(Event event)
    {
        events.push_back(event);
        SetEvent(ready);
        if (told && !flags) PostMessageA(told, message, 0, data);
    }

    void keep(const FilmPicture &from_film)
    {
        last.resize(static_cast<size_t>(from_film.width) * 4 * static_cast<size_t>(from_film.height));
        for (int y = 0; y < from_film.height; ++y)
            std::memcpy(&last[static_cast<size_t>(y) * static_cast<size_t>(from_film.width) * 4], from_film.pixels + y * from_film.stride, static_cast<size_t>(from_film.width) * 4);
        picture = {last.data(), from_film.width, from_film.height, from_film.width * 4, nullptr, 0};
    }
    HWND target() const { return owner ? owner : kit_first_window(); }
    // In the owner's client area. A film that was given no place fills it, as far as its shape allows.
    RECT area() const
    {
        RECT all = {};
        GetClientRect(target(), &all);
        if (placed && full_screen == OAFALSE) return place;
        if (!facts.picture) return all;
        double scale = std::min(double(all.right) / facts.width, double(all.bottom) / facts.height);
        int width = static_cast<int>(std::lround(facts.width * scale)), height = static_cast<int>(std::lround(facts.height * scale));
        int left = (all.right - width) / 2, top = (all.bottom - height) / 2;
        return {left, top, left + width, top + height};
    }
    void show()
    {
        if (!picture.pixels || !visible || !target()) return;
        RECT to = area(), all = {};
        GetClientRect(target(), &all);
        if (all.right <= 0 || all.bottom <= 0) return;
        shown = true;
        if (kit_draws_directly()) { // Direct3D has the window: the film goes over it
            if (HWND whole = kit_first_window(); whole && whole != target()) { // a window in it
                POINT corner = {0, 0};
                ClientToScreen(target(), &corner), ScreenToClient(whole, &corner);
                OffsetRect(&to, corner.x, corner.y);
                GetClientRect(whole, &all);
            }
            double across = all.right, down = all.bottom;
            void *window = SDL_GetPointerProperty(SDL_GetWindowProperties(kit_shown()), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
            if (window) film_show(window, &picture, to.left / across, to.top / down, (to.right - to.left) / across, (to.bottom - to.top) / down);
            return;
        }
        BITMAPINFO info = {};
        info.bmiHeader = {sizeof info.bmiHeader, picture.width, -picture.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void *bits = nullptr;
        HDC dc = GetDC(target()), from_film = CreateCompatibleDC(dc);
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap && bits) {
            std::memcpy(bits, picture.pixels, last.size());
            HGDIOBJ before = SelectObject(from_film, bitmap);
            StretchBlt(dc, to.left, to.top, to.right - to.left, to.bottom - to.top, from_film, 0, 0, picture.width, picture.height, SRCCOPY);
            SelectObject(from_film, before);
        }
        if (bitmap) DeleteObject(bitmap);
        DeleteDC(from_film);
        ReleaseDC(target(), dc);
    }
    void hide()
    {
        if (!shown) return;
        shown = false;
        if (kit_draws_directly()) film_show(nullptr, nullptr, 0, 0, 0, 0);
        else if (target()) InvalidateRect(target(), nullptr, TRUE);
    }

    static Uint64 step_all()
    {
        Uint64 due = 250;
        for (Graph *at = first; at; at = at->next) due = std::min(due, at->step());
        return due;
    }
    static bool shot(const char *file) // while a film covers what Direct3D drew
    {
        for (Graph *at = first; at; at = at->next) {
            if (!at->shown || !at->picture.pixels || !kit_draws_directly()) continue;
            SDL_Surface *surface = SDL_CreateSurfaceFrom(at->picture.width, at->picture.height, SDL_PIXELFORMAT_XRGB8888, at->last.data(), at->picture.stride);
            if (surface) SDL_SavePNG(surface, file);
            SDL_DestroySurface(surface);
            return true;
        }
        return false;
    }

    // -- IUnknown and IDispatch

    HRESULT WINAPI QueryInterface(REFIID iid, void **object) override
    {
        if (!object) return E_POINTER;
        const struct { const GUID *iid; void *as; } known[] = {
            {&IID_IUnknown, static_cast<IGraphBuilder *>(this)}, {&IID_IFilterGraph, static_cast<IGraphBuilder *>(this)}, {&IID_IGraphBuilder, static_cast<IGraphBuilder *>(this)},
            {&IID_IMediaControl, static_cast<IMediaControl *>(this)}, {&IID_IMediaEvent, static_cast<IMediaEventEx *>(this)}, {&IID_IMediaEventEx, static_cast<IMediaEventEx *>(this)},
            {&IID_IMediaSeeking, static_cast<IMediaSeeking *>(this)}, {&IID_IMediaPosition, static_cast<IMediaPosition *>(this)}, {&IID_IVideoWindow, static_cast<IVideoWindow *>(this)},
            {&IID_IBasicVideo, static_cast<IBasicVideo *>(this)}, {&IID_IBasicAudio, static_cast<IBasicAudio *>(this)}, {&IID_IMediaEventSink, static_cast<IMediaEventSink *>(this)}};
        *object = nullptr;
        for (const auto &one : known) if (IsEqualGUID(*one.iid, iid)) return *object = one.as, ++references, S_OK;
        return E_NOINTERFACE;
    }
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT WINAPI GetTypeInfoCount(UINT *count) override { return *count = 0, S_OK; }
    HRESULT WINAPI GetTypeInfo(UINT, LCID, ITypeInfo **) NOT_HERE()
    HRESULT WINAPI GetIDsOfNames(REFIID, LPWSTR *, UINT, LCID, LONG *) NOT_HERE()
    HRESULT WINAPI Invoke(LONG, REFIID, LCID, WORD, void *, void *, void *, UINT *) NOT_HERE()

    // -- IGraphBuilder

    HRESULT WINAPI AddFilter(IBaseFilter *filter, LPCWSTR name) override
    {
        if (!filter) return E_POINTER;
        for (const Own &own : filters) if (own.filter == filter) return VFW_E_DUPLICATE_NAME;
        std::vector<WCHAR> kept;
        for (LPCWSTR at = name; at && *at; ++at) kept.push_back(*at);
        kept.push_back(0);
        filter->AddRef();
        const HRESULT result = filter->JoinFilterGraph(static_cast<IGraphBuilder *>(this), kept.data());
        if (FAILED(result)) return filter->Release(), result;
        filters.push_back({filter, std::move(kept)});
        return S_OK;
    }
    HRESULT WINAPI RemoveFilter(IBaseFilter *filter) override
    {
        if (!filter) return E_POINTER;
        for (size_t i = 0; i < filters.size(); ++i) {
            if (filters[i].filter != filter) continue;
            filters.erase(filters.begin() + static_cast<ptrdiff_t>(i));
            filter->Stop();
            if (feed && feed->filter() == filter) feed = nullptr;
            filter->JoinFilterGraph(nullptr, nullptr);
            return filter->Release(), S_OK;
        }
        return VFW_E_NOT_FOUND;
    }
    HRESULT WINAPI EnumFilters(IEnumFilters **out) NOT_HERE(*out = nullptr)
    HRESULT WINAPI FindFilterByName(LPCWSTR name, IBaseFilter **out) override
    {
        if (!out || !name) return E_POINTER;
        for (const Own &own : filters) if (!lstrcmpW(own.name.data(), name)) return own.filter->AddRef(), *out = own.filter, S_OK;
        return *out = nullptr, VFW_E_NOT_FOUND;
    }
    HRESULT WINAPI ConnectDirect(IPin *, IPin *, const void *) NOT_HERE()
    HRESULT WINAPI Reconnect(IPin *) NOT_HERE()
    HRESULT WINAPI Disconnect(IPin *) NOT_HERE()
    HRESULT WINAPI SetDefaultSyncSource() override { return S_OK; }
    HRESULT WINAPI Connect(IPin *, IPin *) NOT_HERE()
    HRESULT WINAPI Render(IPin *) NOT_HERE()
    HRESULT WINAPI AddSourceFilter(LPCWSTR, LPCWSTR, IBaseFilter **out) NOT_HERE(*out = nullptr)
    HRESULT WINAPI SetLogFile(DWORD_PTR) override { return S_OK; }
    HRESULT WINAPI Abort() override { return S_OK; }
    HRESULT WINAPI ShouldOperationContinue() override { return S_OK; }
    HRESULT WINAPI RenderFile(LPCWSTR file, LPCWSTR) override
    {
        if (!file) return E_POINTER;
        if (film) return VFW_E_CANNOT_RENDER; // one film for each graph
        char name[MAX_PATH * 2] = "", native[4096];
        WideCharToMultiByte(CP_ACP, 0, file, -1, name, sizeof name, nullptr, nullptr);
        if (GetFileAttributesA(name) == INVALID_FILE_ATTRIBUTES || !rr95_native_path(name, native, sizeof native)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        film = film_open(native, &facts);
        kit_trace("film", "%s: %dx%d, %.2f seconds, %s", name, facts.width, facts.height, facts.seconds, !film ? "cannot be read" : facts.sound ? "with sound" : "silent");
        if (!film) return VFW_E_CANNOT_RENDER;
        for (size_t i = 0; i < filters.size() && facts.picture && !streamed && !feed; ++i) feed = FilmFeed::to(filters[i].filter, facts);
        open_sound();
        return S_OK;
    }

    // -- IMediaControl

    HRESULT WINAPI Run() override
    {
        if (!film) return VFW_E_NOT_CONNECTED;
        if (state == State_Running) return S_OK;
        if (over) go(streamed || from >= facts.seconds ? 0 : from), jump();
        for (const Own &own : filters) if (HRESULT result = own.filter->Run(0); FAILED(result)) return result;
        mark(from), state = State_Running;
        feed_sound();
        if (stream) SDL_ResumeAudioStreamDevice(stream);
        step();
        return S_OK;
    }
    HRESULT WINAPI Pause() override
    {
        if (!film) return VFW_E_NOT_CONNECTED;
        mark(position()), state = State_Paused;
        hold();
        for (const Own &own : filters) if (HRESULT result = own.filter->Pause(); FAILED(result)) return result;
        show_place();
        return S_OK;
    }
    HRESULT WINAPI Stop() override
    {
        mark(position()), state = State_Stopped;
        hold();
        for (const Own &own : filters) own.filter->Stop();
        hide(); // Windows leaves the last picture there; a game that forgets the window would never be seen again here
        return S_OK;
    }
    // A paused film shows where it is: the picture that comes first from there, also when it is due a little later.
    void show_place()
    {
        FilmPicture newer;
        if (facts.picture && !streamed && !feed && film_picture(film, std::max(from, film_next_picture(film)), &newer)) keep(newer), show();
    }
    // Sound that is queued but not heard yet comes again when the film goes on.
    void hold() { if (film && !over) go(from); else if (stream) SDL_ClearAudioStream(stream); }
    void jump() { if (feed) feed->flush(from, facts.seconds); } // what the filter got before is not to be shown any more
    void go(double to)
    {
        if (stream) SDL_ClearAudioStream(stream);
        film_seek(film, to), sound_at = to;
        over = sound_over = false;
        mark(to);
        if (state == State_Running) feed_sound();
    }
    HRESULT WINAPI GetState(LONG, OAFilterState *out) override { return *out = state, S_OK; }
    HRESULT WINAPI RenderFile(BSTR file) override { return RenderFile(static_cast<LPCWSTR>(file), nullptr); }
    HRESULT WINAPI AddSourceFilter(BSTR, IUnknown **out) NOT_HERE(*out = nullptr)
    HRESULT WINAPI get_FilterCollection(IUnknown **out) NOT_HERE(*out = nullptr)
    HRESULT WINAPI get_RegFilterCollection(IUnknown **out) NOT_HERE(*out = nullptr)
    HRESULT WINAPI StopWhenReady() override { return Stop(); }

    // -- IMediaEventEx

    HRESULT WINAPI GetEventHandle(OAEVENT *out) override { return *out = reinterpret_cast<OAEVENT>(ready), S_OK; }
    bool wait_for(LONG ms, bool (*done)(const Graph *))
    {
        Uint64 start = kit_ticks();
        while (!done(this)) {
            kit_pump(); // films move on in there
            if (done(this)) break;
            Uint64 gone = kit_ticks() - start;
            if (ms != static_cast<LONG>(INFINITE) && gone >= static_cast<Uint64>(ms)) return false;
            Sleep(1);
        }
        return true;
    }
    HRESULT WINAPI GetEvent(LONG *code, LONG_PTR *one, LONG_PTR *two, LONG wait) override
    {
        *code = 0, *one = *two = 0;
        if (!wait_for(wait, [](const Graph *g) { return !g->events.empty(); })) return E_ABORT;
        *code = events.front().code, *one = events.front().one, *two = events.front().two;
        events.pop_front();
        if (events.empty()) ResetEvent(ready);
        return S_OK;
    }
    HRESULT WINAPI WaitForCompletion(LONG wait, LONG *code) override
    {
        *code = 0;
        if (state != State_Running) return VFW_E_WRONG_STATE;
        if (!wait_for(wait, [](const Graph *g) { return g->over; })) return E_ABORT;
        return *code = EC_COMPLETE, S_OK;
    }
    HRESULT WINAPI CancelDefaultHandling(LONG) override { return S_OK; }
    HRESULT WINAPI RestoreDefaultHandling(LONG) override { return S_OK; }
    HRESULT WINAPI FreeEventParams(LONG, LONG_PTR, LONG_PTR) override { return S_OK; }
    HRESULT WINAPI SetNotifyWindow(OAHWND window, LONG number, LONG_PTR value) override
    {
        told = reinterpret_cast<HWND>(window), message = static_cast<UINT>(number), data = value;
        return S_OK;
    }
    HRESULT WINAPI SetNotifyFlags(LONG value) override { return value & ~1 ? E_INVALIDARG : (flags = value, S_OK); }
    HRESULT WINAPI GetNotifyFlags(LONG *out) override { return *out = flags, S_OK; }

    // -- IMediaEventSink: what filters say. The graph says itself when the film is over, and shows no window of theirs.

    HRESULT WINAPI Notify(LONG code, LONG_PTR one, LONG_PTR two) override
    {
        if (code == EC_USERABORT || code == EC_ERRORABORT || code >= EC_USER) tell({code, one, two});
        return S_OK;
    }

    // -- IMediaSeeking and IMediaPosition

    static constexpr DWORD ABLE = AM_SEEKING_CanSeekAbsolute | AM_SEEKING_CanSeekForwards | AM_SEEKING_CanSeekBackwards | AM_SEEKING_CanGetCurrentPos | AM_SEEKING_CanGetStopPos | AM_SEEKING_CanGetDuration;
    static HRESULT only_time(const GUID *format, HRESULT otherwise) { return IsEqualGUID(*format, TIME_FORMAT_MEDIA_TIME) ? S_OK : otherwise; }
    HRESULT length(double *out) const { return !film ? VFW_E_NOT_CONNECTED : (*out = facts.seconds, S_OK); }
    HRESULT move(double to)
    {
        if (!film) return VFW_E_NOT_CONNECTED;
        go(std::clamp(to, 0.0, facts.seconds)), jump();
        if (state != State_Stopped) show_place();
        return S_OK;
    }
    HRESULT speed(double to)
    {
        if (!(to > 0)) return E_INVALIDARG;
        mark(position()), rate = to;
        if (stream) SDL_SetAudioStreamFrequencyRatio(stream, static_cast<float>(std::clamp(to, 0.01, 100.0)));
        return S_OK;
    }
    HRESULT WINAPI GetCapabilities(DWORD *can) override { return *can = ABLE, S_OK; }
    HRESULT WINAPI CheckCapabilities(DWORD *can) override
    {
        DWORD asked = *can;
        *can &= ABLE;
        return *can == asked ? S_OK : *can ? S_FALSE : E_FAIL;
    }
    HRESULT WINAPI IsFormatSupported(const GUID *format) override { return only_time(format, S_FALSE); }
    HRESULT WINAPI QueryPreferredFormat(GUID *format) override { return *format = TIME_FORMAT_MEDIA_TIME, S_OK; }
    HRESULT WINAPI GetTimeFormat(GUID *format) override { return *format = TIME_FORMAT_MEDIA_TIME, S_OK; }
    HRESULT WINAPI IsUsingTimeFormat(const GUID *format) override { return only_time(format, S_FALSE); }
    HRESULT WINAPI SetTimeFormat(const GUID *format) override { return only_time(format, E_INVALIDARG); }
    HRESULT WINAPI GetDuration(LONGLONG *at) override { return !film ? VFW_E_NOT_CONNECTED : (*at = std::llround(facts.seconds * UNITS), S_OK); }
    HRESULT WINAPI GetStopPosition(LONGLONG *at) override { return !film ? VFW_E_NOT_CONNECTED : (*at = std::llround(end() * UNITS), S_OK); }
    HRESULT WINAPI GetCurrentPosition(LONGLONG *at) override { return !film ? VFW_E_NOT_CONNECTED : (*at = std::llround(position() * UNITS), S_OK); }
    HRESULT WINAPI ConvertTimeFormat(LONGLONG *to, const GUID *, LONGLONG value, const GUID *) override { return *to = value, S_OK; }
    HRESULT WINAPI SetPositions(LONGLONG *at, DWORD how, LONGLONG *stop, DWORD how_stop) override
    {
        if (how_stop &= AM_SEEKING_PositioningBitsMask; stop && how_stop != AM_SEEKING_NoPositioning) {
            const bool moves = at && (how & AM_SEEKING_PositioningBitsMask) == AM_SEEKING_AbsolutePositioning;
            const double from_here = how_stop == AM_SEEKING_RelativePositioning ? end() : how_stop == AM_SEEKING_AbsolutePositioning ? 0
                                     : moves ? static_cast<double>(*at) / UNITS : position(); // incremental: from where it starts
            if (const HRESULT result = put_StopTime(from_here + static_cast<double>(*stop) / UNITS); FAILED(result)) return result;
        }
        how &= AM_SEEKING_PositioningBitsMask;
        if (how == AM_SEEKING_NoPositioning || !at) return S_OK;
        return move((how == AM_SEEKING_RelativePositioning ? position() : 0) + static_cast<double>(*at) / UNITS);
    }
    HRESULT WINAPI GetPositions(LONGLONG *at, LONGLONG *stop) override
    {
        HRESULT result = at ? GetCurrentPosition(at) : S_OK;
        return stop && SUCCEEDED(result) ? GetStopPosition(stop) : result;
    }
    HRESULT WINAPI GetAvailable(LONGLONG *start, LONGLONG *end) override { if (start) *start = 0; return end ? GetDuration(end) : S_OK; }
    HRESULT WINAPI SetRate(double value) override { return speed(value); }
    HRESULT WINAPI GetRate(double *value) override { return *value = rate, S_OK; }
    HRESULT WINAPI GetPreroll(LONGLONG *preroll) override { return *preroll = 0, S_OK; }
    HRESULT WINAPI get_Duration(REFTIME *seconds) override { return length(seconds); }
    HRESULT WINAPI put_CurrentPosition(REFTIME value) override { return move(value); }
    HRESULT WINAPI get_CurrentPosition(REFTIME *value) override { return !film ? VFW_E_NOT_CONNECTED : (*value = position(), S_OK); }
    HRESULT WINAPI get_StopTime(REFTIME *value) override { return !film ? VFW_E_NOT_CONNECTED : (*value = end(), S_OK); }
    HRESULT WINAPI put_StopTime(REFTIME value) override
    {
        if (!film) return VFW_E_NOT_CONNECTED;
        if (value < 0) return E_INVALIDARG;
        const double now = position(), before = end();
        stop_at = value >= facts.seconds ? -1 : value;
        if (!over && end() != before) go(std::min(now, end())); // the sound that was read already may go beyond it
        return S_OK;
    }
    HRESULT WINAPI get_PrerollTime(REFTIME *value) override { return *value = 0, S_OK; }
    HRESULT WINAPI put_PrerollTime(REFTIME) override { return S_OK; }
    HRESULT WINAPI put_Rate(double value) override { return speed(value); }
    HRESULT WINAPI get_Rate(double *value) override { return *value = rate, S_OK; }
    HRESULT WINAPI CanSeekForward(LONG *can) override { return *can = OATRUE, S_OK; }
    HRESULT WINAPI CanSeekBackward(LONG *can) override { return *can = OATRUE, S_OK; }

    // -- IVideoWindow

#define KEPT(Type, name, variable) \
    HRESULT WINAPI put_##name(Type value) override { return variable = value, S_OK; } \
    HRESULT WINAPI get_##name(Type *value) override { return *value = static_cast<Type>(variable), S_OK; }
    HRESULT WINAPI put_Caption(BSTR) override { return S_OK; }
    HRESULT WINAPI get_Caption(BSTR *text) override { return *text = SysAllocString(L""), S_OK; }
    KEPT(LONG, WindowStyle, style) KEPT(LONG, WindowStyleEx, ex_style) KEPT(LONG, AutoShow, auto_show) KEPT(LONG, WindowState, window_state) KEPT(LONG, BorderColor, border)
    HRESULT WINAPI put_BackgroundPalette(LONG) override { return S_OK; }
    HRESULT WINAPI get_BackgroundPalette(LONG *value) override { return *value = OAFALSE, S_OK; }
    HRESULT WINAPI put_Visible(LONG value) override
    {
        visible = value ? OATRUE : OAFALSE;
        if (visible) show();
        else hide();
        return S_OK;
    }
    HRESULT WINAPI get_Visible(LONG *value) override { return *value = visible, S_OK; }
    void begin_place() { if (!placed) place = area(), placed = true; }
#define EDGE(name, get, set) \
    HRESULT WINAPI put_##name(LONG value) override { return begin_place(), set, show(), S_OK; } \
    HRESULT WINAPI get_##name(LONG *value) override { RECT at = area(); return *value = get, S_OK; }
    EDGE(Left, at.left, OffsetRect(&place, value - place.left, 0)) EDGE(Top, at.top, OffsetRect(&place, 0, value - place.top))
    EDGE(Width, at.right - at.left, place.right = place.left + value) EDGE(Height, at.bottom - at.top, place.bottom = place.top + value)
    HRESULT WINAPI put_Owner(OAHWND window) override
    {
        hide();
        owner = reinterpret_cast<HWND>(window);
        return S_OK;
    }
    HRESULT WINAPI get_Owner(OAHWND *window) override { return *window = reinterpret_cast<OAHWND>(owner), S_OK; }
    HRESULT WINAPI put_MessageDrain(OAHWND window) override { return drain = reinterpret_cast<HWND>(window), S_OK; } // the game's window gets them anyway
    HRESULT WINAPI get_MessageDrain(OAHWND *window) override { return *window = reinterpret_cast<OAHWND>(drain), S_OK; }
    HRESULT WINAPI get_FullScreenMode(LONG *value) override { return *value = full_screen, S_OK; }
    HRESULT WINAPI put_FullScreenMode(LONG value) override { return full_screen = value ? OATRUE : OAFALSE, show(), S_OK; }
    HRESULT WINAPI SetWindowForeground(LONG) override { return S_OK; }
    HRESULT WINAPI NotifyOwnerMessage(OAHWND, LONG, LONG_PTR, LONG_PTR) override { return S_OK; }
    HRESULT WINAPI SetWindowPosition(LONG left, LONG top, LONG width, LONG height) override
    {
        place = {left, top, left + width, top + height}, placed = true;
        if (shown) show();
        return S_OK;
    }
    HRESULT WINAPI GetWindowPosition(LONG *left, LONG *top, LONG *width, LONG *height) override
    {
        RECT at = area();
        return *left = at.left, *top = at.top, *width = at.right - at.left, *height = at.bottom - at.top, S_OK;
    }
    HRESULT WINAPI GetMinIdealImageSize(LONG *width, LONG *height) override { return GetVideoSize(width, height); }
    HRESULT WINAPI GetMaxIdealImageSize(LONG *width, LONG *height) override { return GetVideoSize(width, height); }
    HRESULT WINAPI GetRestorePosition(LONG *left, LONG *top, LONG *width, LONG *height) override { return GetWindowPosition(left, top, width, height); }
    HRESULT WINAPI HideCursor(LONG hide) override { return hidden_cursor = hide ? OATRUE : OAFALSE, S_OK; }
    HRESULT WINAPI IsCursorHidden(LONG *out) override { return *out = hidden_cursor, S_OK; }

    // -- IBasicVideo. The whole picture always goes to the whole place.

    HRESULT with_picture(LONG *out, LONG value) const { return !facts.picture ? VFW_E_NOT_CONNECTED : (*out = value, S_OK); }
    HRESULT WINAPI get_AvgTimePerFrame(REFTIME *seconds) override { return *seconds = facts.picture_seconds, facts.picture ? S_OK : VFW_E_NOT_CONNECTED; }
    HRESULT WINAPI get_BitRate(LONG *value) override { return with_picture(value, 0); }
    HRESULT WINAPI get_BitErrorRate(LONG *value) override { return with_picture(value, 0); }
    HRESULT WINAPI get_VideoWidth(LONG *value) override { return with_picture(value, facts.width); }
    HRESULT WINAPI get_VideoHeight(LONG *value) override { return with_picture(value, facts.height); }
#define WHOLE(name, whole) HRESULT WINAPI put_##name(LONG) NOT_HERE() HRESULT WINAPI get_##name(LONG *value) override { return with_picture(value, whole); }
    WHOLE(SourceLeft, 0) WHOLE(SourceWidth, facts.width) WHOLE(SourceTop, 0) WHOLE(SourceHeight, facts.height)
    WHOLE(DestinationLeft, 0) WHOLE(DestinationWidth, area().right - area().left) WHOLE(DestinationTop, 0) WHOLE(DestinationHeight, area().bottom - area().top)
    HRESULT WINAPI SetSourcePosition(LONG, LONG, LONG, LONG) NOT_HERE()
    HRESULT WINAPI GetSourcePosition(LONG *left, LONG *top, LONG *width, LONG *height) override { return *left = *top = 0, GetVideoSize(width, height); }
    HRESULT WINAPI SetDefaultSourcePosition() override { return S_OK; }
    HRESULT WINAPI SetDestinationPosition(LONG, LONG, LONG, LONG) NOT_HERE()
    HRESULT WINAPI GetDestinationPosition(LONG *left, LONG *top, LONG *width, LONG *height) override
    {
        return *left = *top = 0, get_DestinationWidth(width), get_DestinationHeight(height);
    }
    HRESULT WINAPI SetDefaultDestinationPosition() override { return S_OK; }
    HRESULT WINAPI GetVideoSize(LONG *width, LONG *height) override { return get_VideoWidth(width), get_VideoHeight(height); }
    HRESULT WINAPI GetVideoPaletteEntries(LONG, LONG, LONG *got, LONG *) NOT_HERE(*got = 0)
    HRESULT WINAPI GetCurrentImage(LONG *, LONG *) NOT_HERE()
    HRESULT WINAPI IsUsingDefaultSource() override { return S_OK; }
    HRESULT WINAPI IsUsingDefaultDestination() override { return S_OK; }

    // -- IBasicAudio

    HRESULT WINAPI put_Volume(LONG value) override
    {
        if (value < -10000 || value > 0) return E_FAIL;
        return volume = value, loudness(), S_OK;
    }
    HRESULT WINAPI get_Volume(LONG *value) override { return *value = volume, S_OK; }
    HRESULT WINAPI put_Balance(LONG value) override { return value < -10000 || value > 10000 ? E_FAIL : (balance = value, S_OK); }
    HRESULT WINAPI get_Balance(LONG *value) override { return *value = balance, S_OK; }
};

Graph *Graph::first;

} // namespace

extern "C" HRESULT kit_make_film_graph(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    Graph *graph = new Graph;
    HRESULT result = graph->QueryInterface(*iid, out);
    graph->Release();
    if (type) *type = "IGraphBuilder";
    return result;
}

// -- For film_stream.cpp

static Graph *graph_of(IGraphBuilder *graph) { return static_cast<Graph *>(graph); } // there is no other kind here
void film_graph_stream(IGraphBuilder *graph, bool sound, HANDLE ended)
{
    graph_of(graph)->streamed = true, graph_of(graph)->muted = !sound, graph_of(graph)->ended = ended;
}
const FilmFacts &film_graph_facts(IGraphBuilder *graph) { return graph_of(graph)->facts; }
double film_graph_time(IGraphBuilder *graph) { return graph_of(graph)->position(); }
void film_graph_at_end(IGraphBuilder *graph, void (*ended)(void *), void *user) { graph_of(graph)->at_end = ended, graph_of(graph)->at_end_user = user; }
void film_graph_fill(IGraphBuilder *graph) { graph_of(graph)->placed = false; }
double film_graph_next(IGraphBuilder *graph) { return graph_of(graph)->film ? film_next_picture(graph_of(graph)->film) : -1; }
bool film_graph_picture(IGraphBuilder *graph, double seconds, FilmPicture *out)
{
    FilmPicture newer;
    if (graph_of(graph)->film && film_picture(graph_of(graph)->film, seconds, &newer)) graph_of(graph)->keep(newer);
    *out = graph_of(graph)->picture;
    return out->pixels != nullptr;
}
