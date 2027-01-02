// The Media Control Interface. A program's parameter blocks begin with a window for the notice, and have numbers where the kit has
// pointers; which ones are in a block depends on the command.
#include "bridge.h"

#include <mmsystem.h>
#include <digitalv.h>
#include <string>
#include <vector>

extern "C" HWND (*mci_window_of)(DWORD number);
extern "C" DWORD (*mci_number_of)(HWND window);

namespace {

HWND window_of(DWORD number) { return number ? static_cast<HWND>(object_of(number)) : nullptr; }
DWORD guest_number(HWND window) { return window ? ::number_of(window) : 0; }
struct Windows { Windows() { mci_window_of = window_of, mci_number_of = guest_number; } } windows; // for those in text commands

// The program's text as the kit takes it. A wide one is turned into bytes that live as long as this.
struct Text {
    std::string bytes;
    const char *at = nullptr;
    Text(uint32_t from, bool wide)
    {
        if (!from) return;
        if (!wide) { at = pointer<const char>(from); return; }
        const WCHAR *text = pointer<const WCHAR>(from);
        const int size = WideCharToMultiByte(CP_ACP, 0, text, -1, nullptr, 0, nullptr, nullptr);
        bytes.resize(size > 0 ? static_cast<size_t>(size) : 1);
        WideCharToMultiByte(CP_ACP, 0, text, -1, &bytes[0], size, nullptr, nullptr);
        at = bytes.c_str();
    }
};
void give_text(uint32_t to, uint32_t room, const char *text, bool wide)
{
    if (!to || !room) return;
    if (!wide) snprintf(pointer<char>(to), room, "%s", text);
    else if (!MultiByteToWideChar(CP_ACP, 0, text, -1, pointer<WCHAR>(to), static_cast<int>(room))) M16(to + 2 * (room - 1)) = 0;
}

template <class T> MCIERROR send(uint32_t device, uint32_t message, uint32_t flags, uint32_t at, T *block)
{
    if (at && flags & MCI_NOTIFY) block->dwCallback = reinterpret_cast<DWORD_PTR>(window_of(M32(at))); // without the flag it may be anything
    return mciSendCommandA(device, message, flags, at ? reinterpret_cast<DWORD_PTR>(block) : 0);
}
// Blocks of numbers only: the same after the window.
template <class T> MCIERROR plain(uint32_t device, uint32_t message, uint32_t flags, uint32_t at, uint32_t bytes = sizeof(T) - sizeof(DWORD_PTR))
{
    T block = {};
    auto *rest = reinterpret_cast<unsigned char *>(&block) + sizeof(DWORD_PTR);
    if (at) std::memcpy(rest, pointer<unsigned char>(at + 4), bytes);
    const MCIERROR error = send(device, message, flags, at, &block);
    if (at && !error) std::memcpy(pointer<unsigned char>(at + 4), rest, bytes);
    return error;
}

MCIERROR open(uint32_t flags, uint32_t at, bool wide)
{
    MCI_DGV_OPEN_PARMSA p = {};
    const bool by_id = flags & MCI_OPEN_TYPE_ID;
    const Text type(at && !by_id ? M32(at + 8) : 0, wide), element(at ? M32(at + 12) : 0, wide), alias(at ? M32(at + 16) : 0, wide);
    if (at) {
        p.lpstrDeviceType = by_id ? reinterpret_cast<LPSTR>(static_cast<uintptr_t>(M32(at + 8))) : const_cast<LPSTR>(type.at);
        p.lpstrElementName = const_cast<LPSTR>(element.at);
        p.lpstrAlias = const_cast<LPSTR>(alias.at);
        if (flags & MCI_DGV_OPEN_WS) p.dwStyle = M32(at + 20); // the block is longer only then
        if (flags & MCI_DGV_OPEN_PARENT) p.hWndParent = window_of(M32(at + 24));
    }
    const MCIERROR error = send(0, MCI_OPEN, flags, at, &p);
    if (at && !error) M32(at + 4) = p.wDeviceID;
    return error;
}

MCIERROR status(uint32_t device, uint32_t flags, uint32_t at)
{
    MCI_STATUS_PARMS p = {};
    if (at) p.dwItem = M32(at + 8), p.dwTrack = flags & MCI_TRACK ? M32(at + 12) : 0;
    const MCIERROR error = send(device, MCI_STATUS, flags, at, &p);
    if (at && !error) M32(at + 4) = p.dwItem == MCI_DGV_STATUS_HWND ? guest_number(reinterpret_cast<HWND>(p.dwReturn)) : static_cast<uint32_t>(p.dwReturn);
    return error;
}

// The devices' blocks for MCI_SET begin alike, and go on as long as the flags say.
MCIERROR set(uint32_t device, uint32_t flags, uint32_t at)
{
    MCI_GETDEVCAPS_PARMS type = {};
    type.dwItem = MCI_GETDEVCAPS_DEVICE_TYPE;
    mciSendCommandA(device, MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, reinterpret_cast<DWORD_PTR>(&type));
    const bool more = flags & 0xffff0000u;
    if (more && type.dwReturn == MCI_DEVTYPE_WAVEFORM_AUDIO) return plain<MCI_WAVE_SET_PARMS>(device, MCI_SET, flags, at);
    if (more && type.dwReturn == MCI_DEVTYPE_SEQUENCER) return plain<MCI_SEQ_SET_PARMS>(device, MCI_SET, flags, at);
    if (more && type.dwReturn == MCI_DEVTYPE_DIGITAL_VIDEO) return plain<MCI_DGV_SET_PARMS>(device, MCI_SET, flags, at);
    return plain<MCI_SET_PARMS>(device, MCI_SET, flags, at);
}

MCIERROR window(uint32_t device, uint32_t flags, uint32_t at, bool wide)
{
    MCI_DGV_WINDOW_PARMSA p = {};
    const Text text(at && flags & MCI_DGV_WINDOW_TEXT ? M32(at + 12) : 0, wide);
    if (at) {
        if (flags & MCI_DGV_WINDOW_HWND) p.hWnd = window_of(M32(at + 4));
        if (flags & MCI_DGV_WINDOW_STATE) p.nCmdShow = M32(at + 8);
        p.lpstrText = const_cast<LPSTR>(text.at);
    }
    return send(device, MCI_WINDOW, flags, at, &p);
}

MCIERROR info(uint32_t device, uint32_t message, uint32_t flags, uint32_t at, bool wide)
{
    char text[1024] = "";
    const uint32_t out = at ? M32(at + 4) : 0, room = at ? M32(at + 8) : 0;
    if (message == MCI_INFO) {
        MCI_INFO_PARMSA p = {0, text, sizeof text};
        const MCIERROR error = send(device, message, flags, at, &p);
        if (!error) give_text(out, room, text, wide);
        return error;
    }
    const bool number = flags & MCI_SYSINFO_QUANTITY;
    MCI_SYSINFO_PARMSA p = {0, out && room ? text : nullptr, number ? room : static_cast<DWORD>(sizeof text), at ? M32(at + 12) : 0, at ? M32(at + 16) : 0};
    const MCIERROR error = send(device, message, flags, at, &p);
    if (!error && number) std::memcpy(pointer<char>(out), text, 4);
    else if (!error) give_text(out, room, text, wide);
    return error;
}

void command(Cpu *c, bool wide)
{
    const uint32_t device = argument(c, 0), message = argument(c, 1), flags = argument(c, 2), at = argument(c, 3);
    MCIERROR error;
    switch (message) {
    case MCI_OPEN: error = open(flags, at, wide); break;
    case MCI_PLAY: case MCI_RECORD: case MCI_DELETE: error = plain<MCI_PLAY_PARMS>(device, message, flags, at, flags & (MCI_FROM | MCI_TO) ? 8 : 0); break;
    case MCI_SEEK: case MCI_CUE: error = plain<MCI_SEEK_PARMS>(device, message, flags, at, flags & MCI_TO ? 4 : 0); break;
    case MCI_STEP: error = plain<MCI_DGV_STEP_PARMS>(device, message, flags, at, flags & MCI_DGV_STEP_FRAMES ? 4 : 0); break;
    case MCI_STATUS: error = status(device, flags, at); break;
    case MCI_GETDEVCAPS: error = plain<MCI_GETDEVCAPS_PARMS>(device, message, flags, at); break;
    case MCI_SET: error = set(device, flags, at); break;
    case MCI_INFO: case MCI_SYSINFO: error = info(device, message, flags, at, wide); break;
    case MCI_WINDOW: error = window(device, flags, at, wide); break;
    case MCI_PUT: case MCI_WHERE: error = plain<MCI_DGV_RECT_PARMS>(device, message, flags, at, message == MCI_WHERE || flags & MCI_DGV_RECT ? 16 : 0); break;
    case MCI_SAVE: {
        const Text name(at ? M32(at + 4) : 0, wide);
        MCI_SAVE_PARMSA p = {0, name.at};
        error = send(device, message, flags, at, &p);
        break;
    }
    case MCI_SETAUDIO: {
        MCI_DGV_SETAUDIO_PARMSA p = {};
        if (at && flags & (MCI_DGV_SETAUDIO_ITEM | MCI_DGV_SETAUDIO_VALUE)) p.dwItem = M32(at + 4), p.dwValue = M32(at + 8);
        error = send(device, message, flags, at, &p);
        break;
    }
    case MCI_BREAK: {
        MCI_BREAK_PARMS p = {};
        error = send(device, message, flags, at, &p);
        break;
    }
    default: { // only a window for the notice, as far as the kit asks
        MCI_GENERIC_PARMS p = {};
        error = send(device, message, flags, at, &p);
        break;
    }
    }
    finish(c, error, 4);
}
void bridge_mciSendCommandA(Cpu *c) { command(c, false); }
void bridge_mciSendCommandW(Cpu *c) { command(c, true); }

void text_command(Cpu *c, bool wide)
{
    char answer[1024] = "";
    const uint32_t out = argument(c, 1), room = argument(c, 2);
    const Text text(argument(c, 0), wide);
    const MCIERROR error = mciSendStringA(text.at, out && room ? answer : nullptr, room < sizeof answer ? room : sizeof answer, window_of(argument(c, 3)));
    give_text(out, room, answer, wide);
    finish(c, error, 4);
}
void bridge_mciSendStringA(Cpu *c) { text_command(c, false); }
void bridge_mciSendStringW(Cpu *c) { text_command(c, true); }
void bridge_mciGetDeviceIDA(Cpu *c) { finish(c, mciGetDeviceIDA(Text(argument(c, 0), false).at), 1); }
void bridge_mciGetDeviceIDW(Cpu *c) { finish(c, mciGetDeviceIDA(Text(argument(c, 0), true).at), 1); }
void error_text(Cpu *c, bool wide)
{
    char text[256];
    const uint32_t out = argument(c, 1), room = argument(c, 2);
    const BOOL known = out && room ? mciGetErrorStringA(argument(c, 0), text, sizeof text) : FALSE;
    if (out && room) give_text(out, room, text, wide);
    finish(c, known, 3);
}
void bridge_mciGetErrorStringA(Cpu *c) { error_text(c, false); }
void bridge_mciGetErrorStringW(Cpu *c) { error_text(c, true); }

}

BRIDGE_TABLE(guest_bridge_mci) {
    {"mciSendCommandA", bridge_mciSendCommandA}, {"mciSendCommandW", bridge_mciSendCommandW}, {"mciSendStringA", bridge_mciSendStringA},
    {"mciSendStringW", bridge_mciSendStringW}, {"mciGetDeviceIDA", bridge_mciGetDeviceIDA}, {"mciGetDeviceIDW", bridge_mciGetDeviceIDW},
    {"mciGetErrorStringA", bridge_mciGetErrorStringA}, {"mciGetErrorStringW", bridge_mciGetErrorStringW}, {nullptr, nullptr}};
