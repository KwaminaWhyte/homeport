// A 32-bit Windows program that plays buffers through WinMM waveOut and asks waveIn and MCI for their answers.
// Its exit code is the number of failures.
#include "report.h"

typedef unsigned int u32ptr;
typedef unsigned short u16;
typedef unsigned char u8;

#pragma pack(push, 1)
struct WaveFormat { u16 tag, channels; u32 rate, avg; u16 align, bits, extra; };
struct WaveFormatExt { WaveFormat fmt; u16 valid; u32 mask; u8 sub[16]; };
struct WaveHdr { char *data; u32 length, recorded, user, flags, loops; void *next; u32 reserved; };
struct WaveOutCaps { u16 mid, pid; u32 version; char name[32]; u32 formats; u16 channels, reserved; u32 support; };
struct WaveOutCapsW { u16 mid, pid; u32 version; u16 name[32]; u32 formats; u16 channels, reserved; u32 support; };
struct WaveInCaps { u16 mid, pid; u32 version; char name[32]; u32 formats; u16 channels, reserved; };
struct WaveInCapsW { u16 mid, pid; u32 version; u16 name[32]; u32 formats; u16 channels, reserved; };
struct MmTime { u32 type; union { u32 ms, sample, cb, ticks; struct { u8 hour, min, sec, frame, fps, dummy, pad[2]; } smpte; } u; };
struct OpenParms { u32 callback, device, type, element, alias; };
struct SeekParms { u32 callback, to; };
struct PlayParms { u32 callback, from, to; };
struct WndClassA { u32 style; void *proc; int class_extra, window_extra; void *instance, *icon, *cursor, *background; const char *menu_name, *class_name; };
#pragma pack(pop)
static_assert(sizeof(WaveFormat) == 18 && sizeof(WaveFormatExt) == 40 && sizeof(WaveHdr) == 32 && sizeof(WaveOutCaps) == 52
    && sizeof(WaveOutCapsW) == 84 && sizeof(WaveInCaps) == 48 && sizeof(WaveInCapsW) == 80 && sizeof(MmTime) == 12
    && sizeof(OpenParms) == 20, "as on Windows");

API u32 __stdcall waveOutGetNumDevs();
API u32 __stdcall waveOutGetDevCapsA(u32 device, WaveOutCaps *caps, u32 size);
API u32 __stdcall waveOutGetDevCapsW(u32 device, WaveOutCapsW *caps, u32 size);
API u32 __stdcall waveOutOpen(u32 *out, u32 device, const WaveFormat *format, u32 callback, u32 instance, u32 flags);
API u32 __stdcall waveOutClose(u32 out);
API u32 __stdcall waveOutPrepareHeader(u32 out, WaveHdr *header, u32 size);
API u32 __stdcall waveOutUnprepareHeader(u32 out, WaveHdr *header, u32 size);
API u32 __stdcall waveOutWrite(u32 out, WaveHdr *header, u32 size);
API u32 __stdcall waveOutReset(u32 out);
API u32 __stdcall waveOutPause(u32 out);
API u32 __stdcall waveOutRestart(u32 out);
API u32 __stdcall waveOutBreakLoop(u32 out);
API u32 __stdcall waveOutGetPosition(u32 out, MmTime *time, u32 size);
API u32 __stdcall waveOutGetVolume(u32 out, u32 *volume);
API u32 __stdcall waveOutSetVolume(u32 out, u32 volume);
API u32 __stdcall waveInGetNumDevs();
API u32 __stdcall waveInGetDevCapsA(u32 device, WaveInCaps *caps, u32 size);
API u32 __stdcall waveInGetDevCapsW(u32 device, WaveInCapsW *caps, u32 size);
API u32 __stdcall waveInOpen(u32 *out, u32 device, const WaveFormat *format, u32 callback, u32 instance, u32 flags);
API u32 __stdcall waveInClose(u32 in);
API u32 __stdcall waveInPrepareHeader(u32 in, WaveHdr *header, u32 size);
API u32 __stdcall waveInUnprepareHeader(u32 in, WaveHdr *header, u32 size);
API u32 __stdcall waveInAddBuffer(u32 in, WaveHdr *header, u32 size);
API u32 __stdcall waveInStart(u32 in);
API u32 __stdcall waveInStop(u32 in);
API u32 __stdcall waveInReset(u32 in);
API u32 __stdcall waveInGetPosition(u32 in, MmTime *time, u32 size);
API u32 __stdcall waveInMessage(u32 in, u32 message, u32 first, u32 second);
API u32 __stdcall mciSendStringA(const char *command, char *out, u32 size, HANDLE callback);
API u32 __stdcall mciSendCommandA(u32 device, u32 message, u32 flags, u32 parms);
API u32 __stdcall mciGetDeviceIDA(const char *name);
API int __stdcall mciGetErrorStringA(u32 error, char *text, u32 size);
API u32 __stdcall RegisterClassA(const WndClassA *kind);
API HANDLE __stdcall CreateWindowExA(u32 ex_style, const char *kind, const char *title, u32 style, int x, int y, int width,
                                     int height, HANDLE parent, HANDLE menu, HANDLE instance, void *parameter);
API int __stdcall DefWindowProcA(HANDLE hwnd, u32 message, u32 wparam, u32 lparam);
API int __stdcall PeekMessageA(Message *message, HANDLE hwnd, u32 first, u32 last, u32 flags);
API int __stdcall DispatchMessageA(const Message *message);
API int __stdcall DestroyWindow(HANDLE hwnd);
API HANDLE __stdcall CreateFileW(const u16 *path, u32 access, u32 share, void *security, u32 creation, u32 attributes, HANDLE template_);
API int __stdcall WriteFile(HANDLE file, const void *data, u32 bytes, u32 *written, void *overlapped);
API int __stdcall DeleteFileW(const u16 *path);

enum : u32 {
    NOERROR = 0, BADDEVICEID = 2, INVALHANDLE = 5, NODRIVER = 6, NOTSUPPORTED = 8, INVALFLAG = 10, INVALPARAM = 11,
    WAVERR_BADFORMAT = 32, WAVERR_STILLPLAYING = 33, WAVERR_UNPREPARED = 34,
    CALLBACK_FUNCTION = 0x30000, CALLBACK_WINDOW = 0x10000, CALLBACK_THREAD = 0x20000, CALLBACK_EVENT = 0x50000,
    WAVE_FORMAT_QUERY = 1, WAVE_FORMAT_EXTENSIBLE = 0xFFFE, WHDR_BEGINLOOP = 4, WHDR_ENDLOOP = 8,
    WOM_OPEN = 0x3BB, WOM_CLOSE = 0x3BC, WOM_DONE = 0x3BD, MM_MCINOTIFY = 0x3B9,
    TIME_BYTES = 4, TIME_SAMPLES = 2, TIME_MS = 1, TIME_SMPTE = 8,
    MCI_NOTIFY = 1, MCI_WAIT = 2, MCI_NOTIFY_SUCCESSFUL = 1, MCI_NOTIFY_ABORTED = 4,
    MCI_OPEN = 0x803, MCI_CLOSE = 0x804, MCI_PLAY = 0x806, MCI_SEEK = 0x807, MCI_STOP = 0x808,
    MCIERR_INVALID_DEVICE_ID = 257, MCIERR_UNRECOGNIZED_COMMAND = 261, MCIERR_INVALID_DEVICE_NAME = 263,
    MCIERR_FILE_NOT_FOUND = 275, MCIERR_FLAGS_NOT_COMPATIBLE = 284, MCIERR_DEVICE_NOT_INSTALLED = 306
};

// Sound takes real time and Sleep on a virtual clock less of it, but more on a busy Mac. So the sounds that must still play
// after a wait last a second or two.
static u8 first[97020], longer[176400], brief[4410];
static volatile u32 cb_open, cb_done, cb_close, cb_last_msg, cb_last_hwo, cb_last_instance, cb_last_p1, cb_last_p2;

static void __stdcall wave_proc(u32 hwo, u32 message, u32 instance, u32 first_param, u32 second_param)
{
    cb_last_msg = message, cb_last_hwo = hwo, cb_last_instance = instance, cb_last_p1 = first_param, cb_last_p2 = second_param;
    if (message == WOM_OPEN) ++cb_open;
    else if (message == WOM_CLOSE) ++cb_close;
    else if (message == WOM_DONE) ++cb_done;
}

static u32 flags_of(const WaveHdr *header) { return *(volatile u32 *)&header->flags; }
static void rest(int steps)
{
    for (int i = 0; i < steps; ++i) Sleep(10);
}
static bool wait_done(const WaveHdr *header, int steps)
{
    for (int i = 0; i < steps && !(flags_of(header) & 1); ++i) Sleep(10);
    return (flags_of(header) & 1) != 0;
}
static u32 position_past(u32 out, u32 bytes) // waits until more than this has played
{
    MmTime time = {};
    time.type = TIME_BYTES;
    for (int i = 0; i < 1000 && waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb <= bytes; ++i) Sleep(10);
    return time.u.cb;
}
static bool wait_event(HANDLE event, int steps)
{
    for (int i = 0; i < steps; ++i) {
        if (WaitForSingleObject(event, 0) == 0) return true;
        Sleep(10);
    }
    return WaitForSingleObject(event, 0) == 0;
}

static void fill(u8 *buffer, u32 bytes, u16 level)
{
    for (u32 i = 0; i + 1 < bytes; i += 2) {
        buffer[i] = (u8)level;
        buffer[i + 1] = (u8)(level >> 8);
    }
}

struct Seen { u32 message, wparam, lparam; };
static Seen seen[64];
static u32 seen_count;
static HANDLE test_window;
static int __stdcall audio_window_proc(HANDLE hwnd, u32 message, u32 wparam, u32 lparam)
{
    if (message == WOM_OPEN || message == WOM_CLOSE || message == WOM_DONE || message == MM_MCINOTIFY) {
        u32 at = seen_count;
        if (at < 64) {
            seen[at].message = message, seen[at].wparam = wparam, seen[at].lparam = lparam;
            seen_count = at + 1;
        }
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static void pump(void)
{
    Message message;
    while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
}
static bool wait_window_message(u32 wanted, u32 must_lparam, u32 any_lparam, u32 *wparam, u32 *lparam, int steps)
{
    for (int step = 0; step <= steps; ++step) {
        pump();
        for (u32 i = 0; i < seen_count; ++i) {
            if (seen[i].message != wanted) continue;
            if (!any_lparam && seen[i].lparam != must_lparam) continue;
            if (wparam) *wparam = seen[i].wparam;
            if (lparam) *lparam = seen[i].lparam;
            for (u32 j = i; j + 1 < seen_count; ++j) seen[j] = seen[j + 1];
            seen_count--;
            return true;
        }
        Sleep(10);
    }
    return false;
}
static bool wait_thread_message(u32 wanted, u32 lparam, u32 *wparam, int steps)
{
    for (int step = 0; step <= steps; ++step) {
        Message message;
        while (PeekMessageA(&message, nullptr, 0, 0, 1)) {
            if (message.message == wanted && message.lparam == lparam) {
                if (wparam) *wparam = message.wparam;
                return true;
            }
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    return false;
}
static void put16(u8 *p, u16 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8); }
static void put32(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8), p[2] = (u8)(v >> 16), p[3] = (u8)(v >> 24); }
static bool same_text(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static int number_of_text(const char *text)
{
    int value = 0;
    while (*text >= '0' && *text <= '9') value = value * 10 + (*text++ - '0');
    return value;
}
static const u16 *const wav_path = (const u16 *)L"audio_notify.wav";
static bool write_wav_file(void)
{
    static u8 wav[14000];
    u32 samples = 44100 * 150 / 1000, bytes = samples * 2;
    u8 *p = wav;
    memcpy(p, "RIFF", 4), p += 4, put32(p, 36 + bytes), p += 4;
    memcpy(p, "WAVEfmt ", 8), p += 8, put32(p, 16), p += 4;
    put16(p, 1), p += 2, put16(p, 1), p += 2, put32(p, 44100), p += 4, put32(p, 88200), p += 4;
    put16(p, 2), p += 2, put16(p, 16), p += 2;
    memcpy(p, "data", 4), p += 4, put32(p, bytes), p += 4;
    for (u32 i = 0; i < samples; ++i) put16(p, 4000), p += 2;
    HANDLE file = CreateFileW(wav_path, 0x40000000u, 0, nullptr, 2, 0x80, nullptr);
    if (!file || file == (HANDLE)(u32ptr)-1) return false;
    u32 written = 0;
    bool ok = WriteFile(file, wav, (u32)(p - wav), &written, nullptr) && written == (u32)(p - wav);
    CloseHandle(file);
    return ok;
}

static void errors(void)
{
    WaveFormat format = {1, 1, 44100, 88200, 2, 16, 0};
    WaveHdr header = {};
    header.data = (char *)first;
    header.length = sizeof first;
    MmTime time = {};
    u32 volume = 0, out = 0x1234;
    say("no devices is not one here", waveOutGetNumDevs() == 1);
    WaveOutCaps caps = {};
    say("device caps", waveOutGetDevCapsA(0xffffffffu, &caps, sizeof caps) == NOERROR && caps.channels == 2 && caps.formats && caps.name[0]);
    say("device caps by number and size", waveOutGetDevCapsA(0, &caps, 12) == NOERROR && caps.mid == 1);
    say("device caps bad id", waveOutGetDevCapsA(5, &caps, sizeof caps) == BADDEVICEID);
    say("device caps no room", waveOutGetDevCapsA(0, nullptr, sizeof caps) == INVALPARAM && waveOutGetDevCapsA(0, &caps, 0) == NOERROR);
    WaveOutCapsW wide = {};
    say("wide caps name", waveOutGetDevCapsW(0, &wide, sizeof wide) == NOERROR && wide.name[0] == 'r');
    WaveFormat bad = format;
    bad.channels = 3;
    say("bad format", waveOutOpen(&out, 0xffffffffu, &bad, 0, 0, 0) == WAVERR_BADFORMAT && !out);
    say("format query", waveOutOpen(nullptr, 0xffffffffu, &format, 0, 0, WAVE_FORMAT_QUERY) == NOERROR
        && waveOutOpen(nullptr, 0xffffffffu, &bad, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT);
    out = 0x1234;
    say("bad device", waveOutOpen(&out, 7, &format, 0, 0, 0) == BADDEVICEID && !out);
    say("callback types checked", waveOutOpen(&out, 0xffffffffu, &format, 0, 0, 0x60000) == NOTSUPPORTED
        && waveOutOpen(&out, 0xffffffffu, &format, 0, 0, CALLBACK_WINDOW) == INVALPARAM
        && waveOutOpen(&out, 0xffffffffu, &format, 0, 0, CALLBACK_THREAD) == INVALPARAM);
    say("invalid handle calls", waveOutClose(0x1234) == INVALHANDLE && waveOutPause(0x1234) == INVALHANDLE
        && waveOutRestart(0x1234) == INVALHANDLE && waveOutReset(0x1234) == INVALHANDLE
        && waveOutBreakLoop(0x1234) == INVALHANDLE && waveOutPrepareHeader(0x1234, &header, sizeof header) == INVALHANDLE
        && waveOutUnprepareHeader(0x1234, &header, sizeof header) == INVALHANDLE
        && waveOutWrite(0x1234, &header, sizeof header) == INVALHANDLE
        && waveOutGetPosition(0x1234, &time, sizeof time) == INVALHANDLE
        && waveOutGetVolume(0x1234, &volume) == INVALHANDLE && waveOutSetVolume(0x1234, 0) == INVALHANDLE);

    WaveFormat bad_bits = format;
    bad_bits.bits = 12;
    WaveFormatExt ext = {};
    ext.fmt = (WaveFormat){WAVE_FORMAT_EXTENSIBLE, 2, 44100, 176400, 4, 16, 22};
    ext.valid = 16, ext.mask = 3;
    const u8 pcm_guid[16] = {1, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};
    memcpy(ext.sub, pcm_guid, 16);
    WaveFormatExt wrong_ext = ext;
    wrong_ext.sub[0] = 9;
    WaveFormatExt short_ext = ext;
    short_ext.fmt.extra = 10;
    say("waveOut extensible query", waveOutOpen(nullptr, 0xffffffffu, (const WaveFormat *)&ext, 0, 0, WAVE_FORMAT_QUERY) == NOERROR
        && waveOutOpen(nullptr, 0xffffffffu, (const WaveFormat *)&wrong_ext, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT
        && waveOutOpen(nullptr, 0xffffffffu, (const WaveFormat *)&short_ext, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT);
    u32 ext_out = 0;
    say("waveOut extensible open", waveOutOpen(&ext_out, 0xffffffffu, (const WaveFormat *)&ext, 0, 0, 0) == NOERROR
        && ext_out && waveOutClose(ext_out) == NOERROR);

    say("waveIn no devices", waveInGetNumDevs() == 0);
    WaveInCaps in_caps = {};
    WaveInCapsW in_wide = {};
    say("waveIn caps", waveInGetDevCapsA(0, &in_caps, sizeof in_caps) == NODRIVER
        && waveInGetDevCapsA(5, &in_caps, sizeof in_caps) == BADDEVICEID
        && waveInGetDevCapsW(0, &in_wide, sizeof in_wide) == NODRIVER
        && waveInGetDevCapsA(0, nullptr, sizeof in_caps) == INVALPARAM);
    u32 input = 0x1234;
    say("waveIn open", waveInOpen(&input, 0xffffffffu, &format, 0, 0, 0) == NODRIVER && !input);
    input = 0x1234;
    say("waveIn open checks", waveInOpen(&input, 0xffffffffu, &bad_bits, 0, 0, 0) == WAVERR_BADFORMAT
        && waveInOpen(&input, 5, &format, 0, 0, 0) == BADDEVICEID
        && waveInOpen(nullptr, 0xffffffffu, &format, 0, 0, 0) == INVALPARAM
        && waveInOpen(&input, 0xffffffffu, &format, 0, 0, 0x40) == INVALFLAG
        && waveInOpen(&input, 0xffffffffu, &format, 0, 0, CALLBACK_WINDOW) == INVALPARAM
        && waveInOpen(&input, 0xffffffffu, &format, 0, 0, WAVE_FORMAT_QUERY) == NODRIVER
        && waveInOpen(&input, 0xffffffffu, &bad_bits, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT);
    say("waveIn invalid handle", waveInClose(0x1234) == INVALHANDLE && waveInPrepareHeader(0x1234, &header, sizeof header) == INVALHANDLE
        && waveInUnprepareHeader(0x1234, &header, sizeof header) == INVALHANDLE && waveInAddBuffer(0x1234, &header, sizeof header) == INVALHANDLE
        && waveInStart(0x1234) == INVALHANDLE && waveInStop(0x1234) == INVALHANDLE && waveInReset(0x1234) == INVALHANDLE
        && waveInGetPosition(0x1234, &time, sizeof time) == INVALHANDLE
        && waveInMessage(0x1234, 0, 0, 0) == INVALHANDLE);

    char text[128];
    say("MCI missing file", mciSendStringA("open \"missing.wav\" type waveaudio alias gone", text, sizeof text, nullptr) == MCIERR_FILE_NOT_FOUND);
    say("MCI missing film", mciSendStringA("open \"clip.avi\" type avivideo", text, sizeof text, nullptr) == MCIERR_FILE_NOT_FOUND);
    say("MCI unknown alias", mciSendStringA("status nowhere mode", text, sizeof text, nullptr) == MCIERR_INVALID_DEVICE_NAME);
    say("MCI unknown command", mciSendStringA("frobnicate", text, sizeof text, nullptr) == MCIERR_UNRECOGNIZED_COMMAND);
    say("MCI command bad id", mciSendCommandA(999, 0x0804, 0, 0) == MCIERR_INVALID_DEVICE_ID);
    static const char file[] = "missing-in-command.wav", kind[] = "waveaudio";
    OpenParms open = {0, 0, (u32)(u32ptr)kind, (u32)(u32ptr)file, 0};
    say("MCI command parameters", mciSendCommandA(0, 0x0803, 0x2200, (u32)(u32ptr)&open) == MCIERR_FILE_NOT_FOUND);
    say("MCI error string", mciGetErrorStringA(MCIERR_FILE_NOT_FOUND, text, sizeof text) && text[0]);
}

static void playing(void)
{
    WaveFormat format = {1, 1, 44100, 88200, 2, 16, 0};
    u32 out = 0, volume = 0;
    MmTime time = {};
    WaveHdr header = {}, fresh = {}, second = {};
    header.data = (char *)first, header.length = sizeof first;
    fresh.data = (char *)first, fresh.length = sizeof first;
    second.data = (char *)longer, second.length = sizeof longer;
    cb_open = cb_done = cb_close = 0;
    cb_last_msg = cb_last_hwo = cb_last_instance = cb_last_p1 = cb_last_p2 = 0;
    say("open with callback", waveOutOpen(&out, 0xffffffffu, &format, (u32)(u32ptr)wave_proc, 0x12345678u, CALLBACK_FUNCTION) == NOERROR && out);
    rest(20);
    say("open callback", cb_open == 1 && cb_last_msg == WOM_OPEN && cb_last_hwo == out && cb_last_instance == 0x12345678u);
    say("volume round trip", waveOutGetVolume(out, &volume) == NOERROR && volume == 0xffffffffu
        && waveOutSetVolume(out, 0x80004000u) == NOERROR && waveOutGetVolume(out, &volume) == NOERROR && volume == 0x80004000u
        && waveOutSetVolume(out, 0xffffffffu) == NOERROR);
    say("prepare checks", waveOutPrepareHeader(out, &header, 16) == INVALPARAM && waveOutPrepareHeader(out, nullptr, sizeof header) == INVALPARAM
        && waveOutWrite(out, &fresh, sizeof fresh) == WAVERR_UNPREPARED);
    say("prepare header", waveOutPrepareHeader(out, &header, sizeof header) == NOERROR
        && (flags_of(&header) & 2) && !(flags_of(&header) & 1) && !(flags_of(&header) & 0x10));
    say("prepare again is idle", waveOutPrepareHeader(out, &header, sizeof header) == NOERROR && (flags_of(&header) & 2));
    time.type = TIME_BYTES;
    say("position starts at zero", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb == 0);
    say("position checks", waveOutGetPosition(out, nullptr, sizeof time) == INVALPARAM && waveOutGetPosition(out, &time, 4) == INVALPARAM);

    say("write", waveOutWrite(out, &header, sizeof header) == NOERROR && (flags_of(&header) & 0x10) && !(flags_of(&header) & 1));
    say("write same header again fails", waveOutWrite(out, &header, sizeof header) != NOERROR);
    position_past(out, 0);
    time.type = TIME_BYTES;
    say("position moves", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb > 0 && time.u.cb < sizeof first);
    say("unprepare queued fails", waveOutUnprepareHeader(out, &header, sizeof header) == WAVERR_STILLPLAYING);
    say("close queued fails", waveOutClose(out) == WAVERR_STILLPLAYING);
    say("buffer finishes", wait_done(&header, 4000) && !(flags_of(&header) & 0x10) && (flags_of(&header) & 2));
    rest(20);
    say("done callback", cb_done == 1 && cb_last_msg == WOM_DONE && cb_last_hwo == out && cb_last_instance == 0x12345678u
        && cb_last_p1 == (u32)(u32ptr)&header && cb_last_p2 == 0);
    time.type = TIME_BYTES;
    say("position bytes", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb == sizeof first);
    time.type = TIME_SAMPLES;
    say("position samples", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.sample == 48510);
    time.type = TIME_MS;
    say("position milliseconds", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.ms == 1100);
    time.type = TIME_SMPTE;
    say("position SMPTE", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.smpte.fps == 30 && time.u.smpte.sec == 1 && time.u.smpte.frame == 3);
    say("unprepare", waveOutUnprepareHeader(out, &header, sizeof header) == NOERROR && !(flags_of(&header) & 2));
    say("unprepare never prepared is idle", waveOutUnprepareHeader(out, &fresh, sizeof fresh) == NOERROR && flags_of(&fresh) == 0);

    say("prepare long", waveOutPrepareHeader(out, &second, sizeof second) == NOERROR);
    say("write long", waveOutWrite(out, &second, sizeof second) == NOERROR);
    position_past(out, 0);
    say("pause", waveOutPause(out) == NOERROR && waveOutPause(out) == NOERROR);
    MmTime frozen = {};
    frozen.type = TIME_BYTES;
    say("position during pause", waveOutGetPosition(out, &frozen, sizeof frozen) == NOERROR && frozen.u.cb > 0 && frozen.u.cb < sizeof longer);
    rest(80);
    time.type = TIME_BYTES;
    say("paused position holds", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb == frozen.u.cb);
    say("restart", waveOutRestart(out) == NOERROR && waveOutRestart(out) == NOERROR);
    position_past(out, frozen.u.cb);
    time.type = TIME_BYTES;
    say("restarted position moves", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb > frozen.u.cb);
    say("reset", waveOutReset(out) == NOERROR && (flags_of(&second) & 1) && !(flags_of(&second) & 0x10));
    time.type = TIME_BYTES;
    say("reset position is zero", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.cb == 0);
    rest(20);
    say("reset done callback", cb_done == 2);
    say("unprepare long", waveOutUnprepareHeader(out, &second, sizeof second) == NOERROR);
    say("close", waveOutClose(out) == NOERROR);
    rest(20);
    say("close callback", cb_close == 1 && cb_last_msg == WOM_CLOSE && cb_last_hwo == out);
    say("closed handle is invalid", waveOutClose(out) == INVALHANDLE && waveOutPause(out) == INVALHANDLE);

    /* CALLBACK_EVENT is signaled on open, done and close. */
    HANDLE event = CreateEventA(nullptr, 0, 0, nullptr);
    u32 event_out = 0;
    WaveHdr small = {};
    small.data = (char *)brief, small.length = sizeof brief;
    say("event open", event && waveOutOpen(&event_out, 0xffffffffu, &format, (u32)(u32ptr)event, 0, CALLBACK_EVENT) == NOERROR && event_out);
    say("event on open", wait_event(event, 40));
    say("event prepare and write", waveOutPrepareHeader(event_out, &small, sizeof small) == NOERROR
        && waveOutWrite(event_out, &small, sizeof small) == NOERROR);
    say("event on done", wait_done(&small, 300) && wait_event(event, 40));
    say("event unprepare and close", waveOutUnprepareHeader(event_out, &small, sizeof small) == NOERROR && waveOutClose(event_out) == NOERROR);
    say("event on close", wait_event(event, 100));
    CloseHandle(event);
}

static void formats_and_loops()
{
    /* 24-bit PCM uses a converted SDL stream and positions count source bytes. */
    static u8 pcm24[8820];
    for (u32 i = 0; i < sizeof pcm24 / 3; ++i) {
        u32 sample = 4000 << 8;
        pcm24[i * 3] = (u8)sample, pcm24[i * 3 + 1] = (u8)(sample >> 8), pcm24[i * 3 + 2] = (u8)(sample >> 16);
    }
    WaveFormat fmt24 = {1, 1, 44100, 44100 * 3, 3, 24, 0};
    u32 out = 0;
    WaveHdr h = {};
    h.data = (char *)pcm24, h.length = sizeof pcm24;
    MmTime time = {};
    say("24-bit open", waveOutOpen(&out, 0xffffffffu, &fmt24, 0, 0, 0) == NOERROR && out);
    say("24-bit write", waveOutPrepareHeader(out, &h, sizeof h) == NOERROR && waveOutWrite(out, &h, sizeof h) == NOERROR
        && wait_done(&h, 80));
    time.type = TIME_SAMPLES;
    say("24-bit position", waveOutGetPosition(out, &time, sizeof time) == NOERROR && time.u.sample == 2940);
    say("24-bit close", waveOutUnprepareHeader(out, &h, sizeof h) == NOERROR && waveOutClose(out) == NOERROR);

    /* Two buffers in one loop, played twice: neither is done until the loop ends. */
    static u8 loop_a[4410], loop_b[4410];
    fill(loop_a, sizeof loop_a, 4000);
    fill(loop_b, sizeof loop_b, 12000);
    WaveFormat format = {1, 1, 44100, 88200, 2, 16, 0};
    WaveHdr a = {}, b = {};
    a.data = (char *)loop_a, a.length = sizeof loop_a, a.flags = WHDR_BEGINLOOP, a.loops = 2;
    b.data = (char *)loop_b, b.length = sizeof loop_b, b.flags = WHDR_ENDLOOP;
    say("loop open and prepare", waveOutOpen(&out, 0xffffffffu, &format, 0, 0, 0) == NOERROR
        && waveOutPrepareHeader(out, &a, sizeof a) == NOERROR && waveOutPrepareHeader(out, &b, sizeof b) == NOERROR);
    say("loop write", waveOutWrite(out, &a, sizeof a) == NOERROR && waveOutWrite(out, &b, sizeof b) == NOERROR
        && (flags_of(&a) & 0x10) && (flags_of(&b) & 0x10));
    rest(4);
    say("loop still running", !(flags_of(&a) & 1) && !(flags_of(&b) & 1));
    say("loop done", wait_done(&a, 600) && wait_done(&b, 100) && !(flags_of(&a) & 0x10) && !(flags_of(&b) & 0x10));
    time.type = TIME_BYTES;
    say("loop position counts repeats", waveOutGetPosition(out, &time, sizeof time) == NOERROR
        && time.u.cb == 2 * (sizeof loop_a + sizeof loop_b));
    say("loop unprepare and close", waveOutUnprepareHeader(out, &a, sizeof a) == NOERROR
        && waveOutUnprepareHeader(out, &b, sizeof b) == NOERROR && waveOutClose(out) == NOERROR);

    /* Breaking an endless multi-buffer loop completes the buffers of the current pass. */
    a.flags = WHDR_BEGINLOOP, a.loops = 0xffffffffu;
    b.flags = WHDR_ENDLOOP;
    say("break loop open", waveOutOpen(&out, 0xffffffffu, &format, 0, 0, 0) == NOERROR
        && waveOutPrepareHeader(out, &a, sizeof a) == NOERROR && waveOutPrepareHeader(out, &b, sizeof b) == NOERROR
        && waveOutWrite(out, &a, sizeof a) == NOERROR && waveOutWrite(out, &b, sizeof b) == NOERROR);
    rest(3);
    say("break loop", waveOutBreakLoop(out) == NOERROR && wait_done(&a, 600) && wait_done(&b, 100));
    time.type = TIME_BYTES;
    u32 pass = sizeof loop_a + sizeof loop_b;
    say("break loop position is whole passes", waveOutGetPosition(out, &time, sizeof time) == NOERROR
        && time.u.cb >= pass && time.u.cb % pass == 0);
    say("break loop close", waveOutUnprepareHeader(out, &a, sizeof a) == NOERROR
        && waveOutUnprepareHeader(out, &b, sizeof b) == NOERROR && waveOutClose(out) == NOERROR);
}

static void callbacks()
{
    WaveFormat format = {1, 1, 44100, 88200, 2, 16, 0};
    static u8 tiny[8820];
    fill(tiny, sizeof tiny, 5000);
    WaveHdr h = {};
    h.data = (char *)tiny, h.length = sizeof tiny;
    u32 out = 0, w = 0, l = 0;

    /* CALLBACK_WINDOW posts MM_WOM_OPEN, MM_WOM_DONE (wParam handle, lParam header) and CLOSE. */
    seen_count = 0;
    say("window callback open", waveOutOpen(&out, 0xffffffffu, &format, (u32)(u32ptr)test_window, 0, CALLBACK_WINDOW) == NOERROR && out);
    say("window callback open message", wait_window_message(WOM_OPEN, 0, 0, &w, &l, 100) && w == out && l == 0);
    say("window callback write", waveOutPrepareHeader(out, &h, sizeof h) == NOERROR && waveOutWrite(out, &h, sizeof h) == NOERROR);
    say("window callback done message", wait_window_message(WOM_DONE, (u32)(u32ptr)&h, 0, &w, &l, 400) && w == out);
    say("window callback close", waveOutUnprepareHeader(out, &h, sizeof h) == NOERROR && waveOutClose(out) == NOERROR
        && wait_window_message(WOM_CLOSE, 0, 0, &w, &l, 100) && w == out);

    /* CALLBACK_THREAD posts the same messages to the caller's thread queue. */
    h.flags = 0;
    u32 thread = GetCurrentThreadId();
    say("thread callback open", waveOutOpen(&out, 0xffffffffu, &format, thread, 0, CALLBACK_THREAD) == NOERROR && out);
    say("thread callback open message", wait_thread_message(WOM_OPEN, 0, &w, 100) && w == out);
    say("thread callback write", waveOutPrepareHeader(out, &h, sizeof h) == NOERROR && waveOutWrite(out, &h, sizeof h) == NOERROR);
    say("thread callback done message", wait_thread_message(WOM_DONE, (u32)(u32ptr)&h, &w, 400) && w == out);
    say("thread callback close", waveOutUnprepareHeader(out, &h, sizeof h) == NOERROR && waveOutClose(out) == NOERROR
        && wait_thread_message(WOM_CLOSE, 0, &w, 100) && w == out);
}

static void mci_notify_tests()
{
    char text[128];
    /* Keep a waveOut open so the converted scheduler lets real time pass while we wait for MCI notify. */
    WaveFormat format = {1, 1, 44100, 88200, 2, 16, 0};
    u32 keepalive = 0;
    waveOutOpen(&keepalive, 0xffffffffu, &format, 0, 0, 0);
    say("write test wav", write_wav_file());
    say("MCI open notify file", mciSendStringA("open \"audio_notify.wav\" type waveaudio alias mciwav", text, sizeof text, nullptr) == NOERROR);
    u32 id = mciGetDeviceIDA("mciwav");
    say("MCI device id", id != 0);
    say("MCI status length", mciSendStringA("status mciwav length", text, sizeof text, nullptr) == NOERROR && number_of_text(text) == 150);
    say("MCI info file", mciSendStringA("info mciwav file", text, sizeof text, nullptr) == NOERROR && text[0]);
    say("MCI wait play returns when done", mciSendStringA("play mciwav wait", text, sizeof text, nullptr) == NOERROR);
    say("MCI wait play stopped", mciSendStringA("status mciwav mode", text, sizeof text, nullptr) == NOERROR && same_text(text, "stopped")
        && mciSendStringA("status mciwav position", text, sizeof text, nullptr) == NOERROR && number_of_text(text) == 150);
    say("MCI seek to start", mciSendStringA("seek mciwav to start", text, sizeof text, nullptr) == NOERROR);

    /* Async play with notify posts MM_MCINOTIFY with MCI_NOTIFY_SUCCESSFUL and the device id. */
    seen_count = 0;
    u32 w = 0, l = 0;
    say("MCI notify play", mciSendStringA("play mciwav notify", text, sizeof text, test_window) == NOERROR);
    say("MCI notify success", wait_window_message(MM_MCINOTIFY, id, 0, &w, &l, 500) && w == MCI_NOTIFY_SUCCESSFUL);
    say("MCI notify play stopped", mciSendStringA("status mciwav mode", text, sizeof text, nullptr) == NOERROR && same_text(text, "stopped"));

    /* Stopping an interrupted play notifies MCI_NOTIFY_ABORTED. */
    say("MCI seek for abort", mciSendStringA("seek mciwav to start", text, sizeof text, nullptr) == NOERROR);
    PlayParms play = {0, 0, 0};
    play.callback = (u32)(u32ptr)test_window;
    say("MCI command notify play", mciSendCommandA(id, MCI_PLAY, MCI_NOTIFY, (u32)(u32ptr)&play) == NOERROR);
    seen_count = 0; // stopped at once: the sound is short, and a busy Mac could reach its end during a wait
    say("MCI stop aborts notify", mciSendCommandA(id, MCI_STOP, 0, 0) == NOERROR
        && wait_window_message(MM_MCINOTIFY, id, 0, &w, &l, 300) && w == MCI_NOTIFY_ABORTED);
    /* Without MCI_NOTIFY nobody looks at the window in the block, where programs made with Delphi leave what was on the stack. */
    u32 left_over[2] = {0x4064de, 0};
    say("MCI no notify, no window", mciSendCommandA(id, MCI_STOP, 0, (u32)(u32ptr)left_over) == NOERROR
        && mciSendCommandA(id, MCI_SEEK, 0x100 /* MCI_SEEK_TO_START */, (u32)(u32ptr)left_over) == NOERROR);
    say("MCI wait and notify incompatible", mciSendCommandA(id, MCI_PLAY, MCI_WAIT | MCI_NOTIFY, (u32)(u32ptr)&play) == MCIERR_FLAGS_NOT_COMPATIBLE
        && mciSendStringA("play mciwav wait notify", text, sizeof text, test_window) == MCIERR_FLAGS_NOT_COMPATIBLE);
    say("MCI close notify file", mciSendStringA("close mciwav", text, sizeof text, nullptr) == NOERROR);
    DeleteFileW(wav_path);
    if (keepalive) waveOutClose(keepalive);
}

// Closing waits for the last news: programs free what their callback reads as soon as waveOutClose has returned.
static void close_is_last()
{
    static WaveHdr many[8];
    const WaveFormat format = {1, 1, 22050, 44100, 2, 16, 0};
    u32 out = 0;
    cb_done = cb_close = 0;
    waveOutOpen(&out, 0xffffffffu, &format, (u32)(u32ptr)wave_proc, 0, CALLBACK_FUNCTION);
    for (WaveHdr &one : many) one.data = (char *)brief, one.length = 4410, waveOutPrepareHeader(out, &one, sizeof one), waveOutWrite(out, &one, sizeof one);
    const u32 failed = waveOutReset(out) | waveOutClose(out), done = cb_done, closed = cb_close;
    say("nothing comes after waveOutClose", !failed && done == 8 && closed == 1);
}

extern "C" void __stdcall start()
{
    fill(first, sizeof first, 4000);
    fill(longer, sizeof longer, 12000);
    fill(brief, sizeof brief, 5000);
    WndClassA kind = {};
    kind.proc = (void *)audio_window_proc;
    kind.class_name = "audiotest";
    RegisterClassA(&kind);
    test_window = CreateWindowExA(0, "audiotest", "", 0x80000000u, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    say("test window", test_window != nullptr);
    errors();
    playing();
    formats_and_loops();
    callbacks();
    close_is_last();
    mci_notify_tests();
    if (test_window) DestroyWindow(test_window);
    ExitProcess(failures);
}
