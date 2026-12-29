// Small calls that a 64-bit program makes and the kit has only for narrow text, or not at all.
#include "bridge64.h"
#include "format64.h"

#include <imm.h>
#include <shellapi.h>

#include <algorithm>

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
static bool give(const std::string &text, WCHAR *out, size_t room) // with the zero at the end
{
    const std::u16string wide = to_wide64(text.data(), text.size());
    if (!out || !room) return false;
    const size_t fits = std::min(wide.size(), room - 1);
    std::memcpy(out, wide.data(), fits * 2);
    out[fits] = 0;
    return fits == wide.size();
}

// -- Sound's names and errors ----------------------------------------------------------------------------------

struct MidiCapsW { WORD maker, product; UINT version; WCHAR name[32]; WORD kind, voices, notes, channels; DWORD support; };
static MMRESULT own_midiOutGetDevCapsW(uint64_t device, MidiCapsW *out, UINT size)
{
    MIDIOUTCAPSA caps = {};
    if (const MMRESULT error = midiOutGetDevCapsA(device, &caps, sizeof caps)) return error;
    MidiCapsW wide = {caps.wMid, caps.wPid, caps.vDriverVersion, {}, caps.wTechnology, caps.wVoices, caps.wNotes, caps.wChannelMask, caps.dwSupport};
    give(caps.szPname, wide.name, 32);
    std::memcpy(static_cast<void *>(out), &wide, std::min<size_t>(size, sizeof wide));
    return MMSYSERR_NOERROR;
}
static const char *sound_error(MMRESULT error)
{
    static const char *const texts[] = {"The specified command was carried out.", "Undefined external error.", "A device ID has been used that is out of range for your system.",
        "The driver was not enabled.", "The specified device is already in use. Wait until it is free, and then try again.", "The specified device handle is invalid.",
        "There is no driver installed on your system.", "There is not enough memory available for this task. Quit one or more applications to increase available memory, and then try again.",
        "This function is not supported.", "An error number was specified that is not defined in the system.", "An invalid flag was passed to a system function.",
        "An invalid parameter was passed to a system function."};
    if (error == 32) return "The specified format is not supported or cannot be translated.";
    return error < std::size(texts) ? texts[error] : nullptr;
}
static MMRESULT own_waveOutGetErrorTextW(MMRESULT error, WCHAR *out, UINT room)
{
    const char *text = sound_error(error);
    if (!text) return MMSYSERR_BADERRNUM;
    return give(text, out, room), MMSYSERR_NOERROR;
}
static MMRESULT own_waveOutGetErrorTextA(MMRESULT error, char *out, UINT room)
{
    const char *text = sound_error(error);
    if (!text) return MMSYSERR_BADERRNUM;
    if (room) snprintf(out, room, "%s", text);
    return MMSYSERR_NOERROR;
}

// -- The system ----------------------------------------------------------------------------------------------------

static BOOL own_CreateDirectoryExW(const WCHAR *, const WCHAR *path, SECURITY_ATTRIBUTES *security) { return CreateDirectoryW(path, security); }
static BOOL own_CopyFileExW(const WCHAR *from, const WCHAR *to, uint64_t, uint64_t, BOOL *, DWORD flags) { return CopyFileW(from, to, flags & 1); }
static DWORD own_GetProcessId(HANDLE process) { return process == GetCurrentProcess() ? GetCurrentProcessId() : static_cast<DWORD>(fails(ERROR_INVALID_HANDLE)); }
static BOOL own_GetHandleInformation(HANDLE, DWORD *flags) { return *flags = 0, TRUE; }
static BOOL own_SetThreadErrorMode(DWORD mode, DWORD *before) { static DWORD now; return before ? *before = now : 0, now = mode, TRUE; }
static BOOL own_GetSystemTimeAdjustment(DWORD *adjustment, DWORD *step, BOOL *off) { return *adjustment = *step = 156250, *off = TRUE, TRUE; }
static BOOL own_IsDBCSLeadByteEx(UINT, BYTE) { return FALSE; }
static BOOL own_EnumSystemLocalesA(BOOL(CALLBACK *each)(char *), DWORD)
{
    char name[] = "00000409";
    return each(name), TRUE;
}
static LONG own_GetUserGeoID(DWORD) { return 244; } // the United States
static int own_GetGeoInfoW(LONG, DWORD what, WCHAR *out, int room, WORD)
{
    const std::string text = what == 4 ? "US" : what == 5 ? "USA" : what == 8 ? "United States" : ""; // GEO_ISO2, GEO_ISO3, GEO_FRIENDLYNAME
    if (text.empty()) return fails(ERROR_INVALID_PARAMETER);
    if (room && static_cast<size_t>(room) <= text.size()) return fails(ERROR_INSUFFICIENT_BUFFER);
    if (room) give(text, out, static_cast<size_t>(room));
    return static_cast<int>(text.size() + 1);
}
struct Zone { TIME_ZONE_INFORMATION plain; WCHAR key[128]; BYTE no_summer_time; };
static_assert(sizeof(Zone) == 432, "DYNAMIC_TIME_ZONE_INFORMATION");
static DWORD own_GetDynamicTimeZoneInformation(Zone *out)
{
    std::memset(static_cast<void *>(out), 0, sizeof *out);
    const DWORD now = GetTimeZoneInformation(&out->plain);
    std::memcpy(out->key, out->plain.StandardName, sizeof out->plain.StandardName);
    return now;
}

// -- OLE -------------------------------------------------------------------------------------------------------------

// Nobody asks for the error of another's object here.
static HRESULT own_SetErrorInfo(ULONG, void *) { return S_OK; }
static HRESULT own_GetErrorInfo(ULONG, void **out) { return out ? *out = nullptr, S_FALSE : E_INVALIDARG; }
struct Property { WORD type, none[3]; void *value, *more; };
static_assert(sizeof(Property) == 24, "PROPVARIANT");
static HRESULT own_PropVariantClear(Property *p)
{
    if (!p) return S_OK;
    if (p->type == 30 || p->type == 31 || p->type == 72) CoTaskMemFree(p->value); // VT_LPSTR, VT_LPWSTR, VT_CLSID
    else if (p->type == 65) CoTaskMemFree(p->more);                               // VT_BLOB
    else if (p->type == 8 /* VT_BSTR */) SysFreeString(static_cast<BSTR>(p->value));
    *p = {};
    return S_OK;
}

// -- Windows and keys ----------------------------------------------------------------------------------------------

static UINT own_DragQueryFileW(HDROP drop, UINT file, WCHAR *name, UINT room)
{
    if (file == ~0u) return DragQueryFileA(drop, file, nullptr, 0);
    std::string text(static_cast<size_t>(DragQueryFileA(drop, file, nullptr, 0)) + 1, 0);
    DragQueryFileA(drop, file, text.data(), static_cast<UINT>(text.size()));
    text.pop_back();
    const auto length = static_cast<UINT>(to_wide64(text.data(), text.size()).size());
    if (!name || !room) return length;
    give(text, name, room);
    return std::min(length, room - 1);
}
static int own_ToUnicode(UINT key, UINT scan, const BYTE *state, WCHAR *out, int room, UINT flags)
{
    WORD letter = 0;
    if (room < 1 || ToAscii(key, scan, state, &letter, flags) != 1) return 0;
    out[0] = letter;
    if (room > 1) out[1] = 0;
    return 1;
}
static int own_ToUnicodeEx(UINT key, UINT scan, const BYTE *state, WCHAR *out, int room, UINT flags, HANDLE) { return own_ToUnicode(key, scan, state, out, room, flags); }
static BOOL own_AttachThreadInput(DWORD, DWORD, BOOL) { return TRUE; } // all threads share the keyboard and the mouse
struct Flash { UINT size; HWND window; DWORD flags; UINT times; DWORD wait; };
static BOOL own_FlashWindowEx(const Flash *how) { return FlashWindow(how->window, how->flags != 0); }
static DWORD own_GetQueueStatus(UINT flags)
{
    MSG message;
    const DWORD waits = PeekMessageA(&message, nullptr, 0, 0, PM_NOREMOVE) ? flags & 0xffff : 0;
    return waits | waits << 16;
}
// Pictures for the Dock and the pointer: the Mac keeps its own, so any value that is not 0 will do.
static uint64_t own_CreateIconFromResource(const BYTE *, DWORD, BOOL, DWORD) { return reinterpret_cast<uint64_t>(LoadIconA(nullptr, nullptr)); }
static uint64_t own_CreateIconFromResourceEx(const BYTE *, DWORD, BOOL, DWORD, int, int, UINT) { return reinterpret_cast<uint64_t>(LoadIconA(nullptr, nullptr)); }
static uint64_t own_CreateIconIndirect(const void *) { return reinterpret_cast<uint64_t>(LoadIconA(nullptr, nullptr)); }
static HANDLE own_CopyImage(HANDLE picture, UINT type, int, int, UINT) { return type == IMAGE_BITMAP ? nullptr : picture; }

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_small64) {
    OWN64(midiOutGetDevCapsW), OWN64(waveOutGetErrorTextW), OWN64(waveOutGetErrorTextA), SAME64("waveInGetErrorTextW", own_waveOutGetErrorTextW),
    SAME64("waveInGetErrorTextA", own_waveOutGetErrorTextA), SAME64("midiOutGetErrorTextW", own_waveOutGetErrorTextW), SAME64("midiInGetErrorTextW", own_waveOutGetErrorTextW),
    OWN64(CreateDirectoryExW), OWN64(CopyFileExW), OWN64(GetProcessId), OWN64(GetHandleInformation), OWN64(SetThreadErrorMode), OWN64(GetSystemTimeAdjustment),
    OWN64(IsDBCSLeadByteEx), OWN64(EnumSystemLocalesA), OWN64(GetUserGeoID), OWN64(GetGeoInfoW), OWN64(GetDynamicTimeZoneInformation), OWN64(SetErrorInfo), OWN64(GetErrorInfo),
    OWN64(PropVariantClear), OWN64(DragQueryFileW), OWN64(ToUnicode), OWN64(ToUnicodeEx), OWN64(AttachThreadInput), OWN64(FlashWindowEx), OWN64(GetQueueStatus),
    OWN64(CreateIconFromResource), OWN64(CreateIconFromResourceEx), OWN64(CreateIconIndirect), OWN64(CopyImage), {nullptr, nullptr, nullptr},
};
