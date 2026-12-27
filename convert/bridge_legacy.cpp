// Older Windows calls the game's shipped DLLs need: palettes, a few user32 messages and multimedia stubs.
#include "bridge.h"

#include <dsound.h>
#include <mmsystem.h>
#include <vector>

extern "C" void kit_key(WPARAM code, bool down, bool repeat);
#ifndef KEYEVENTF_KEYUP
#define KEYEVENTF_KEYUP 0x0002
#endif

namespace {

void bridge_DisableThreadLibraryCalls(Cpu *c) { finish(c, 1, 1); }
void bridge_GetDriveTypeA(Cpu *c) { finish(c, (uint32_t)GetDriveTypeA(pointer<const char>(argument(c, 0))), 1); }
void bridge_SetCurrentDirectoryA(Cpu *c) { finish(c, (uint32_t)SetCurrentDirectoryA(pointer<const char>(argument(c, 0))), 1); }
void bridge_mciSendCommandA(Cpu *c) { finish(c, MMSYSERR_NOTSUPPORTED, 4); }

void bridge_MessageBoxW(Cpu *c)
{
    int result = MessageBoxW(take<HWND>(argument(c, 0)), pointer<const WCHAR>(argument(c, 1)), pointer<const WCHAR>(argument(c, 2)), argument(c, 3));
    finish(c, (uint32_t)result, 4);
}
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
void bridge_SelectPalette(Cpu *c) { finish(c, argument(c, 1), 3); }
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
// These two are only for the GDI fallback path; the DirectDraw screen never needs them.
void bridge_GetDIBits(Cpu *c)
{
    if (argument(c, 5)) {
        BITMAPINFO *info = pointer<BITMAPINFO>(argument(c, 5));
        if (!argument(c, 4)) { info->bmiHeader.biSizeImage = 0; }
    }
    finish(c, 0, 7);
}
void bridge_StretchDIBits(Cpu *c) { finish(c, 0, 13); }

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
void bridge_waveOutPrepareHeader(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
void bridge_waveOutUnprepareHeader(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
void bridge_waveOutGetPosition(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
void bridge_waveOutRestart(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 1); }
void bridge_waveOutPause(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 1); }
void bridge_waveOutReset(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 1); }

}

BRIDGE_TABLE(guest_bridge_legacy) {
    {"DisableThreadLibraryCalls", bridge_DisableThreadLibraryCalls},
    {"GetDriveTypeA", bridge_GetDriveTypeA}, {"SetCurrentDirectoryA", bridge_SetCurrentDirectoryA},
    {"mciSendCommandA", bridge_mciSendCommandA},
    {"MessageBoxW", bridge_MessageBoxW}, {"RedrawWindow", bridge_RedrawWindow}, {"keybd_event", bridge_keybd_event},
    {"GetClassLongA", bridge_GetClassLongA}, {"SetClassLongA", bridge_SetClassLongA},
    {"CreatePalette", bridge_CreatePalette}, {"SelectPalette", bridge_SelectPalette}, {"RealizePalette", bridge_RealizePalette},
    {"GetPaletteEntries", bridge_GetPaletteEntries}, {"SetPaletteEntries", bridge_SetPaletteEntries},
    {"GetSystemPaletteEntries", bridge_GetSystemPaletteEntries}, {"GetDIBits", bridge_GetDIBits},
    {"StretchDIBits", bridge_StretchDIBits},
    CALL(midiOutShortMsg), CALL(midiOutSetVolume), CALL(midiOutClose), CALL(midiOutOpen), CALL(midiOutGetNumDevs),
    {"midiOutGetDevCapsA", bridge_midiOutGetDevCapsA}, {"joyGetPosEx", bridge_joyGetPosEx},
    {"waveOutPrepareHeader", bridge_waveOutPrepareHeader}, {"waveOutUnprepareHeader", bridge_waveOutUnprepareHeader},
    {"waveOutGetPosition", bridge_waveOutGetPosition}, {"waveOutRestart", bridge_waveOutRestart},
    {"waveOutPause", bridge_waveOutPause}, {"waveOutReset", bridge_waveOutReset},
    {nullptr, nullptr},
};
