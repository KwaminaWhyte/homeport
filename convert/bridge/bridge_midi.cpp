// MIDI output and streams. The kit tells from the sound's thread what was played; the program hears it from a thread that waits for its turn.
#include "bridge.h"
#include "threads.h"

#include <mmsystem.h>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <utility>

extern "C" bool kit_sound_by_clock(void);
extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);
extern "C" MMRESULT kit_midiOutOpenNotify(LPHMIDIOUT out, UINT device, DWORD_PTR callback, DWORD_PTR instance, DWORD flags, bool stream,
                                          void (*notify)(void *user, UINT message, MIDIHDR *header), void *user);

namespace {

// The program's MIDIHDR has 64 bytes; the one of Windows 3.1 ends before `dwOffset`.
enum : uint32_t { DATA = 0, LENGTH = 4, RECORDED = 8, STATE = 16, OFFSET = 28, SHORT_HEADER = 28, WHOLE_HEADER = 64 };
struct Header { MIDIHDR host; uint32_t guest; bool queued; }; // `host` is first: the kit gives its address back
struct Out { uint32_t handle, type, callback, instance; };
struct News { Out *out; UINT message; uint32_t header; DWORD offset; };

std::unordered_map<uint32_t, Header *> &headers = *new std::unordered_map<uint32_t, Header *>;
std::mutex &lock = *new std::mutex; // these are never destroyed: the kit's threads may still come here while the program ends
std::deque<News> &news = *new std::deque<News>;
uint64_t heard, told; // how many, the first under the lock
int open_outs;
DWORD teller; // the thread that calls back

void notify(void *user, UINT message, MIDIHDR *header)
{
    const Header *of = reinterpret_cast<Header *>(header);
    std::lock_guard<std::mutex> hold(lock);
    news.push_back({static_cast<Out *>(user), message, of ? of->guest : 0, of ? of->host.dwOffset : 0});
    ++heard;
}
bool next(News *one)
{
    std::lock_guard<std::mutex> hold(lock);
    if (news.empty()) return false;
    *one = news.front(), news.pop_front();
    return true;
}
bool any()
{
    std::lock_guard<std::mutex> hold(lock);
    return !news.empty();
}
void given_back(Header &header) // as it is now: the program may have queued it again by the time that it is told
{
    const DWORD flags = header.host.dwFlags;
    if (header.queued && !(flags & MHDR_INQUEUE)) header.queued = false, M32(header.guest + STATE) = flags;
}
void tell(const News &one)
{
    const Out out = *one.out;
    if (one.message == MOM_DONE && one.header) given_back(*headers.at(one.header));
    if (one.message == MOM_POSITIONCB && one.header) M32(one.header + OFFSET) = one.offset;
    if (one.message == MOM_CLOSE) --open_outs, delete one.out;
    if (!out.callback) return;
    if (out.type == CALLBACK_FUNCTION) {
        const uint32_t arguments[] = {out.handle, one.message, out.instance, one.header, 0};
        guest_callback(out.callback, arguments, 5);
    } else if (out.type == CALLBACK_EVENT) SetEvent(static_cast<HANDLE>(object_of(out.callback)));
    else if (out.type == CALLBACK_WINDOW) PostMessageA(static_cast<HWND>(object_of(out.callback)), one.message, out.handle, static_cast<LPARAM>(one.header));
    else if (out.type == CALLBACK_THREAD) kit_post_thread_message(out.callback, one.message, out.handle, static_cast<LPARAM>(one.header));
}
void start_teller()
{
    static bool started;
    if (std::exchange(started, true)) return;
    guest_helper([]() -> uint32_t {
        teller = GetCurrentThreadId();
        for (;;) {
            guest_wait([] {
                const bool some = any();
                guest_waits_outside(open_outs > 0 && !kit_sound_by_clock());
                return some;
            }, INFINITE);
            for (News one; next(&one); ++told) tell(one);
        }
    });
}
// Programs free what their callback uses right after closing. Not for ever, in case it holds a lock that its callback wants.
void hear_the_rest()
{
    uint64_t last;
    { std::lock_guard<std::mutex> hold(lock); last = heard; }
    if (GetCurrentThreadId() != teller && told < last) guest_wait([last] { return told >= last; }, 1000);
}

MMRESULT open_out(uint32_t place, uint32_t device, uint32_t callback, uint32_t instance, uint32_t flags, bool stream)
{
    const uint32_t type = flags & CALLBACK_TYPEMASK;
    if (!place || (type != CALLBACK_NULL && !callback)) return MMSYSERR_INVALPARAM;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT && type != CALLBACK_WINDOW && type != CALLBACK_THREAD) return MMSYSERR_INVALFLAG;
    Out *out = new Out{0, type, type == CALLBACK_NULL ? 0 : callback, instance};
    HMIDIOUT host = nullptr;
    ++open_outs;
    if (const MMRESULT error = kit_midiOutOpenNotify(&host, device, 0, 0, CALLBACK_NULL, stream, notify, out)) return --open_outs, delete out, error;
    M32(place) = out->handle = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(host)); // a small number, no address
    start_teller();
    return MMSYSERR_NOERROR;
}
template <class H> H handle(uint32_t number) { return reinterpret_cast<H>(static_cast<uintptr_t>(number)); }

void bridge_midiOutOpen(Cpu *c) { finish(c, open_out(argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), false), 5); }
void bridge_midiStreamOpen(Cpu *c)
{
    const uint32_t device = argument(c, 1);
    if (!device || argument(c, 2) != 1) return finish(c, MMSYSERR_INVALPARAM, 6);
    const MMRESULT error = open_out(argument(c, 0), M32(device), argument(c, 3), argument(c, 4), argument(c, 5), true);
    if (!error && M32(device) == MIDI_MAPPER) M32(device) = 0;
    finish(c, error, 6);
}
template <auto Close, class H> void close_out(Cpu *c)
{
    const MMRESULT error = Close(handle<H>(argument(c, 0)));
    if (!error) hear_the_rest();
    finish(c, error, 1);
}
template <auto F, class H> void by_handle(Cpu *c) // a reset or a stop gives the buffers back: their flags are set when it returns
{
    const MMRESULT error = F(handle<H>(argument(c, 0)));
    for (const auto &each : headers) given_back(*each.second);
    if (!error && any()) hear_the_rest();
    finish(c, error, 1);
}
template <auto F, class H> void with_header(Cpu *c)
{
    const uint32_t at = argument(c, 1), size = argument(c, 2);
    if (!at || size < SHORT_HEADER) return finish(c, MMSYSERR_INVALPARAM, 3);
    Header *&header = headers[at];
    if (!header) header = new Header{{}, at};
    MIDIHDR &host = header->host;
    const bool queued = host.dwFlags & MHDR_INQUEUE && M32(at + STATE) & MHDR_INQUEUE;
    if (!queued) {
        host.lpData = M32(at + DATA) ? pointer<char>(M32(at + DATA)) : nullptr;
        host.dwBufferLength = M32(at + LENGTH), host.dwBytesRecorded = M32(at + RECORDED), host.dwFlags = M32(at + STATE);
    }
    const MMRESULT error = F(handle<H>(argument(c, 0)), &host, size < WHOLE_HEADER ? offsetof(MIDIHDR, dwOffset) : sizeof host);
    if (!error) header->queued = (M32(at + STATE) = host.dwFlags) & MHDR_INQUEUE;
    finish(c, error, 3);
}
void bridge_midiOutGetDevCapsA(Cpu *c)
{
    const uint32_t at = argument(c, 1);
    finish(c, midiOutGetDevCapsA(argument(c, 0) == MIDI_MAPPER ? static_cast<UINT_PTR>(-1) : argument(c, 0), at ? pointer<MIDIOUTCAPSA>(at) : nullptr, argument(c, 2)), 3);
}
void bridge_midiOutGetDevCapsW(Cpu *c)
{
    struct Wide { WORD maker, product; uint32_t version; WCHAR name[MAXPNAMELEN]; WORD technology, voices, notes, channels; uint32_t support; } wide = {};
    static_assert(sizeof(Wide) == 84);
    MIDIOUTCAPSA caps = {};
    if (!argument(c, 1)) return finish(c, MMSYSERR_INVALPARAM, 3);
    const MMRESULT error = midiOutGetDevCapsA(argument(c, 0) == MIDI_MAPPER ? static_cast<UINT_PTR>(-1) : argument(c, 0), &caps, sizeof caps);
    if (error) return finish(c, error, 3);
    for (size_t i = 0; i < MAXPNAMELEN; ++i) wide.name[i] = static_cast<BYTE>(caps.szPname[i]);
    wide.technology = caps.wTechnology, wide.voices = caps.wVoices, wide.notes = caps.wNotes, wide.channels = caps.wChannelMask, wide.support = caps.dwSupport;
    std::memcpy(&M8(argument(c, 1)), &wide, argument(c, 2) < sizeof wide ? argument(c, 2) : sizeof wide);
    finish(c, MMSYSERR_NOERROR, 3);
}
void bridge_midiOutGetErrorTextW(Cpu *c)
{
    char text[128];
    WCHAR *to = argument(c, 1) ? pointer<WCHAR>(argument(c, 1)) : nullptr;
    const uint32_t room = argument(c, 2);
    const MMRESULT error = to && room ? midiOutGetErrorTextA(argument(c, 0), text, sizeof text) : MMSYSERR_INVALPARAM;
    for (uint32_t i = 0; !error && i < room; ++i) if (!(to[i] = i + 1 < room ? static_cast<BYTE>(text[i]) : 0)) break;
    finish(c, error, 3);
}
void bridge_midiOutGetID(Cpu *c)
{
    MIDIOUTCAPSA caps;
    const bool there = argument(c, 0) >= 0x6000 && !midiOutGetDevCapsA(argument(c, 0), &caps, sizeof caps);
    if (there && argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, !there ? MMSYSERR_INVALHANDLE : argument(c, 1) ? MMSYSERR_NOERROR : MMSYSERR_INVALPARAM, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_midi) {
    OWN(midiOutOpen), OWN(midiStreamOpen), {"midiOutClose", close_out<midiOutClose, HMIDIOUT>}, {"midiStreamClose", close_out<midiStreamClose, HMIDISTRM>},
    {"midiOutReset", by_handle<midiOutReset, HMIDIOUT>}, {"midiStreamStop", by_handle<midiStreamStop, HMIDISTRM>},
    {"midiStreamPause", by_handle<midiStreamPause, HMIDISTRM>}, {"midiStreamRestart", by_handle<midiStreamRestart, HMIDISTRM>},
    {"midiOutLongMsg", with_header<midiOutLongMsg, HMIDIOUT>}, {"midiStreamOut", with_header<midiStreamOut, HMIDISTRM>},
    {"midiOutPrepareHeader", with_header<midiOutPrepareHeader, HMIDIOUT>}, {"midiOutUnprepareHeader", with_header<midiOutUnprepareHeader, HMIDIOUT>},
    CALL(midiOutGetNumDevs), OWN(midiOutGetDevCapsA), OWN(midiOutGetDevCapsW), OWN(midiOutGetErrorTextW), OWN(midiOutGetID),
    {"midiOutShortMsg", [](Cpu *c) { finish(c, midiOutShortMsg(handle<HMIDIOUT>(argument(c, 0)), argument(c, 1)), 2); }},
    {"midiOutSetVolume", [](Cpu *c) { finish(c, midiOutSetVolume(handle<HMIDIOUT>(argument(c, 0)), argument(c, 1)), 2); }},
    {"midiOutGetVolume", [](Cpu *c) { finish(c, midiOutGetVolume(handle<HMIDIOUT>(argument(c, 0)), argument(c, 1) ? pointer<DWORD>(argument(c, 1)) : nullptr), 2); }},
    {"midiStreamPosition", [](Cpu *c) { finish(c, midiStreamPosition(handle<HMIDISTRM>(argument(c, 0)), argument(c, 1) ? pointer<MMTIME>(argument(c, 1)) : nullptr, argument(c, 2)), 3); }},
    {"midiStreamProperty", [](Cpu *c) { finish(c, midiStreamProperty(handle<HMIDISTRM>(argument(c, 0)), argument(c, 1) ? pointer<BYTE>(argument(c, 1)) : nullptr, argument(c, 2)), 3); }},
    {nullptr, nullptr},
};
