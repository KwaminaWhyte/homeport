// The digital video device of MCI ("avivideo", "mpegvideo"): a film, or a sound file that macOS decodes, played by the kit's DirectShow graph,
// which has the time, the window and the sound. Microsoft's own driver for MPEG files stands on DirectShow too.
// A film has a window of its own only when the program asks for a child of one of its windows. Otherwise it plays in the window that the
// program names, or in its first one.
#include "film_graph.h"

#include "../platform/posix/mci.h"

#include <algorithm>
#include <cmath>

#include "../window/kit.h"

struct MciFilm {
    MCIDEVICEID id = 0;
    IGraphBuilder *graph = nullptr;
    IMediaControl *control = nullptr;
    IMediaPosition *position = nullptr;
    IVideoWindow *video = nullptr;
    IBasicAudio *audio = nullptr;
    HWND own = nullptr, given = nullptr;
    DWORD format = MCI_FORMAT_MILLISECONDS, state = MCI_MODE_STOP, volume = 1000, speed = 1000;
    bool sound = true, picture = true, exactly = true, repeats = false, hidden = false;
    double repeat_from = 0;

    const FilmFacts &facts() const { return film_graph_facts(graph); }
    double frame() const { return facts().picture_seconds > 0 ? facts().picture_seconds : 1.0 / 25; }
    double seconds(DWORD value) const { return format == MCI_FORMAT_FRAMES ? value * frame() : value / 1000.0; }
    DWORD value(double at) const { return static_cast<DWORD>(std::lround(format == MCI_FORMAT_FRAMES ? at / frame() : at * 1000)); }
    double now() const { return film_graph_time(graph); }
    HWND window() const { return given ? given : own ? own : kit_first_window(); }

    void loudness() const
    {
        const double gain = sound ? volume / 1000.0 : 0;
        audio->put_Volume(gain <= 0.00001 ? -10000 : static_cast<LONG>(std::lround(std::clamp(2000 * std::log10(gain), -10000.0, 0.0))));
    }
    void use_window() const
    {
        video->put_Owner(reinterpret_cast<OAHWND>(given ? given : own));
        if (own && !given) fill_own();
    }
    void fill_own() const
    {
        RECT all = {};
        GetClientRect(own, &all);
        video->SetWindowPosition(0, 0, all.right, all.bottom);
    }
};

namespace {

void at_end(void *user)
{
    MciFilm *film = static_cast<MciFilm *>(user);
    if (film->repeats) {
        film->position->put_CurrentPosition(film->repeat_from);
        return;
    }
    film->state = MCI_MODE_STOP;
    pthread_mutex_lock(&mci_mutex);
    if (MciDevice *d = mci_lookup(film->id)) mci_finish(d);
    pthread_mutex_unlock(&mci_mutex);
}

/* The core's copy of the state, and the notice that was waiting for the end of the play before. */
void now_is(MciFilm *film, DWORD state, bool aborts, DWORD_PTR flags = 0, const MCI_GENERIC_PARMS *p = nullptr)
{
    film->state = state;
    pthread_mutex_lock(&mci_mutex);
    if (MciDevice *d = mci_lookup(film->id)) {
        d->state = state;
        if (aborts) {
            if (d->notify_pending && flags & MCI_NOTIFY) {
                d->notify_pending = false;
                mci_post_notify(d->notify_window, MCI_NOTIFY_SUPERSEDED, d->id);
            }
            mci_abort_notify(d);
        }
        if (flags & MCI_NOTIFY && p) d->notify_pending = true, d->notify_window = reinterpret_cast<HWND>(p->dwCallback);
    }
    pthread_mutex_unlock(&mci_mutex);
}

MCIERROR play(MciFilm *film, DWORD_PTR flags, const MCI_PLAY_PARMS *p)
{
    if (flags & (MCI_FROM | MCI_TO | MCI_NOTIFY) && !p) return MCIERR_NULL_PARAMETER_BLOCK;
    if (flags & MCI_DGV_PLAY_REVERSE) return MCIERR_UNSUPPORTED_FUNCTION;
    const double length = film->facts().seconds, tiny = 0.0006; // a millisecond's rounding
    const double from = flags & MCI_FROM ? film->seconds(p->dwFrom) : film->now(), to = flags & MCI_TO ? film->seconds(p->dwTo) : length;
    if (from > length + tiny || to > length + tiny + film->frame() || to < from) return MCIERR_OUTOFRANGE;
    now_is(film, MCI_MODE_PLAY, true, flags, reinterpret_cast<const MCI_GENERIC_PARMS *>(p));
    film->repeats = flags & MCI_DGV_PLAY_REPEAT && to > from;
    film->repeat_from = flags & MCI_FROM ? from : 0;
    film->control->Pause();
    film->position->put_StopTime(to);
    if (flags & MCI_FROM || film->now() != from) film->position->put_CurrentPosition(from);
    if (film->own && !film->hidden) ShowWindow(film->own, SW_SHOWNOACTIVATE);
    if (to - from < tiny) return at_end(film), MCIERR_SUCCESS; // there is nothing to play
    film->control->Run();
    while (flags & MCI_WAIT && film->state == MCI_MODE_PLAY) {
        const MCIDEVICEID id = film->id;
        kit_pump(); // films move on in there
        if (mci_do(id, MCI_BREAK, 0, nullptr)) break; // closed meanwhile
        Sleep(1);
    }
    return MCIERR_SUCCESS;
}

void move(MciFilm *film, double to)
{
    film->control->Pause(); // a stopped film shows where it is
    film->position->put_StopTime(film->facts().seconds);
    film->position->put_CurrentPosition(std::clamp(to, 0.0, film->facts().seconds));
}

MCIERROR status(const MciFilm *film, DWORD_PTR flags, MCI_STATUS_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if (flags & MCI_TRACK && p->dwTrack != 1) return MCIERR_OUTOFRANGE;
    const FilmFacts &facts = film->facts();
    DWORD_PTR &out = p->dwReturn;
    switch (p->dwItem) {
    case MCI_STATUS_LENGTH: out = film->value(facts.seconds); break;
    case MCI_STATUS_POSITION: out = flags & (MCI_STATUS_START | MCI_TRACK) ? 0 : film->value(film->now()); break;
    case MCI_STATUS_MODE: out = film->state; break;
    case MCI_STATUS_TIME_FORMAT: out = film->format; break;
    case MCI_STATUS_READY: case MCI_STATUS_MEDIA_PRESENT: case MCI_STATUS_NUMBER_OF_TRACKS: case MCI_STATUS_CURRENT_TRACK: case MCI_DGV_STATUS_FORWARD: out = 1; break;
    case MCI_DGV_STATUS_HWND: out = reinterpret_cast<DWORD_PTR>(film->window()); break;
    case MCI_DGV_STATUS_HPAL: out = 0; break;
    case MCI_DGV_STATUS_FRAME_RATE: // in thousandths
        if (!facts.picture) return MCIERR_NONAPPLICABLE_FUNCTION;
        out = static_cast<DWORD>(std::lround(1000 / film->frame() * (flags & MCI_DGV_STATUS_NOMINAL ? 1 : film->state == MCI_MODE_PLAY ? film->speed / 1000.0 : 0)));
        break;
    case MCI_DGV_STATUS_SPEED: out = film->speed; break;
    case MCI_DGV_STATUS_VOLUME: out = film->volume; break;
    case MCI_DGV_STATUS_AUDIO: out = film->sound && facts.sound; break;
    case MCI_DGV_STATUS_VIDEO: out = film->picture && facts.picture; break;
    case MCI_DGV_STATUS_SEEK_EXACTLY: out = film->exactly; break;
    case MCI_DGV_STATUS_WINDOW_VISIBLE: out = IsWindowVisible(film->window()) != 0; break;
    case MCI_DGV_STATUS_BITSPERPEL: out = 24; break;
    case MCI_DGV_STATUS_SAMPLESPERSEC: out = facts.sound ? FILM_RATE : 0; break;
    case MCI_DGV_STATUS_BITSPERSAMPLE: out = facts.sound ? 16 : 0; break;
    default: return mci_log("status item 0x%x of a film is not known", static_cast<unsigned>(p->dwItem)), MCIERR_UNSUPPORTED_FUNCTION;
    }
    return MCIERR_SUCCESS;
}

MCIERROR set(MciFilm *film, DWORD_PTR flags, const MCI_DGV_SET_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    const bool on = (flags & MCI_SET_ON) != 0;
    if (flags & (MCI_SET_AUDIO | MCI_SET_VIDEO) && on == ((flags & MCI_SET_OFF) != 0)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    if (flags & MCI_SET_TIME_FORMAT) {
        const bool frames = p->dwTimeFormat == MCI_FORMAT_FRAMES && film->facts().picture;
        if (!frames && p->dwTimeFormat != MCI_FORMAT_MILLISECONDS) return MCIERR_BAD_TIME_FORMAT;
        film->format = p->dwTimeFormat;
    }
    if (flags & MCI_DGV_SET_SPEED) {
        if (p->dwSpeed < 10 || p->dwSpeed > 100000) return MCIERR_OUTOFRANGE;
        film->speed = p->dwSpeed;
        film->position->put_Rate(p->dwSpeed / 1000.0);
    }
    if (flags & MCI_SET_AUDIO) film->sound = on, film->loudness();
    if (flags & MCI_SET_VIDEO) film->picture = on, film->video->put_Visible(on ? OATRUE : OAFALSE);
    if (flags & MCI_DGV_SET_SEEK_EXACTLY) film->exactly = on; // it always is
    return MCIERR_SUCCESS;
}

MCIERROR set_audio(MciFilm *film, DWORD_PTR flags, const MCI_DGV_SETAUDIO_PARMS *p)
{
    if (flags & (MCI_DGV_SETAUDIO_ITEM | MCI_DGV_SETAUDIO_VALUE)) {
        if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
        if (p->dwItem != MCI_DGV_SETAUDIO_VOLUME) return MCIERR_UNSUPPORTED_FUNCTION;
        if (p->dwValue > 1000) return MCIERR_OUTOFRANGE;
        film->volume = p->dwValue;
    }
    if (flags & (MCI_SET_ON | MCI_SET_OFF)) film->sound = (flags & MCI_SET_ON) != 0;
    return film->loudness(), MCIERR_SUCCESS;
}

MCIERROR put(MciFilm *film, DWORD_PTR flags, const MCI_DGV_PUT_PARMS *p)
{
    const bool given = (flags & MCI_DGV_RECT) != 0;
    if (given && !p) return MCIERR_NULL_PARAMETER_BLOCK;
    if (flags & MCI_DGV_PUT_WINDOW) { // the program's own windows are moved too, but not the one that all is shown in
        HWND window = film->window();
        RECT size = {0, 0, film->facts().width, film->facts().height}, before = {};
        if (window == kit_first_window()) return MCIERR_SUCCESS;
        GetWindowRect(window, &before);
        if (given) size = p->rc;
        const LONG width = size.right > 0 ? size.right : before.right - before.left, height = size.bottom > 0 ? size.bottom : before.bottom - before.top;
        SetWindowPos(window, nullptr, size.left, size.top, width, height, SWP_NOZORDER | SWP_NOACTIVATE | (given ? 0 : SWP_NOMOVE));
        if (window == film->own) film->fill_own();
        return MCIERR_SUCCESS;
    }
    if (flags & MCI_DGV_PUT_DESTINATION) {
        RECT to = {};
        if (given) to = p->rc; // left, top, width and height
        else GetClientRect(film->window(), &to);
        film->video->SetWindowPosition(to.left, to.top, to.right, to.bottom);
        return MCIERR_SUCCESS;
    }
    return flags & MCI_DGV_PUT_SOURCE && !given ? MCIERR_SUCCESS : MCIERR_UNSUPPORTED_FUNCTION;
}

MCIERROR where(const MciFilm *film, DWORD_PTR flags, MCI_DGV_WHERE_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    const FilmFacts &facts = film->facts();
    if (!facts.picture) return MCIERR_NONAPPLICABLE_FUNCTION;
    p->rc = {0, 0, facts.width, facts.height};
    if (flags & MCI_DGV_WHERE_DESTINATION && !(flags & MCI_DGV_WHERE_MAX)) {
        film->video->GetWindowPosition(&p->rc.left, &p->rc.top, &p->rc.right, &p->rc.bottom);
    } else if (flags & MCI_DGV_WHERE_WINDOW && !(flags & MCI_DGV_WHERE_MAX)) {
        RECT at = {};
        GetWindowRect(film->window(), &at);
        POINT corner = {at.left, at.top};
        if (HWND parent = GetParent(film->window())) ScreenToClient(parent, &corner);
        OffsetRect(&at, corner.x - at.left, corner.y - at.top);
        p->rc = {at.left, at.top, at.right - at.left, at.bottom - at.top};
    }
    return MCIERR_SUCCESS;
}

MCIERROR window(MciFilm *film, DWORD_PTR flags, const MCI_DGV_WINDOW_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if (flags & MCI_DGV_WINDOW_HWND) {
        if (p->hWnd && !IsWindow(p->hWnd)) return MCIERR_DRIVER_INTERNAL;
        film->given = p->hWnd;
        film_graph_fill(film->graph);
        film->use_window();
        if (film->state != MCI_MODE_PLAY) film->control->Pause();
    }
    HWND shown = film->window();
    const bool main = shown == kit_first_window();
    if (flags & MCI_DGV_WINDOW_STATE) {
        film->hidden = p->nCmdShow == SW_HIDE;
        if (main) film->video->put_Visible(film->hidden || !film->picture ? OAFALSE : OATRUE);
        else ShowWindow(shown, p->nCmdShow);
    }
    if (flags & MCI_DGV_WINDOW_TEXT && !main && p->lpstrText) SetWindowTextA(shown, p->lpstrText);
    return MCIERR_SUCCESS;
}

} // namespace

extern "C" MciFilm *mci_film_open(MCIDEVICEID id, const char *file, bool frames, DWORD_PTR flags, const MCI_DGV_OPEN_PARMSA *p)
{
    MciFilm *film = new MciFilm;
    WCHAR name[1024];
    film->id = id;
    if (!MultiByteToWideChar(CP_ACP, 0, file, -1, name, 1024)) name[0] = 0;
    if (FAILED(kit_make_film_graph(&IID_IGraphBuilder, nullptr, reinterpret_cast<void **>(&film->graph), nullptr))) return delete film, nullptr;
    film->graph->QueryInterface(IID_IMediaControl, reinterpret_cast<void **>(&film->control));
    film->graph->QueryInterface(IID_IMediaPosition, reinterpret_cast<void **>(&film->position));
    film->graph->QueryInterface(IID_IVideoWindow, reinterpret_cast<void **>(&film->video));
    film->graph->QueryInterface(IID_IBasicAudio, reinterpret_cast<void **>(&film->audio));
    if (FAILED(film->graph->RenderFile(name, nullptr))) return mci_film_close(film), nullptr;
    film_graph_at_end(film->graph, at_end, film);
    const FilmFacts &facts = film->facts();
    if (frames && facts.picture) film->format = MCI_FORMAT_FRAMES;
    if (p && facts.picture && flags & MCI_DGV_OPEN_PARENT && flags & MCI_DGV_OPEN_WS && p->dwStyle & WS_CHILD && IsWindow(p->hWndParent)) {
        film->own = CreateWindowExA(0, "STATIC", "", (p->dwStyle | WS_CHILD) & ~static_cast<DWORD>(WS_VISIBLE), 0, 0, facts.width, facts.height, p->hWndParent, nullptr, nullptr, nullptr);
        if (p->dwStyle & WS_VISIBLE && film->own) ShowWindow(film->own, SW_SHOWNOACTIVATE);
        film->use_window();
    }
    return film;
}

extern "C" void mci_film_close(MciFilm *film)
{
    film_graph_at_end(film->graph, nullptr, nullptr);
    for (IUnknown *one : {static_cast<IUnknown *>(film->control), static_cast<IUnknown *>(film->position), static_cast<IUnknown *>(film->video), static_cast<IUnknown *>(film->audio)}) one->Release();
    film->graph->Release();
    if (film->own && IsWindow(film->own)) DestroyWindow(film->own);
    delete film;
}

extern "C" MCIERROR mci_film_command(MCIDEVICEID id, MciFilm *film, UINT message, DWORD_PTR flags, void *parms)
{
    const auto *any = static_cast<const MCI_GENERIC_PARMS *>(parms);
    MCIERROR error = MCIERR_SUCCESS;
    switch (message) {
    case MCI_PLAY: return play(film, flags, static_cast<const MCI_PLAY_PARMS *>(parms)); // its notice comes at the end
    case MCI_STOP:
        now_is(film, MCI_MODE_STOP, true);
        film->control->Pause(); // the last picture stays
        break;
    case MCI_PAUSE:
        if (film->state == MCI_MODE_PLAY) film->control->Pause(), now_is(film, MCI_MODE_PAUSE, false);
        break;
    case MCI_RESUME:
        if (film->state == MCI_MODE_PAUSE) now_is(film, MCI_MODE_PLAY, false), film->control->Run();
        break;
    case MCI_SEEK: {
        const auto *p = static_cast<const MCI_SEEK_PARMS *>(parms);
        const double length = film->facts().seconds;
        if (!(flags & (MCI_SEEK_TO_START | MCI_SEEK_TO_END | MCI_TO))) return MCIERR_MISSING_PARAMETER;
        if (flags & MCI_TO && !p) return MCIERR_NULL_PARAMETER_BLOCK;
        const double to = flags & MCI_SEEK_TO_START ? 0 : flags & MCI_SEEK_TO_END ? length : film->seconds(p->dwTo);
        if (to > length + film->frame()) return MCIERR_OUTOFRANGE;
        now_is(film, MCI_MODE_STOP, true);
        move(film, to);
        break;
    }
    case MCI_STEP: {
        const auto *p = static_cast<const MCI_DGV_STEP_PARMS *>(parms);
        const double by = flags & MCI_DGV_STEP_FRAMES && p ? static_cast<int>(p->dwFrames) : 1;
        now_is(film, MCI_MODE_PAUSE, true);
        move(film, film->now() + film->frame() * (flags & MCI_DGV_STEP_REVERSE ? -by : by));
        break;
    }
    case MCI_CUE:
        if (flags & MCI_TO && parms) now_is(film, MCI_MODE_PAUSE, true), move(film, film->seconds(static_cast<const MCI_DGV_CUE_PARMS *>(parms)->dwTo));
        break;
    case MCI_STATUS: error = status(film, flags, static_cast<MCI_STATUS_PARMS *>(parms)); break;
    case MCI_SET: error = set(film, flags, static_cast<const MCI_DGV_SET_PARMS *>(parms)); break;
    case MCI_SETAUDIO: error = set_audio(film, flags, static_cast<const MCI_DGV_SETAUDIO_PARMS *>(parms)); break;
    case MCI_SETVIDEO:
        if (flags & (MCI_SET_ON | MCI_SET_OFF)) film->picture = (flags & MCI_SET_ON) != 0, film->video->put_Visible(film->picture ? OATRUE : OAFALSE);
        else error = MCIERR_UNSUPPORTED_FUNCTION;
        break;
    case MCI_PUT: error = put(film, flags, static_cast<const MCI_DGV_PUT_PARMS *>(parms)); break;
    case MCI_WHERE: error = where(film, flags, static_cast<MCI_DGV_WHERE_PARMS *>(parms)); break;
    case MCI_WINDOW: error = window(film, flags, static_cast<const MCI_DGV_WINDOW_PARMS *>(parms)); break;
    case MCI_UPDATE: if (film->picture) film->video->put_Visible(OATRUE); break; // paints it again
    case MCI_REALIZE: break; // no palette
    default:
        mci_log("command 0x%x is not one for films", message);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (!error && flags & MCI_NOTIFY && any) mci_post_notify(reinterpret_cast<HWND>(any->dwCallback), MCI_NOTIFY_SUCCESSFUL, id);
    return error;
}
