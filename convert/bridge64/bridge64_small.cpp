// Small calls that a 64-bit program makes and the kit has only for narrow text, or not at all.
#include "bridge64.h"
#include "format64.h"

#include <commctrl.h>
#include <imm.h>
#include <dsound.h>
#include <shellapi.h>
#include <wininet.h>
#include <xinput.h>

#include <algorithm>
#include <utility>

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

// The primary device comes first, with no identifier, and then the devices there are: here one.
template <class Letter> static HRESULT devices(BOOL(CALLBACK *each)(GUID *, const Letter *, const Letter *, void *), void *context, bool any)
{
    static GUID speakers = {0xdef00000, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}};
    static const Letter first[] = {'P', 'r', 'i', 'm', 'a', 'r', 'y', ' ', 'S', 'o', 'u', 'n', 'd', ' ', 'D', 'r', 'i', 'v', 'e', 'r', 0};
    static const Letter name[] = {'S', 'p', 'e', 'a', 'k', 'e', 'r', 's', 0}, module[] = {'d', 's', 'o', 'u', 'n', 'd', '.', 'd', 'l', 'l', 0}, none[] = {0};
    if (!each) return static_cast<HRESULT>(0x80070057); // DSERR_INVALIDPARAM
    if (any && each(nullptr, first, none, context)) each(&speakers, name, module, context);
    return S_OK;
}
static HRESULT own_DirectSoundEnumerateA(BOOL(CALLBACK *each)(GUID *, const char *, const char *, void *), void *context) { return devices(each, context, true); }
static HRESULT own_DirectSoundEnumerateW(BOOL(CALLBACK *each)(GUID *, const WCHAR *, const WCHAR *, void *), void *context) { return devices(each, context, true); }
// Nothing records here.
static HRESULT own_DirectSoundCaptureEnumerateA(BOOL(CALLBACK *each)(GUID *, const char *, const char *, void *), void *context) { return devices(each, context, false); }
static HRESULT own_DirectSoundCaptureEnumerateW(BOOL(CALLBACK *each)(GUID *, const WCHAR *, const WCHAR *, void *), void *context) { return devices(each, context, false); }

static HRESULT own_DirectSoundCaptureCreate(const GUID *, void **out, IUnknown *)
{
    return out ? *out = nullptr, static_cast<HRESULT>(0x88780078) : static_cast<HRESULT>(0x80070057); // DSERR_NODRIVER, DSERR_INVALIDPARAM
}

// -- Controllers: the parts that only have numbers -----------------------------------------------------------------

static DWORD own_XInputWaitForGuideButton(DWORD, DWORD, void *) { return ERROR_DEVICE_NOT_CONNECTED; }
static DWORD own_XInputPowerOffController(DWORD) { return ERROR_SUCCESS; }

// -- The system ----------------------------------------------------------------------------------------------------

static BOOL own_CreateDirectoryExW(const WCHAR *, const WCHAR *path, SECURITY_ATTRIBUTES *security) { return CreateDirectoryW(path, security); }
static BOOL own_CopyFileExW(const WCHAR *from, const WCHAR *to, uint64_t, uint64_t, BOOL *, DWORD flags) { return CopyFileW(from, to, flags & 1); }
static BOOL own_GetHandleInformation(HANDLE, DWORD *flags) { return *flags = 0, TRUE; }
static BOOL own_SetThreadErrorMode(DWORD mode, DWORD *before) { static DWORD now; return before ? *before = now : 0, now = mode, TRUE; }
static BOOL own_GetSystemTimeAdjustment(DWORD *adjustment, DWORD *step, BOOL *off) { return *adjustment = *step = 156250, *off = TRUE, TRUE; }
static BOOL own_IsDBCSLeadByteEx(UINT page, BYTE byte) { return kit_lead_byte(page, byte); }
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

// A text that names a resource, as "@tzres.dll,-112", is not found: Windows' own files are not here. Others are read as they are.
static LONG own_RegLoadMUIStringW(HKEY key, const WCHAR *name, WCHAR *out, DWORD room, DWORD *needed, DWORD flags, const WCHAR *)
{
    if ((flags & 1 /* REG_MUI_STRING_TRUNCATE */) && needed) return ERROR_INVALID_PARAMETER;
    DWORD kind = 0, size = 0;
    if (const LONG error = RegQueryValueExW(key, name, nullptr, &kind, nullptr, &size)) return error;
    if (kind != REG_SZ && kind != REG_EXPAND_SZ) return ERROR_INVALID_DATA;
    std::vector<WCHAR> text(size / 2 + 1);
    if (const LONG error = RegQueryValueExW(key, name, nullptr, &kind, reinterpret_cast<BYTE *>(text.data()), &size)) return error;
    if (text[0] == '@') return ERROR_FILE_NOT_FOUND;
    const size_t bytes = std::char_traits<char16_t>::length(reinterpret_cast<const char16_t *>(text.data())) * 2 + 2;
    if (needed) *needed = static_cast<DWORD>(bytes);
    if (room < bytes && !(flags & 1)) return ERROR_MORE_DATA;
    if (!out || room < 2) return ERROR_SUCCESS;
    const size_t fits = std::min<size_t>(bytes, room & ~1u);
    std::memcpy(out, text.data(), fits), out[fits / 2 - 1] = 0;
    return ERROR_SUCCESS;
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

struct Medium { DWORD kind; void *what, *owner; };
static_assert(sizeof(Medium) == 24, "STGMEDIUM");
static void released(void *object) // an object of the kit or of the program: both have the program's kind of table
{
    if (!object) return;
    const uint64_t self = reinterpret_cast<uint64_t>(object);
    guest_callback64((*static_cast<uint64_t **>(object))[2], &self, 1);
}
static void own_ReleaseStgMedium(Medium *m)
{
    if (!m) return;
    if (m->kind == 4 || m->kind == 8) released(m->what); // TYMED_ISTREAM, TYMED_ISTORAGE
    else if (!m->owner && m->kind == 1 /* TYMED_HGLOBAL */) GlobalFree(m->what);
    else if (!m->owner && m->kind == 16 /* TYMED_GDI */) DeleteObject(static_cast<HGDIOBJ>(m->what));
    else if (m->kind == 2 /* TYMED_FILE */) {
        if (!m->owner && m->what) DeleteFileW(static_cast<const WCHAR *>(m->what));
        CoTaskMemFree(m->what);
    }
    released(m->owner);
    *m = {};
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

static HDC own_CreateDCW(const WCHAR *driver, const WCHAR *device, const WCHAR *port, const void *mode)
{
    const std::string name = driver ? narrow64(driver) : "", of = device ? narrow64(device) : "";
    return CreateDCA(driver ? name.c_str() : nullptr, device ? of.c_str() : nullptr, port ? "" : nullptr, mode);
}

// -- The web, as on a PC without a connection: kit/src/platform/posix/internet.c and internet_requests.c ----------

static BOOL own_InternetReadFile(void *file, void *out, DWORD size, DWORD *read) { return InternetReadFile(file, out, size, read); }
static BOOL own_InternetQueryDataAvailable(void *file, DWORD *available, DWORD flags, uint64_t context) { return InternetQueryDataAvailable(file, available, flags, context); }
static BOOL own_InternetGetLastResponseInfoA(DWORD *error, char *text, DWORD *size) { return InternetGetLastResponseInfoA(error, text, size); }
static BOOL own_HttpEndRequestW(void *, void *, DWORD, uint64_t) { return fails(ERROR_INTERNET_DISCONNECTED); }
static uint64_t own_InternetSetStatusCallback(void *, uint64_t callback) // there will be nothing to tell it
{
    static uint64_t now;
    return std::exchange(now, callback);
}

// -- Activation contexts ------------------------------------------------------
// They say which version of a library a program gets, as a manifest names it. The kit has one version of each and reads no
// manifests, so Windows' answer for a file without one is right here: programs then go on without a context.

static const DWORD NO_MANIFEST = 1813 /* ERROR_RESOURCE_TYPE_NOT_FOUND */, NO_SECTION = 14000 /* ERROR_SXS_SECTION_NOT_FOUND */;
static HANDLE own_CreateActCtxW(const void *wanted) { return SetLastError(wanted ? NO_MANIFEST : ERROR_INVALID_PARAMETER), INVALID_HANDLE_VALUE; }
static BOOL own_ActivateActCtx(HANDLE context, ULONG_PTR *cookie)
{
    static ULONG_PTR last;
    if (context || !cookie) return fails(ERROR_INVALID_PARAMETER);
    return *cookie = ++last, TRUE; // none is one too: the program's own from when it started
}
static BOOL own_DeactivateActCtx(DWORD, ULONG_PTR cookie) { return cookie ? TRUE : fails(ERROR_INVALID_PARAMETER); }
static BOOL own_GetCurrentActCtx(HANDLE *context) { return context ? *context = nullptr, TRUE : fails(ERROR_INVALID_PARAMETER); }
static void own_ReleaseActCtx(HANDLE) {}
static BOOL own_FindActCtxSectionStringW(DWORD, const GUID *, ULONG, const WCHAR *, void *) { return fails(NO_SECTION); }
static BOOL own_QueryActCtxW(DWORD, HANDLE, void *, ULONG kind, void *out, SIZE_T size, SIZE_T *needed)
{
    struct Basic { HANDLE context; DWORD flags; }; // ActivationContextBasicInformation
    if (kind != 1) return fails(kind ? NO_SECTION : ERROR_INVALID_PARAMETER);
    if (needed) *needed = sizeof(Basic);
    if (!out || size < sizeof(Basic)) return fails(ERROR_INSUFFICIENT_BUFFER);
    return *static_cast<Basic *>(out) = {}, TRUE;
}

// -- Lists of pictures, whose handles point to nothing that a wrapper could look at --------------------------------

static void *own_ImageList_Create(int width, int height, UINT flags, int first, int grow) { return ImageList_Create(width, height, flags, first, grow); }
static void *own_ImageList_Duplicate(HIMAGELIST list) { return ImageList_Duplicate(list); }
static void *own_ImageList_LoadImageA(HINSTANCE module, const char *name, int width, int grow, COLORREF key, UINT type, UINT flags)
{
    return ImageList_LoadImageA(module, name, width, grow, key, type, flags);
}
static void *own_ImageList_GetDragImage(POINT *at, POINT *hot) { return ImageList_GetDragImage(at, hot); }

static void own_FatalAppExitA(UINT, const char *message) // Windows shows it in a window
{
    std::fprintf(stderr, "%s\n", message ? message : "");
    std::fflush(nullptr);
    ExitProcess(1);
}

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_small64) {
    OWN64(CreateActCtxW), SAME64("CreateActCtxA", own_CreateActCtxW), OWN64(ActivateActCtx), OWN64(DeactivateActCtx), OWN64(GetCurrentActCtx), OWN64(ReleaseActCtx),
    SAME64("AddRefActCtx", own_ReleaseActCtx), OWN64(FindActCtxSectionStringW), SAME64("FindActCtxSectionStringA", own_FindActCtxSectionStringW), OWN64(QueryActCtxW),
    OWN64(midiOutGetDevCapsW), OWN64(waveOutGetErrorTextW), OWN64(waveOutGetErrorTextA), SAME64("waveInGetErrorTextW", own_waveOutGetErrorTextW),
    SAME64("waveInGetErrorTextA", own_waveOutGetErrorTextA), SAME64("midiOutGetErrorTextW", own_waveOutGetErrorTextW), SAME64("midiInGetErrorTextW", own_waveOutGetErrorTextW),
    OWN64(DirectSoundEnumerateA), OWN64(DirectSoundEnumerateW), OWN64(DirectSoundCaptureEnumerateA), OWN64(DirectSoundCaptureEnumerateW),
    SAME64("DSOUND#2", own_DirectSoundEnumerateA), SAME64("DSOUND#3", own_DirectSoundEnumerateW), SAME64("DSOUND#7", own_DirectSoundCaptureEnumerateA),
    SAME64("DSOUND#8", own_DirectSoundCaptureEnumerateW),
    OWN64(DirectSoundCaptureCreate), SAME64("DSOUND#6", own_DirectSoundCaptureCreate), SAME64("DSOUND#12", own_DirectSoundCaptureCreate),
    SAME64("DirectSoundCaptureCreate8", own_DirectSoundCaptureCreate), // SDL2 and OpenAL Soft play through DirectSound only when they can also ask to record
    SAME64("XINPUT1_1#2", XInputGetState), SAME64("XINPUT1_1#3", XInputSetState), SAME64("XINPUT1_1#4", XInputGetCapabilities), SAME64("XINPUT1_1#5", XInputEnable),
    SAME64("XINPUT1_1#7", XInputGetBatteryInformation), SAME64("XINPUT1_1#8", XInputGetKeystroke), SAME64("XINPUT1_1#100", XInputGetState),
    SAME64("XINPUT1_1#101", own_XInputWaitForGuideButton), SAME64("XINPUT1_1#103", own_XInputPowerOffController),
    SAME64("XINPUT1_2#2", XInputGetState), SAME64("XINPUT1_2#3", XInputSetState), SAME64("XINPUT1_2#4", XInputGetCapabilities), SAME64("XINPUT1_2#5", XInputEnable),
    SAME64("XINPUT1_2#7", XInputGetBatteryInformation), SAME64("XINPUT1_2#8", XInputGetKeystroke), SAME64("XINPUT1_2#100", XInputGetState),
    SAME64("XINPUT1_2#101", own_XInputWaitForGuideButton), SAME64("XINPUT1_2#103", own_XInputPowerOffController),
    SAME64("XINPUT1_3#2", XInputGetState), SAME64("XINPUT1_3#3", XInputSetState), SAME64("XINPUT1_3#4", XInputGetCapabilities), SAME64("XINPUT1_3#5", XInputEnable),
    SAME64("XINPUT1_3#7", XInputGetBatteryInformation), SAME64("XINPUT1_3#8", XInputGetKeystroke), SAME64("XINPUT1_3#100", XInputGetState),
    SAME64("XINPUT1_3#101", own_XInputWaitForGuideButton), SAME64("XINPUT1_3#103", own_XInputPowerOffController),
    SAME64("XINPUT1_4#2", XInputGetState), SAME64("XINPUT1_4#3", XInputSetState), SAME64("XINPUT1_4#4", XInputGetCapabilities), SAME64("XINPUT1_4#5", XInputEnable),
    SAME64("XINPUT1_4#7", XInputGetBatteryInformation), SAME64("XINPUT1_4#8", XInputGetKeystroke), SAME64("XINPUT1_4#100", XInputGetState),
    SAME64("XINPUT1_4#101", own_XInputWaitForGuideButton), SAME64("XINPUT1_4#103", own_XInputPowerOffController),
    OWN64(RegLoadMUIStringW), OWN64(ReleaseStgMedium), CALL64(CreateDCA), OWN64(CreateDCW),
    OWN64(CreateDirectoryExW), OWN64(CopyFileExW), OWN64(GetHandleInformation), OWN64(SetThreadErrorMode), OWN64(GetSystemTimeAdjustment),
    OWN64(IsDBCSLeadByteEx), OWN64(EnumSystemLocalesA), OWN64(GetUserGeoID), OWN64(GetGeoInfoW), OWN64(GetDynamicTimeZoneInformation), OWN64(SetErrorInfo), OWN64(GetErrorInfo),
    OWN64(PropVariantClear), OWN64(DragQueryFileW), OWN64(ToUnicode), OWN64(ToUnicodeEx), OWN64(AttachThreadInput), OWN64(FlashWindowEx), OWN64(GetQueueStatus),
    OWN64(CreateIconFromResource), OWN64(CreateIconFromResourceEx), OWN64(CreateIconIndirect), OWN64(CopyImage),
    OWN64(InternetReadFile), OWN64(InternetQueryDataAvailable), OWN64(InternetGetLastResponseInfoA), CALL64(InternetWriteFile), CALL64(InternetCrackUrlA),
    CALL64(InternetCanonicalizeUrlA), CALL64(InternetSetOptionA), CALL64(InternetQueryOptionA), OWN64(InternetSetStatusCallback), CALL64(InternetGetConnectedState), CALL64(HttpOpenRequestA),
    CALL64(HttpAddRequestHeadersA), CALL64(HttpSendRequestA), CALL64(HttpSendRequestExA), CALL64(HttpEndRequestA), OWN64(HttpEndRequestW), CALL64(HttpQueryInfoA), CALL64(FtpOpenFileA),
    CALL64(FtpSetCurrentDirectoryA), CALL64(FtpGetFileSize),
    OWN64(ImageList_Create), OWN64(ImageList_Duplicate), OWN64(ImageList_LoadImageA), OWN64(ImageList_GetDragImage), SAME64("COMCTL32#17", InitCommonControls), OWN64(FatalAppExitA), {nullptr, nullptr, nullptr},
};
