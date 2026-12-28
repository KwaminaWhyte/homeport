// Older Windows calls the game's shipped DLLs need: palettes, a few user32 messages and multimedia.
#include "bridge.h"
#include "threads.h"

#include <dsound.h>
#include <mmsystem.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

extern "C" void kit_key(WPARAM code, bool down, bool repeat);
extern "C" MMRESULT kit_waveOutOpenNotify(LPHWAVEOUT out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                                          DWORD_PTR instance, DWORD flags,
                                          void (*notify)(void *user, UINT message, WAVEHDR *header, DWORD flags), void *user);
extern "C" MMRESULT kit_waveInOpenNotify(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                                         DWORD_PTR instance, DWORD flags,
                                         void (*notify)(void *user, UINT message, WAVEHDR *header, DWORD flags), void *user);
extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);
extern "C" void bridge_GetDIBits(Cpu *c);
extern "C" void bridge_StretchDIBits(Cpu *c);
#ifndef KEYEVENTF_KEYUP
#define KEYEVENTF_KEYUP 0x0002
#endif

namespace {

// Succeeds like Windows: this kit does not send DLL thread attach/detach notifications at all.
void bridge_GetDriveTypeA(Cpu *c) { finish(c, (uint32_t)GetDriveTypeA(pointer<const char>(argument(c, 0))), 1); }
void bridge_SetCurrentDirectoryA(Cpu *c) { finish(c, (uint32_t)SetCurrentDirectoryA(pointer<const char>(argument(c, 0))), 1); }

void bridge_MessageBoxW(Cpu *c)
{
    int result = MessageBoxW(take<HWND>(argument(c, 0)), pointer<const WCHAR>(argument(c, 1)), pointer<const WCHAR>(argument(c, 2)), argument(c, 3));
    finish(c, (uint32_t)result, 4);
}
// Only repainting is meaningful here: other RDW flags (frame, children, erase) are folded into
// an invalidate plus an optional immediate update, which is what the kit window layer supports.
void bridge_RedrawWindow(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    const RECT *rect = argument(c, 1) ? pointer<const RECT>(argument(c, 1)) : nullptr;
    BOOL result = InvalidateRect(hwnd, rect, TRUE);
    if (argument(c, 3) & 0x0100) UpdateWindow(hwnd); // RDW_UPDATENOW
    finish(c, (uint32_t)result, 4);
}
void bridge_keybd_event(Cpu *c)
{
    kit_key(argument(c, 0), !(argument(c, 2) & KEYEVENTF_KEYUP), false);
    finish(c, 0, 4);
}
void bridge_GetClassLongA(Cpu *c)
{
    finish(c, (uint32_t)GetClassLongPtrA(take<HWND>(argument(c, 0)), (int)argument(c, 1)), 2);
}
void bridge_SetClassLongA(Cpu *c)
{
    finish(c, (uint32_t)SetClassLongPtrA(take<HWND>(argument(c, 0)), (int)argument(c, 1), argument(c, 2)), 3);
}

struct Palette {
    unsigned count;
    PALETTEENTRY entries[256];
};
std::vector<Palette *> palettes;
Palette *palette_at(uint32_t handle)
{
    uint32_t index = handle - 0x40000000u;
    return index < palettes.size() ? palettes[index] : nullptr;
}
void bridge_CreatePalette(Cpu *c)
{
    uint32_t at = argument(c, 0);
    Palette *p = new Palette();
    p->count = M16(at + 2) > 256 ? 256 : M16(at + 2);
    if (at) memcpy(p->entries, &M8(at + 4), p->count * sizeof(PALETTEENTRY));
    palettes.push_back(p);
    finish(c, 0x40000000u + (uint32_t)(palettes.size() - 1), 1);
}
// Palettes are kept for Get/SetPaletteEntries; drawings already use RGB colours, so selecting or
// realizing one changes nothing. Windows returns the previous palette, and the number of entries
// changed (0: none needed changing).
static std::unordered_map<uint32_t, uint32_t> selected_palettes;
void bridge_SelectPalette(Cpu *c)
{
    uint32_t dc = argument(c, 0), palette = argument(c, 1);
    uint32_t before = selected_palettes.count(dc) ? selected_palettes[dc] : 0;
    selected_palettes[dc] = palette;
    finish(c, before, 3);
}
void bridge_RealizePalette(Cpu *c) { finish(c, 0, 1); }
void bridge_GetPaletteEntries(Cpu *c)
{
    Palette *p = palette_at(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), to = argument(c, 3);
    if (!p || !to) return finish(c, 0, 4);
    if (start > p->count) return finish(c, 0, 4);
    if (count > p->count - start) count = p->count - start;
    memcpy(&M8(to), p->entries + start, count * sizeof(PALETTEENTRY));
    finish(c, count, 4);
}
void bridge_SetPaletteEntries(Cpu *c)
{
    Palette *p = palette_at(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), from = argument(c, 3);
    if (!p || !from) return finish(c, 0, 4);
    if (start > p->count) return finish(c, 0, 4);
    if (count > p->count - start) count = p->count - start;
    memcpy(p->entries + start, &M8(from), count * sizeof(PALETTEENTRY));
    finish(c, count, 4);
}
// The kit draws straight to RGB colours and has no system palette; report a neutral gray ramp.
void bridge_GetSystemPaletteEntries(Cpu *c)
{
    uint32_t start = argument(c, 1), count = argument(c, 2), to = argument(c, 3);
    if (!to) return finish(c, 0, 4);
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t v = (uint8_t)((start + i) * 255 / (count ? count - 1 : 1));
        PALETTEENTRY e = {v, v, v, 0};
        memcpy(&M8(to + i * sizeof e), &e, sizeof e);
    }
    finish(c, count, 4);
}
void bridge_midiOutGetDevCapsA(Cpu *c)
{
    MIDIOUTCAPS caps = {};
    UINT size = argument(c, 2);
    MMRESULT result = midiOutGetDevCapsA(argument(c, 0), &caps, sizeof caps);
    if (argument(c, 1) && size) memcpy(&M8(argument(c, 1)), &caps, size < sizeof caps ? size : sizeof caps);
    finish(c, result, 3);
}
void bridge_joyGetPosEx(Cpu *c)
{
    JOYINFOEX info = {};
    if (argument(c, 1)) memcpy(&info, &M8(argument(c, 1)), sizeof info);
    MMRESULT result = joyGetPosEx(argument(c, 0), &info);
    if (argument(c, 1)) memcpy(&M8(argument(c, 1)), &info, sizeof info);
    finish(c, result, 2);
}

// --- WinMM waveOut and waveIn ---
// The guest's 32-bit WAVEHDR is 32 bytes; the kit's packed 64-bit WAVEHDR is 48 bytes.
enum : uint32_t {
    WHDR_DATA = 0, WHDR_LENGTH = 4, WHDR_RECORDED = 8, WHDR_USER = 12,
    WHDR_FLAGS = 16, WHDR_LOOPS = 20, WHDR_NEXT = 24, WHDR_RESERVED = 28, GUEST_WHDR_SIZE = 32
};
struct GuestWaveHeader {
    WAVEHDR host;
    uint32_t guest;
    bool prepared = false;
    uint64_t active_generation = 0;
    std::deque<uint64_t> generations;
};
static_assert(offsetof(GuestWaveHeader, host) == 0 && sizeof(WAVEHDR) == 48, "WAVEHDR layout");
static_assert(sizeof(WAVEFORMATEX) == 18 && sizeof(MMTIME) == 12, "multimedia structure layout");

struct WaveEvent {
    struct WaveOpen *open;
    UINT message;
    uint32_t guest_header;
    DWORD flags;
};
struct WaveOpen {
    uint32_t guest_handle = 0;
    HWAVEOUT host_handle = nullptr;
    UINT callback_type = CALLBACK_NULL;
    uint32_t guest_callback = 0;
    uint32_t guest_instance = 0;
    HANDLE host_event = nullptr;
    HWND host_window = nullptr;
    DWORD thread_id = 0;
    bool closed = false;
    std::unordered_set<uint32_t> pending;
};
static std::unordered_map<uint32_t, WaveOpen *> wave_opens;
static std::unordered_map<uint32_t, GuestWaveHeader *> wave_headers;
static std::mutex wave_events_mutex;
static std::deque<WaveEvent> wave_events;
static std::atomic<int> wave_active{0};
static uint64_t next_wave_generation = 1;

static WaveOpen *open_at(uint32_t guest)
{
    auto found = wave_opens.find(guest);
    return found == wave_opens.end() ? nullptr : found->second;
}

static GuestWaveHeader *header_at(uint32_t address)
{
    GuestWaveHeader *&entry = wave_headers[address];
    if (!entry) {
        entry = new GuestWaveHeader{};
        entry->guest = address;
    }
    return entry;
}

static void load_header_fields(GuestWaveHeader *g)
{
    uint32_t at = g->guest;
    WAVEHDR &h = g->host;
    uint32_t data = M32(at + WHDR_DATA);
    h.lpData = data ? pointer<char>(data) : nullptr;
    h.dwBufferLength = M32(at + WHDR_LENGTH);
    h.dwBytesRecorded = M32(at + WHDR_RECORDED);
    h.dwUser = M32(at + WHDR_USER);
    h.dwLoops = M32(at + WHDR_LOOPS);
    uint32_t next = M32(at + WHDR_NEXT);
    h.lpNext = next ? reinterpret_cast<WAVEHDR *>(pointer<char>(next)) : nullptr;
    h.reserved = M32(at + WHDR_RESERVED);
}

// WAVEFORMATEX has the same 18-byte layout on 32-bit Windows and the kit; the WAVEFORMATEXTENSIBLE
// extension (wValidBitsPerSample, dwChannelMask, SubFormat) follows at byte 18 and is carried in extra.
struct GuestWaveFormat {
    WAVEFORMATEX format;
    uint8_t extra[96];
};
static_assert(sizeof(WAVEFORMATEX) == 18 && offsetof(GuestWaveFormat, extra) == 18, "WAVEFORMATEX layout");
static const WAVEFORMATEX *guest_format(uint32_t address, GuestWaveFormat *storage)
{
    memset(storage, 0, sizeof *storage);
    if (!address) return nullptr;
    // PCMWAVEFORMAT is 16 bytes and has no cbSize; WAVEFORMATEX adds 2.
    memcpy(&storage->format, &M8(address), 16);
    storage->format.cbSize = 0;
    if (storage->format.wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        WORD cb = M16(address + 16);
        storage->format.cbSize = cb;
        size_t copy = cb < sizeof storage->extra ? cb : sizeof storage->extra;
        if (copy) memcpy(storage->extra, &M8(address + 18), copy);
    }
    return &storage->format;
}

static bool wave_events_pending()
{
    std::lock_guard<std::mutex> lock(wave_events_mutex);
    return !wave_events.empty();
}

static void wave_bridge_notify(void *user, UINT message, WAVEHDR *header, DWORD flags)
{
    WaveEvent event = {static_cast<WaveOpen *>(user), message, 0, flags};
    if (header) event.guest_header = reinterpret_cast<GuestWaveHeader *>(header)->guest;
    std::lock_guard<std::mutex> lock(wave_events_mutex);
    wave_events.push_back(event);
}

static void process_wave_event(const WaveEvent &event)
{
    WaveOpen *open = event.open;
    if (event.message == WOM_DONE) {
        GuestWaveHeader *header = nullptr;
        if (event.guest_header) {
            auto found = wave_headers.find(event.guest_header);
            if (found != wave_headers.end()) header = found->second;
        }
        bool current = false;
        if (header && !header->generations.empty()) {
            uint64_t generation = header->generations.front();
            header->generations.pop_front();
            current = generation == header->active_generation;
            if (current) header->active_generation = 0;
        }
        if (event.guest_header && current) M32(event.guest_header + WHDR_FLAGS) = event.flags;
        if (open) {
            if (event.guest_header) open->pending.erase(event.guest_header);
            int before = wave_active.fetch_sub(1);
            if (before <= 0) wave_active.store(0);
        }
    }
    if (open) {
        if (open->callback_type == CALLBACK_EVENT) {
            if (open->host_event) SetEvent(open->host_event);
        } else if (open->callback_type == CALLBACK_FUNCTION && open->guest_callback) {
            const uint32_t arguments[] = {open->guest_handle, event.message, open->guest_instance,
                                          event.message == WOM_DONE ? event.guest_header : 0u, 0u};
            guest_callback(open->guest_callback, arguments, 5);
        } else if (open->callback_type == CALLBACK_WINDOW) {
            if (open->host_window) PostMessageA(open->host_window, event.message, (WPARAM)open->guest_handle, (LPARAM)event.guest_header);
        } else if (open->callback_type == CALLBACK_THREAD) {
            if (open->thread_id) kit_post_thread_message(open->thread_id, event.message, (WPARAM)open->guest_handle, (LPARAM)event.guest_header);
        }
        if (event.message == WOM_CLOSE) {
            auto found = wave_opens.find(open->guest_handle);
            if (found != wave_opens.end() && found->second == open) wave_opens.erase(found);
            delete open;
        }
    }
}

struct WaveInOpen {
    uint32_t guest_handle = 0;
    HWAVEIN host_handle = nullptr;
    UINT callback_type = CALLBACK_NULL;
    uint32_t guest_callback = 0;
    uint32_t guest_instance = 0;
    HANDLE host_event = nullptr;
    HWND host_window = nullptr;
    DWORD thread_id = 0;
    bool closed = false;
    std::unordered_set<uint32_t> pending;
};
struct WaveInEvent {
    WaveInOpen *open;
    UINT message;
    uint32_t guest_header;
    DWORD flags;
};
static std::unordered_map<uint32_t, WaveInOpen *> wavein_opens;
static std::mutex wavein_events_mutex;
static std::deque<WaveInEvent> wavein_events;

static WaveInOpen *in_open_at(uint32_t guest)
{
    auto found = wavein_opens.find(guest);
    return found == wavein_opens.end() ? nullptr : found->second;
}

static bool wavein_events_pending()
{
    std::lock_guard<std::mutex> lock(wavein_events_mutex);
    return !wavein_events.empty();
}

static void wavein_bridge_notify(void *user, UINT message, WAVEHDR *header, DWORD flags)
{
    WaveInEvent event = {static_cast<WaveInOpen *>(user), message, 0, flags};
    if (header) event.guest_header = reinterpret_cast<GuestWaveHeader *>(header)->guest;
    std::lock_guard<std::mutex> lock(wavein_events_mutex);
    wavein_events.push_back(event);
}

static void process_wavein_event(const WaveInEvent &event)
{
    WaveInOpen *open = event.open;
    if (event.message == WIM_DATA && event.guest_header) {
        auto found = wave_headers.find(event.guest_header);
        if (found != wave_headers.end()) {
            GuestWaveHeader *g = found->second;
            M32(event.guest_header + WHDR_RECORDED) = g->host.dwBytesRecorded;
            M32(event.guest_header + WHDR_FLAGS) = g->host.dwFlags;
        }
        if (open) open->pending.erase(event.guest_header);
    }
    if (!open) return;
    if (open->callback_type == CALLBACK_EVENT) {
        if (open->host_event) SetEvent(open->host_event);
    } else if (open->callback_type == CALLBACK_FUNCTION && open->guest_callback) {
        const uint32_t arguments[] = {open->guest_handle, event.message, open->guest_instance,
                                      event.message == WIM_DATA ? event.guest_header : 0u, 0u};
        guest_callback(open->guest_callback, arguments, 5);
    } else if (open->callback_type == CALLBACK_WINDOW) {
        if (open->host_window) PostMessageA(open->host_window, event.message, (WPARAM)open->guest_handle, (LPARAM)event.guest_header);
    } else if (open->callback_type == CALLBACK_THREAD) {
        if (open->thread_id) kit_post_thread_message(open->thread_id, event.message, (WPARAM)open->guest_handle, (LPARAM)event.guest_header);
    }
    if (event.message == WIM_CLOSE) {
        auto found = wavein_opens.find(open->guest_handle);
        if (found != wavein_opens.end() && found->second == open) wavein_opens.erase(found);
        delete open;
    }
}

static void start_wave_helper()
{
    static bool started;
    if (started) return;
    started = true;
    guest_helper([]() -> uint32_t {
        for (;;) {
            bool ready = guest_wait([] {
                bool pending = wave_events_pending() || wavein_events_pending();
                bool active = wave_active.load(std::memory_order_relaxed) > 0 || !wave_opens.empty() || !wavein_opens.empty();
                guest_waits_outside(pending || active);
                return pending;
            }, INFINITE);
            if (!ready) continue;
            for (;;) {
                WaveEvent event;
                {
                    std::lock_guard<std::mutex> lock(wave_events_mutex);
                    if (wave_events.empty()) break;
                    event = wave_events.front();
                    wave_events.pop_front();
                }
                process_wave_event(event);
            }
            for (;;) {
                WaveInEvent event;
                {
                    std::lock_guard<std::mutex> lock(wavein_events_mutex);
                    if (wavein_events.empty()) break;
                    event = wavein_events.front();
                    wavein_events.pop_front();
                }
                process_wavein_event(event);
            }
        }
    });
}

static HWAVEOUT handle_for(uint32_t guest)
{
    WaveOpen *open = open_at(guest);
    return open && !open->closed ? open->host_handle : (HWAVEOUT)(uintptr_t)guest;
}

static void bridge_waveOutGetNumDevs(Cpu *c) { finish(c, waveOutGetNumDevs(), 0); }

static void bridge_waveOutGetDevCapsA(Cpu *c)
{
    uint32_t device = argument(c, 0), caps_at = argument(c, 1), size = argument(c, 2);
    UINT_PTR id = device;
    if (WaveOpen *open = open_at(device)) id = (UINT_PTR)(uintptr_t)open->host_handle;
    WAVEOUTCAPSA caps = {};
    MMRESULT result = waveOutGetDevCapsA(id, caps_at ? &caps : nullptr, size);
    if (result == MMSYSERR_NOERROR && caps_at && size) {
        UINT copy = size < sizeof caps ? size : sizeof caps;
        memcpy(&M8(caps_at), &caps, copy);
    }
    finish(c, result, 3);
}
static void bridge_waveOutGetDevCapsW(Cpu *c)
{
    uint32_t device = argument(c, 0), caps_at = argument(c, 1), size = argument(c, 2);
    UINT_PTR id = device;
    if (WaveOpen *open = open_at(device)) id = (UINT_PTR)(uintptr_t)open->host_handle;
    WAVEOUTCAPSW caps = {};
    MMRESULT result = waveOutGetDevCapsW(id, caps_at ? &caps : nullptr, size);
    if (result == MMSYSERR_NOERROR && caps_at && size) {
        UINT copy = size < sizeof caps ? size : sizeof caps;
        memcpy(&M8(caps_at), &caps, copy);
    }
    finish(c, result, 3);
}
static void bridge_waveOutOpen(Cpu *c)
{
    uint32_t out_at = argument(c, 0), device = argument(c, 1), format_at = argument(c, 2);
    uint32_t callback = argument(c, 3), instance = argument(c, 4), flags = argument(c, 5);
    if (out_at) M32(out_at) = 0;
    UINT type = flags & CALLBACK_TYPEMASK;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT &&
        type != CALLBACK_WINDOW && type != CALLBACK_THREAD) {
        finish(c, MMSYSERR_NOTSUPPORTED, 6);
        return;
    }
    GuestWaveFormat storage;
    const WAVEFORMATEX *format = guest_format(format_at, &storage);
    DWORD kit_flags = (flags & ~(DWORD)CALLBACK_TYPEMASK) | CALLBACK_NULL;
    if (!(flags & WAVE_FORMAT_QUERY) && type != CALLBACK_NULL && !callback) {
        finish(c, MMSYSERR_INVALPARAM, 6);
        return;
    }
    if (flags & WAVE_FORMAT_QUERY) {
        MMRESULT result = waveOutOpen(nullptr, device, format, 0, 0, kit_flags);
        finish(c, result, 6);
        return;
    }
    if (!out_at || !format_at) {
        MMRESULT result = waveOutOpen(nullptr, device, format, 0, 0, kit_flags);
        finish(c, result, 6);
        return;
    }
    WaveOpen *open = new WaveOpen;
    open->callback_type = type;
    open->guest_callback = callback;
    open->guest_instance = instance;
    if (type == CALLBACK_EVENT && callback) open->host_event = static_cast<HANDLE>(object_of(callback));
    else if (type == CALLBACK_WINDOW && callback) open->host_window = static_cast<HWND>(object_of(callback));
    else if (type == CALLBACK_THREAD) open->thread_id = callback;
    HWAVEOUT host = nullptr;
    MMRESULT result = kit_waveOutOpenNotify(&host, device, format, 0, 0, kit_flags, wave_bridge_notify, open);
    if (result != MMSYSERR_NOERROR) {
        delete open;
        finish(c, result, 6);
        return;
    }
    open->host_handle = host;
    open->guest_handle = number_of(host);
    wave_opens[open->guest_handle] = open;
    M32(out_at) = open->guest_handle;
    start_wave_helper();
    finish(c, MMSYSERR_NOERROR, 6);
}
static void bridge_waveOutClose(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    MMRESULT result = waveOutClose(open->host_handle);
    if (result == MMSYSERR_NOERROR) open->closed = true;
    finish(c, result, 1);
}
static void bridge_waveOutPrepareHeader(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, MMSYSERR_INVALPARAM, 3);
    GuestWaveHeader *g = header_at(header);
    load_header_fields(g);
    if (!g->prepared) {
        uint32_t given = M32(header + WHDR_FLAGS);
        g->host.dwFlags = given & (WHDR_BEGINLOOP | WHDR_ENDLOOP);
    }
    MMRESULT result = waveOutPrepareHeader(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR) {
        g->prepared = true;
        M32(header + WHDR_FLAGS) = g->host.dwFlags;
    }
    finish(c, result, 3);
}
static void bridge_waveOutUnprepareHeader(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, WAVERR_STILLPLAYING, 3);
    auto found = wave_headers.find(header);
    if (found == wave_headers.end()) {
        WAVEHDR untouched = {};
        MMRESULT result = waveOutUnprepareHeader(open->host_handle, &untouched, sizeof(WAVEHDR));
        finish(c, result, 3);
        return;
    }
    GuestWaveHeader *g = found->second;
    bool was_prepared = g->prepared;
    MMRESULT result = waveOutUnprepareHeader(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR && was_prepared) {
        g->prepared = false;
        M32(header + WHDR_FLAGS) = g->host.dwFlags;
    }
    finish(c, result, 3);
}
static void bridge_waveOutWrite(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, MMSYSERR_INVALPARAM, 3);
    GuestWaveHeader *g = header_at(header);
    load_header_fields(g);
    uint32_t given = M32(header + WHDR_FLAGS);
    g->host.dwFlags = (g->prepared ? WHDR_PREPARED : 0) | (given & (WHDR_BEGINLOOP | WHDR_ENDLOOP));
    uint32_t queued = g->host.dwFlags | WHDR_INQUEUE;
    MMRESULT result = waveOutWrite(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR) {
        M32(header + WHDR_FLAGS) = queued;
        uint64_t generation = next_wave_generation++;
        g->active_generation = generation;
        g->generations.push_back(generation);
        if (open->pending.insert(header).second) wave_active.fetch_add(1);
    }
    finish(c, result, 3);
}
static void bridge_waveOutReset(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    MMRESULT result = waveOutReset(open->host_handle);
    if (result == MMSYSERR_NOERROR) {
        for (uint32_t header : open->pending) {
            auto found = wave_headers.find(header);
            if (found != wave_headers.end()) {
                M32(header + WHDR_FLAGS) = found->second->host.dwFlags;
                found->second->active_generation = 0; // its pending done event is superseded
            }
        }
        open->pending.clear();
    }
    finish(c, result, 1);
}
static void bridge_waveOutPause(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    finish(c, waveOutPause(open->host_handle), 1);
}
static void bridge_waveOutRestart(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    finish(c, waveOutRestart(open->host_handle), 1);
}
static void bridge_waveOutBreakLoop(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    finish(c, waveOutBreakLoop(open->host_handle), 1);
}
static void bridge_waveOutGetPosition(Cpu *c)
{
    WaveOpen *open = open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t time_at = argument(c, 1), size = argument(c, 2);
    MMTIME time = {};
    if (time_at) memcpy(&time, &M8(time_at), sizeof time);
    MMRESULT result = waveOutGetPosition(open->host_handle, time_at ? &time : nullptr, size);
    if (result == MMSYSERR_NOERROR && time_at) memcpy(&M8(time_at), &time, sizeof time);
    finish(c, result, 3);
}
static void bridge_waveOutGetVolume(Cpu *c)
{
    HWAVEOUT handle = handle_for(argument(c, 0));
    uint32_t volume_at = argument(c, 1);
    DWORD volume = 0;
    MMRESULT result = waveOutGetVolume(handle, volume_at ? &volume : nullptr);
    if (result == MMSYSERR_NOERROR && volume_at) M32(volume_at) = volume;
    finish(c, result, 2);
}
static void bridge_waveOutSetVolume(Cpu *c)
{
    finish(c, waveOutSetVolume(handle_for(argument(c, 0)), argument(c, 1)), 2);
}
static void bridge_waveOutMessage(Cpu *c)
{
    finish(c, waveOutMessage(handle_for(argument(c, 0)), argument(c, 1), argument(c, 2), argument(c, 3)), 4);
}

static void bridge_waveInGetNumDevs(Cpu *c) { finish(c, waveInGetNumDevs(), 0); }
static void bridge_waveInGetDevCapsA(Cpu *c)
{
    WAVEINCAPSA caps = {};
    uint32_t caps_at = argument(c, 1), size = argument(c, 2);
    MMRESULT result = waveInGetDevCapsA(argument(c, 0), caps_at ? &caps : nullptr, size);
    if (result == MMSYSERR_NOERROR && caps_at && size) {
        UINT copy = size < sizeof caps ? size : sizeof caps;
        memcpy(&M8(caps_at), &caps, copy);
    }
    finish(c, result, 3);
}
static void bridge_waveInGetDevCapsW(Cpu *c)
{
    WAVEINCAPSW caps = {};
    uint32_t caps_at = argument(c, 1), size = argument(c, 2);
    MMRESULT result = waveInGetDevCapsW(argument(c, 0), caps_at ? &caps : nullptr, size);
    if (result == MMSYSERR_NOERROR && caps_at && size) {
        UINT copy = size < sizeof caps ? size : sizeof caps;
        memcpy(&M8(caps_at), &caps, copy);
    }
    finish(c, result, 3);
}
static void bridge_waveInOpen(Cpu *c)
{
    uint32_t out_at = argument(c, 0), device = argument(c, 1), format_at = argument(c, 2);
    uint32_t callback = argument(c, 3), instance = argument(c, 4), flags = argument(c, 5);
    if (out_at) M32(out_at) = 0;
    UINT type = flags & CALLBACK_TYPEMASK;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT &&
        type != CALLBACK_WINDOW && type != CALLBACK_THREAD) {
        finish(c, MMSYSERR_NOTSUPPORTED, 6);
        return;
    }
    GuestWaveFormat storage;
    const WAVEFORMATEX *format = guest_format(format_at, &storage);
    DWORD kit_flags = (flags & ~(DWORD)CALLBACK_TYPEMASK) | CALLBACK_NULL;
    if (!(flags & WAVE_FORMAT_QUERY) && type != CALLBACK_NULL && !callback) {
        finish(c, MMSYSERR_INVALPARAM, 6);
        return;
    }
    if ((flags & WAVE_FORMAT_QUERY) || !out_at || !format_at) {
        MMRESULT result = waveInOpen(nullptr, device, format, 0, 0, kit_flags);
        finish(c, result, 6);
        return;
    }
    WaveInOpen *open = new WaveInOpen;
    open->callback_type = type;
    open->guest_callback = callback;
    open->guest_instance = instance;
    if (type == CALLBACK_EVENT && callback) open->host_event = static_cast<HANDLE>(object_of(callback));
    else if (type == CALLBACK_WINDOW && callback) open->host_window = static_cast<HWND>(object_of(callback));
    else if (type == CALLBACK_THREAD) open->thread_id = callback;
    HWAVEIN host = nullptr;
    MMRESULT result = kit_waveInOpenNotify(&host, device, format, 0, 0, kit_flags, wavein_bridge_notify, open);
    if (result != MMSYSERR_NOERROR) {
        delete open;
        finish(c, result, 6);
        return;
    }
    open->host_handle = host;
    open->guest_handle = number_of(host);
    wavein_opens[open->guest_handle] = open;
    M32(out_at) = open->guest_handle;
    start_wave_helper();
    finish(c, MMSYSERR_NOERROR, 6);
}
static HWAVEIN in_handle_for(uint32_t guest)
{
    WaveInOpen *open = in_open_at(guest);
    return open && !open->closed ? open->host_handle : (HWAVEIN)(uintptr_t)guest;
}
static void bridge_waveInClose(Cpu *c)
{
    WaveInOpen *open = in_open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    MMRESULT result = waveInClose(open->host_handle);
    if (result == MMSYSERR_NOERROR) open->closed = true;
    finish(c, result, 1);
}
static void bridge_waveInPrepareHeader(Cpu *c)
{
    WaveInOpen *open = in_open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, MMSYSERR_INVALPARAM, 3);
    GuestWaveHeader *g = header_at(header);
    load_header_fields(g);
    if (!g->prepared) g->host.dwFlags = 0;
    MMRESULT result = waveInPrepareHeader(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR) {
        g->prepared = true;
        M32(header + WHDR_FLAGS) = g->host.dwFlags;
    }
    finish(c, result, 3);
}
static void bridge_waveInUnprepareHeader(Cpu *c)
{
    WaveInOpen *open = in_open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, WAVERR_STILLPLAYING, 3);
    auto found = wave_headers.find(header);
    if (found == wave_headers.end()) {
        WAVEHDR untouched = {};
        finish(c, waveInUnprepareHeader(open->host_handle, &untouched, sizeof(WAVEHDR)), 3);
        return;
    }
    GuestWaveHeader *g = found->second;
    bool was_prepared = g->prepared;
    MMRESULT result = waveInUnprepareHeader(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR && was_prepared) {
        g->prepared = false;
        M32(header + WHDR_FLAGS) = g->host.dwFlags;
    }
    finish(c, result, 3);
}
static void bridge_waveInAddBuffer(Cpu *c)
{
    WaveInOpen *open = in_open_at(argument(c, 0));
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 3);
    uint32_t header = argument(c, 1), size = argument(c, 2);
    if (!header || size != GUEST_WHDR_SIZE) return finish(c, MMSYSERR_INVALPARAM, 3);
    if (open->pending.count(header)) return finish(c, MMSYSERR_INVALPARAM, 3);
    GuestWaveHeader *g = header_at(header);
    load_header_fields(g);
    g->host.dwBytesRecorded = 0;
    g->host.dwFlags = g->prepared ? WHDR_PREPARED : 0;
    MMRESULT result = waveInAddBuffer(open->host_handle, &g->host, sizeof(WAVEHDR));
    if (result == MMSYSERR_NOERROR) {
        M32(header + WHDR_RECORDED) = g->host.dwBytesRecorded;
        M32(header + WHDR_FLAGS) = g->host.dwFlags;
        open->pending.insert(header);
    }
    finish(c, result, 3);
}
static void bridge_waveInStart(Cpu *c) { finish(c, waveInStart(in_handle_for(argument(c, 0))), 1); }
static void bridge_waveInStop(Cpu *c) { finish(c, waveInStop(in_handle_for(argument(c, 0))), 1); }
static void bridge_waveInReset(Cpu *c)
{
    uint32_t guest = argument(c, 0);
    WaveInOpen *open = in_open_at(guest);
    if (!open || open->closed) return finish(c, MMSYSERR_INVALHANDLE, 1);
    MMRESULT result = waveInReset(open->host_handle);
    if (result == MMSYSERR_NOERROR) {
        for (uint32_t header : open->pending) {
            auto found = wave_headers.find(header);
            if (found == wave_headers.end()) continue;
            GuestWaveHeader *g = found->second;
            M32(header + WHDR_RECORDED) = g->host.dwBytesRecorded;
            M32(header + WHDR_FLAGS) = g->host.dwFlags;
        }
        open->pending.clear();
    }
    finish(c, result, 1);
}
static void bridge_waveInGetPosition(Cpu *c)
{
    uint32_t time_at = argument(c, 1), size = argument(c, 2);
    MMTIME time = {};
    if (time_at) memcpy(&time, &M8(time_at), sizeof time);
    MMRESULT result = waveInGetPosition(in_handle_for(argument(c, 0)), time_at ? &time : nullptr, size);
    if (result == MMSYSERR_NOERROR && time_at) memcpy(&M8(time_at), &time, sizeof time);
    finish(c, result, 3);
}
static void bridge_waveInMessage(Cpu *c)
{
    finish(c, waveInMessage(in_handle_for(argument(c, 0)), argument(c, 1), argument(c, 2), argument(c, 3)), 4);
}
static void bridge_waveInWrite(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }

// --- MCI: converts the guest's 32-bit parameter blocks to the kit's layout ---
static DWORD_PTR guest_window(uint32_t window)
{
    return window ? (DWORD_PTR)(uintptr_t)object_of(window) : 0;
}
static void bridge_mciSendCommandA(Cpu *c)
{
    uint32_t device = argument(c, 0), message = argument(c, 1), flags = argument(c, 2), parameter = argument(c, 3);
    MCIERROR result;
    switch (message) {
    case MCI_OPEN: {
        MCI_OPEN_PARMSA p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.wDeviceID = M32(parameter + 4);
            uint32_t type = M32(parameter + 8), element = M32(parameter + 12), alias = M32(parameter + 16);
            if (flags & MCI_OPEN_TYPE_ID) p.lpstrDeviceType = reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(type));
            else p.lpstrDeviceType = type ? pointer<const char>(type) : nullptr;
            p.lpstrElementName = element ? pointer<const char>(element) : nullptr;
            p.lpstrAlias = alias ? pointer<const char>(alias) : nullptr;
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        if (parameter && !result) M32(parameter + 4) = p.wDeviceID;
        break;
    }
    case MCI_PLAY: {
        MCI_PLAY_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.dwFrom = M32(parameter + 4);
            p.dwTo = M32(parameter + 8);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    case MCI_SEEK: {
        MCI_SEEK_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.dwTo = M32(parameter + 4);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    case MCI_STATUS: {
        MCI_STATUS_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.dwReturn = M32(parameter + 4);
            p.dwItem = M32(parameter + 8);
            p.dwTrack = M32(parameter + 12);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        if (parameter && !result) M32(parameter + 4) = (uint32_t)p.dwReturn;
        break;
    }
    case MCI_GETDEVCAPS: {
        MCI_GETDEVCAPS_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.dwReturn = M32(parameter + 4);
            p.dwItem = M32(parameter + 8);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        if (parameter && !result) M32(parameter + 4) = p.dwReturn;
        break;
    }
    case MCI_INFO: {
        MCI_INFO_PARMSA p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            uint32_t text = M32(parameter + 4);
            p.lpstrReturn = text ? pointer<char>(text) : nullptr;
            p.dwRetSize = M32(parameter + 8);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    case MCI_SET: {
        MCI_SET_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.dwTimeFormat = M32(parameter + 4);
            p.dwAudio = M32(parameter + 8);
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    case MCI_BREAK: {
        MCI_BREAK_PARMS p = {};
        if (parameter) {
            p.dwCallback = guest_window(M32(parameter));
            p.nVirtKey = (int)M32(parameter + 4);
            uint32_t window = M32(parameter + 8);
            p.hwndBreak = window ? static_cast<HWND>(object_of(window)) : nullptr;
        }
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    case MCI_CLOSE:
    case MCI_STOP:
    case MCI_PAUSE:
    case MCI_RESUME: {
        MCI_GENERIC_PARMS p = {};
        if (parameter) p.dwCallback = guest_window(M32(parameter));
        result = mciSendCommandA(device, message, flags, parameter ? (DWORD_PTR)(uintptr_t)&p : 0);
        break;
    }
    default:
        result = mciSendCommandA(device, message, flags, 0);
        break;
    }
    finish(c, result, 4);
}
static void bridge_mciSendStringA(Cpu *c)
{
    uint32_t command = argument(c, 0), out = argument(c, 1), size = argument(c, 2), callback = argument(c, 3);
    HWND window = callback ? static_cast<HWND>(object_of(callback)) : nullptr;
    MCIERROR result = mciSendStringA(command ? pointer<const char>(command) : nullptr, out ? pointer<char>(out) : nullptr, size, window);
    finish(c, result, 4);
}
static void bridge_mciGetDeviceIDA(Cpu *c)
{
    uint32_t name = argument(c, 0);
    finish(c, mciGetDeviceIDA(name ? pointer<const char>(name) : nullptr), 1);
}
static void bridge_mciGetErrorStringA(Cpu *c)
{
    uint32_t text = argument(c, 1);
    finish(c, mciGetErrorStringA(argument(c, 0), text ? pointer<char>(text) : nullptr, argument(c, 2)), 3);
}

}

BRIDGE_TABLE(guest_bridge_legacy) {
    {"GetDriveTypeA", bridge_GetDriveTypeA}, {"SetCurrentDirectoryA", bridge_SetCurrentDirectoryA},
    {"mciSendCommandA", bridge_mciSendCommandA}, {"mciSendStringA", bridge_mciSendStringA},
    {"mciGetDeviceIDA", bridge_mciGetDeviceIDA}, {"mciGetErrorStringA", bridge_mciGetErrorStringA},
    {"MessageBoxW", bridge_MessageBoxW}, {"RedrawWindow", bridge_RedrawWindow}, {"keybd_event", bridge_keybd_event},
    {"GetClassLongA", bridge_GetClassLongA}, {"SetClassLongA", bridge_SetClassLongA},
    {"CreatePalette", bridge_CreatePalette}, {"SelectPalette", bridge_SelectPalette}, {"RealizePalette", bridge_RealizePalette},
    {"GetPaletteEntries", bridge_GetPaletteEntries}, {"SetPaletteEntries", bridge_SetPaletteEntries},
    {"GetSystemPaletteEntries", bridge_GetSystemPaletteEntries}, {"GetDIBits", bridge_GetDIBits},
    {"StretchDIBits", bridge_StretchDIBits},
    CALL(midiOutShortMsg), CALL(midiOutSetVolume), CALL(midiOutClose), CALL(midiOutOpen), CALL(midiOutGetNumDevs),
    {"midiOutGetDevCapsA", bridge_midiOutGetDevCapsA}, {"joyGetPosEx", bridge_joyGetPosEx},
    {"waveOutGetNumDevs", bridge_waveOutGetNumDevs},
    {"waveOutGetDevCapsA", bridge_waveOutGetDevCapsA}, {"waveOutGetDevCapsW", bridge_waveOutGetDevCapsW},
    {"waveOutOpen", bridge_waveOutOpen}, {"waveOutClose", bridge_waveOutClose},
    {"waveOutPrepareHeader", bridge_waveOutPrepareHeader}, {"waveOutUnprepareHeader", bridge_waveOutUnprepareHeader},
    {"waveOutWrite", bridge_waveOutWrite}, {"waveOutReset", bridge_waveOutReset},
    {"waveOutPause", bridge_waveOutPause}, {"waveOutRestart", bridge_waveOutRestart},
    {"waveOutBreakLoop", bridge_waveOutBreakLoop}, {"waveOutGetPosition", bridge_waveOutGetPosition},
    {"waveOutGetVolume", bridge_waveOutGetVolume}, {"waveOutSetVolume", bridge_waveOutSetVolume},
    {"waveOutMessage", bridge_waveOutMessage},
    {"waveInGetNumDevs", bridge_waveInGetNumDevs},
    {"waveInGetDevCapsA", bridge_waveInGetDevCapsA}, {"waveInGetDevCapsW", bridge_waveInGetDevCapsW},
    {"waveInOpen", bridge_waveInOpen}, {"waveInClose", bridge_waveInClose},
    {"waveInPrepareHeader", bridge_waveInPrepareHeader}, {"waveInUnprepareHeader", bridge_waveInUnprepareHeader},
    {"waveInAddBuffer", bridge_waveInAddBuffer}, {"waveInStart", bridge_waveInStart}, {"waveInStop", bridge_waveInStop},
    {"waveInReset", bridge_waveInReset}, {"waveInGetPosition", bridge_waveInGetPosition},
    {"waveInMessage", bridge_waveInMessage}, {"waveInWrite", bridge_waveInWrite},
    {nullptr, nullptr},
};
