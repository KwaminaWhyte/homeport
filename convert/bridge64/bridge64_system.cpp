// Calls around a game that the kit has no part for: jobs, rights, Windows Runtime, the desktop's effects, touch. Those that Windows
// may refuse are refused in its own way, so that a program goes on without them.
#include "bridge64.h"
#include "format64.h"

#include <mach/mach.h>
#include <mmsystem.h>
#include <net/if.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <utility>

#define SAME64(name, function) {name, automatic64<&function>, reinterpret_cast<const void *>(&function)}

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
static HANDLE plain_handle() { return CreateEventA(nullptr, TRUE, FALSE, nullptr); } // something that CloseHandle can close

// -- Jobs: a program can put itself in one, and nothing more comes of it ----------------------------------------------------

struct Job { bool holds_us; DWORD limits; };
static std::map<HANDLE, Job> jobs;
static HANDLE own_CreateJobObjectA(void *, const char *)
{
    HANDLE job = plain_handle();
    if (job) jobs[job] = {};
    return job;
}
static HANDLE own_CreateJobObjectW(void *, const WCHAR *) { return own_CreateJobObjectA(nullptr, nullptr); }
static BOOL own_AssignProcessToJobObject(HANDLE job, HANDLE process)
{
    auto found = jobs.find(job);
    if (found == jobs.end()) return fails(ERROR_INVALID_HANDLE);
    if (process == GetCurrentProcess()) found->second.holds_us = true;
    return TRUE;
}
static BOOL own_SetInformationJobObject(HANDLE job, int kind, const void *info, DWORD size)
{
    auto found = jobs.find(job);
    if (found == jobs.end()) return fails(ERROR_INVALID_HANDLE);
    if ((kind == 2 || kind == 9) && info && size >= 20) std::memcpy(&found->second.limits, static_cast<const uint8_t *>(info) + 16, 4); // LimitFlags
    return TRUE;
}
static BOOL own_QueryInformationJobObject(HANDLE job, int kind, void *info, DWORD size, DWORD *used)
{
    auto found = job ? jobs.find(job) : jobs.begin();
    if (found == jobs.end()) return fails(job ? ERROR_INVALID_HANDLE : ERROR_NOT_FOUND);
    const DWORD needs = kind == 2 ? 64 : kind == 9 ? 144 : 0; // JOBOBJECT_BASIC_LIMIT_INFORMATION and the extended one, which starts with it
    if (!needs) return fails(ERROR_INVALID_PARAMETER);
    if (!info || size < needs) return fails(24 /* ERROR_BAD_LENGTH */);
    std::memset(info, 0, needs);
    std::memcpy(static_cast<uint8_t *>(info) + 16, &found->second.limits, 4);
    if (used) *used = needs;
    return TRUE;
}
static BOOL own_TerminateJobObject(HANDLE job, UINT code)
{
    auto found = jobs.find(job);
    if (found == jobs.end()) return fails(ERROR_INVALID_HANDLE);
    if (found->second.holds_us) ExitProcess(code);
    return TRUE;
}
static BOOL own_IsProcessInJob(HANDLE, HANDLE job, BOOL *in)
{
    if (!in) return fails(ERROR_INVALID_PARAMETER);
    *in = FALSE;
    for (const auto &[handle, one] : jobs) if ((!job || handle == job) && one.holds_us) *in = TRUE;
    return TRUE;
}

// -- Rights: an ordinary user's --------------------------------------------------------------------------------------------

static BOOL own_OpenProcessToken(HANDLE, DWORD, HANDLE *token) { return token ? (*token = plain_handle()) != nullptr : fails(ERROR_INVALID_PARAMETER); }
static BOOL own_OpenThreadToken(HANDLE, DWORD, BOOL, HANDLE *) { return fails(1008 /* ERROR_NO_TOKEN */); }
static BOOL own_GetTokenInformation(HANDLE, int kind, void *info, DWORD size, DWORD *used)
{
    // S-1-5-21-1-1-1-1001 for TokenUser, the medium label S-1-16-8192 for TokenIntegrityLevel; both are a pointer, attributes and the SID.
    static const uint8_t user[] = {1, 5, 0, 0, 0, 0, 0, 5, 21, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0xe9, 3, 0, 0}, medium[] = {1, 1, 0, 0, 0, 0, 0, 16, 0, 0x20, 0, 0};
    const uint8_t *sid = kind == 1 ? user : kind == 25 ? medium : nullptr;
    const DWORD sid_size = kind == 1 ? sizeof user : sizeof medium, needs = sid ? 16 + sid_size : kind == 18 || kind == 20 ? 4 : 0; // 18: kind of elevation, 20: elevated
    if (!needs) return fails(ERROR_INVALID_PARAMETER);
    if (used) *used = needs;
    if (!info || size < needs) return fails(ERROR_INSUFFICIENT_BUFFER);
    if (sid) {
        auto out = static_cast<uint8_t *>(info);
        const uint64_t at = reinterpret_cast<uint64_t>(out + 16), attributes = kind == 25 ? 0x20 : 0;
        std::memcpy(out, &at, 8), std::memcpy(out + 8, &attributes, 8), std::memcpy(out + 16, sid, sid_size);
    } else *static_cast<DWORD *>(info) = kind == 18 ? 1 : 0; // TokenElevationTypeDefault; not elevated
    return TRUE;
}
static BOOL own_LookupPrivilegeValueW(const WCHAR *, const WCHAR *name, uint64_t *id) { return name && id ? *id = 20, TRUE : fails(ERROR_INVALID_PARAMETER); }
static BOOL own_LookupPrivilegeValueA(const char *, const char *name, uint64_t *id) { return name && id ? *id = 20, TRUE : fails(ERROR_INVALID_PARAMETER); }
static BOOL own_AdjustTokenPrivileges(HANDLE, BOOL, const void *, DWORD, void *, DWORD *) { return SetLastError(1300 /* ERROR_NOT_ALL_ASSIGNED */), TRUE; }

// -- Windows Runtime: its strings work, its classes are not here -----------------------------------------------------------

static const HRESULT NO_CLASS_HERE = static_cast<HRESULT>(0x80040154u); // REGDB_E_CLASSNOTREG
struct RuntimeText { UINT flags, length, padding[2]; const WCHAR *text; }; // HSTRING_HEADER, 24 bytes
static_assert(sizeof(RuntimeText) == 24);
static HRESULT own_RoInitialize(int) { return S_OK; }
static void own_RoUninitialize() {}
static HRESULT own_RoGetActivationFactory(const RuntimeText *, REFIID, void **out) { return out ? *out = nullptr, NO_CLASS_HERE : E_POINTER; }
static HRESULT own_RoActivateInstance(const RuntimeText *, void **out) { return out ? *out = nullptr, NO_CLASS_HERE : E_POINTER; }
static HRESULT own_WindowsCreateString(const WCHAR *text, UINT length, RuntimeText **out)
{
    if (!out || (!text && length)) return E_POINTER;
    if (!length) return *out = nullptr, S_OK; // an empty one is null
    auto made = static_cast<uint8_t *>(calloc(1, sizeof(RuntimeText) + 2 * (size_t{length} + 1)));
    if (!made) return E_OUTOFMEMORY;
    std::memcpy(made + sizeof(RuntimeText), text, 2 * size_t{length});
    *out = reinterpret_cast<RuntimeText *>(made);
    **out = {1, length, {}, reinterpret_cast<const WCHAR *>(made + sizeof(RuntimeText))};
    return S_OK;
}
static HRESULT own_WindowsCreateStringReference(const WCHAR *text, UINT length, RuntimeText *header, RuntimeText **out)
{
    if (!out || !header || (!text && length)) return E_POINTER;
    if (text && text[length]) return E_INVALIDARG;
    *header = {0, length, {}, text};
    return *out = length ? header : nullptr, S_OK;
}
static HRESULT own_WindowsDeleteString(RuntimeText *text)
{
    if (text && text->flags & 1) free(text);
    return S_OK;
}
static const WCHAR *own_WindowsGetStringRawBuffer(const RuntimeText *text, UINT *length)
{
    static const WCHAR nothing[1] = {};
    if (length) *length = text ? text->length : 0;
    return text ? text->text : nothing;
}
static HRESULT own_CoSetProxyBlanket(void *, DWORD, DWORD, const void *, DWORD, DWORD, const void *, DWORD) { return S_OK; } // every object is in this process
static HRESULT own_CoInitializeSecurity(const void *, LONG, const void *, const void *, DWORD, DWORD, const void *, DWORD, const void *) { return S_OK; }
static HRESULT own_DoDragDrop(void *, void *, DWORD, DWORD *effect) { return effect ? *effect = 0, 0x40101 /* DRAGDROP_S_CANCEL */ : E_INVALIDARG; }
static HRESULT own_CreateStreamOnHGlobal(uint64_t, BOOL, void **out) { return out ? *out = nullptr, E_NOTIMPL : E_INVALIDARG; }

// -- The program's own modules, for reports of crashes ----------------------------------------------------------------------

static const GuestModule64 *module_from(uint64_t handle)
{
    const int number = guest_module_at64(handle);
    return number >= 0 && guest_base64(static_cast<size_t>(number)) == handle ? &guest_modules64[number] : nullptr;
}
static BOOL own_K32EnumProcessModules(HANDLE, uint64_t *out, DWORD size, DWORD *needs)
{
    DWORD count = 0;
    for (size_t i = 0; i < guest_module_count64; ++i) {
        if (!guest_module_started64(i)) continue;
        if (out && (count + 1) * 8 <= size) out[count] = guest_base64(i);
        ++count;
    }
    if (needs) *needs = count * 8;
    return TRUE;
}
struct ModuleInfo { uint64_t base; DWORD size; uint64_t entry; }; // MODULEINFO
static BOOL own_K32GetModuleInformation(HANDLE, uint64_t handle, ModuleInfo *out, DWORD size)
{
    if (!handle) handle = guest_base64(0);
    const GuestModule64 *module = module_from(handle);
    if (!module) return fails(ERROR_INVALID_HANDLE);
    if (!out || size < sizeof *out) return fails(ERROR_INSUFFICIENT_BUFFER);
    return *out = {handle, module->image_size, handle + module->entry}, TRUE;
}
static DWORD own_K32GetModuleBaseNameW(HANDLE, uint64_t handle, WCHAR *out, DWORD room)
{
    const GuestModule64 *module = module_from(handle ? handle : guest_base64(0));
    if (!module || !out || !room) return fails(module ? ERROR_INVALID_PARAMETER : ERROR_INVALID_HANDLE);
    const std::u16string name = to_wide64(module->name, std::strlen(module->name));
    const size_t fits = std::min<size_t>(name.size(), room - 1);
    std::memcpy(out, name.data(), fits * 2);
    return out[fits] = 0, static_cast<DWORD>(fits);
}
static DWORD own_K32GetModuleBaseNameA(HANDLE, uint64_t handle, char *out, DWORD room)
{
    const GuestModule64 *module = module_from(handle ? handle : guest_base64(0));
    if (!module || !out || !room) return fails(module ? ERROR_INVALID_PARAMETER : ERROR_INVALID_HANDLE);
    const size_t fits = std::min<size_t>(std::strlen(module->name), room - 1);
    std::memcpy(out, module->name, fits);
    return out[fits] = 0, static_cast<DWORD>(fits);
}

// -- The machine -----------------------------------------------------------------------------------------------------------

static LONG own_GetCurrentPackageId(UINT *, void *) { return 15700; } // APPMODEL_ERROR_NO_PACKAGE
static BOOL own_GetSystemTimes(uint64_t *idle, uint64_t *kernel, uint64_t *user) // the system's time has the idle time in it
{
    host_cpu_load_info_data_t load = {};
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    static const host_t host = mach_host_self();
    if (host_statistics(host, HOST_CPU_LOAD_INFO, reinterpret_cast<host_info_t>(&load), &count) != KERN_SUCCESS) return fails(ERROR_GEN_FAILURE);
    const auto ticks = [&](int state) { return uint64_t{load.cpu_ticks[state]} * 100000; }; // 100 a second, in 100 ns
    if (idle) *idle = ticks(CPU_STATE_IDLE);
    if (kernel) *kernel = ticks(CPU_STATE_IDLE) + ticks(CPU_STATE_SYSTEM);
    if (user) *user = ticks(CPU_STATE_USER) + ticks(CPU_STATE_NICE);
    return TRUE;
}
static LONG own_RegNotifyChangeKeyValue(HKEY, BOOL, DWORD, HANDLE, BOOL later) { return later ? 0 : ERROR_NOT_SUPPORTED; } // no other program changes this registry
static LONG own_NtQuerySystemInformation(int, void *, ULONG, ULONG *) { return static_cast<LONG>(0xc0000002u); } // STATUS_NOT_IMPLEMENTED
static LONG own_BCryptOpenAlgorithmProvider(uint64_t *out, const WCHAR *name, const WCHAR *, ULONG)
{
    if (!out || !name) return static_cast<LONG>(0xc000000du); // STATUS_INVALID_PARAMETER
    if (narrow64(name) != "RNG") return *out = 0, static_cast<LONG>(0xc0000225u); // STATUS_NOT_FOUND
    return *out = 0x5247, 0;
}
static LONG own_BCryptCloseAlgorithmProvider(uint64_t, ULONG) { return 0; }
static MCIERROR own_mciSendStringW(const WCHAR *command, WCHAR *out, UINT room, HWND window)
{
    char answer[512] = "";
    if (!command) return MCIERR_MISSING_COMMAND_STRING;
    const MCIERROR error = mciSendStringA(narrow64(command).c_str(), answer, sizeof answer, window);
    if (!out || !room) return error;
    const std::u16string wide = to_wide64(answer, std::strlen(answer));
    if (wide.size() >= room) return *out = 0, error ? error : MCIERR_PARAM_OVERFLOW;
    std::memcpy(out, wide.data(), wide.size() * 2);
    return out[wide.size()] = 0, error;
}
static HANDLE own_AvSetMmThreadCharacteristicsW(const WCHAR *, DWORD *index) { return index ? *index = 1, reinterpret_cast<HANDLE>(0x4176) : nullptr; }
static HANDLE own_AvSetMmThreadCharacteristicsA(const char *, DWORD *index) { return own_AvSetMmThreadCharacteristicsW(nullptr, index); }
static BOOL own_AvRevertMmThreadCharacteristics(HANDLE) { return TRUE; }
static HRESULT own_ActivateAudioInterfaceAsync(const WCHAR *, REFIID, const void *, void *, void **out) { return out ? *out = nullptr, E_NOTIMPL : E_POINTER; }
static HRESULT own_DXGIGetDebugInterface(REFIID, void **out) { return out ? *out = nullptr, E_NOINTERFACE : E_POINTER; }
static HRESULT own_DXGIGetDebugInterface1(UINT, REFIID, void **out) { return own_DXGIGetDebugInterface(IID_IUnknown, out); }

// -- Windows and the desktop -----------------------------------------------------------------------------------------------

static BOOL own_AdjustWindowRectExForDpi(RECT *rect, DWORD style, BOOL menu, DWORD more, UINT) { return AdjustWindowRectEx(rect, style, menu, more); }
static BOOL own_EnableNonClientDpiScaling(HWND) { return TRUE; }
static uint64_t own_SetThreadDpiAwarenessContext(uint64_t context)
{
    static uint64_t now = static_cast<uint64_t>(-1); // DPI_AWARENESS_CONTEXT_UNAWARE
    return context ? std::exchange(now, context) : (SetLastError(ERROR_INVALID_PARAMETER), 0);
}
static HRESULT own_GetProcessDpiAwareness(HANDLE, int *awareness) { return awareness ? *awareness = 2, S_OK : E_INVALIDARG; } // for each monitor
static BOOL own_RegisterTouchWindow(HWND, ULONG) { return TRUE; } // no touch ever comes
static BOOL own_GetTouchInputInfo(HANDLE, UINT, void *, int) { return fails(ERROR_INVALID_HANDLE); }
static BOOL own_CloseTouchInputHandle(HANDLE) { return fails(ERROR_INVALID_HANDLE); }
static int own_GetWindowRgn(HWND, void *) { return 0; } // ERROR: the window has none
static BOOL own_UpdateLayeredWindow(HWND, void *, const void *, const void *, void *, const void *, DWORD, const void *, DWORD) { return fails(ERROR_NOT_SUPPORTED); }
static HWND own_FindWindowExW(HWND parent, HWND after, const WCHAR *type, const WCHAR *title)
{
    if (parent || after || reinterpret_cast<uint64_t>(type) >> 16 == 0) return nullptr; // child windows are not looked for
    return FindWindowA(narrow64(type).c_str(), title ? narrow64(title).c_str() : nullptr);
}
static int own_GetClassNameW(HWND window, WCHAR *out, int room)
{
    char name[256];
    const int length = std::min(GetClassNameA(window, name, sizeof name), room - 1);
    if (!out || room <= 0) return fails(ERROR_INVALID_PARAMETER);
    if (length <= 0) return 0;
    const std::u16string wide = to_wide64(name, static_cast<size_t>(length));
    std::memcpy(out, wide.data(), wide.size() * 2);
    return out[wide.size()] = 0, static_cast<int>(wide.size());
}
static HICON own_CopyIcon(HICON icon) { return icon; } // DestroyIcon frees nothing, so one can stand for both
static HKL own_LoadKeyboardLayoutW(const WCHAR *, UINT) { return GetKeyboardLayout(0); }
static SHORT own_VkKeyScanExW(WCHAR letter, HKL)
{
    if (letter > 0xff) return -1;
    for (UINT key = 0x20; key < 0xe0; ++key)
        if (MapVirtualKeyA(key, 2) == static_cast<UINT>(letter >= 'a' && letter <= 'z' ? letter - 32 : letter)) return static_cast<SHORT>(key | (letter >= 'A' && letter <= 'Z' ? 0x100 : 0));
    return -1;
}
static void own_mouse_event(DWORD, DWORD, DWORD, DWORD, uint64_t) {} // no program moves the user's pointer
static BOOL own_AppendMenuW(HMENU, UINT, uint64_t, const WCHAR *) { return fails(ERROR_INVALID_HANDLE); } // CreatePopupMenu gives none
static BOOL own_InsertMenuItemW(HMENU, UINT, BOOL, const void *) { return fails(ERROR_INVALID_HANDLE); }
static HRESULT own_DwmFlush() { return Sleep(16), S_OK; } // until the next picture of the screen
static HRESULT own_DwmEnableBlurBehindWindow(HWND, const void *) { return S_OK; }
static HRESULT own_DwmExtendFrameIntoClientArea(HWND, const void *) { return S_OK; }
static HRESULT own_DwmGetWindowAttribute(HWND window, DWORD kind, void *out, DWORD size)
{
    if (!out) return E_INVALIDARG;
    if (kind == 9 && size >= sizeof(RECT)) return GetWindowRect(window, static_cast<RECT *>(out)) ? S_OK : E_HANDLE; // DWMWA_EXTENDED_FRAME_BOUNDS
    if ((kind == 1 || kind == 14) && size >= 4) return *static_cast<DWORD *>(out) = kind == 1, S_OK; // drawn by the desktop, and not cloaked
    return E_INVALIDARG;
}

// -- The shell -------------------------------------------------------------------------------------------------------------

static int own_SHFileOperationA(void *) { return 0x78; }
static int own_SHFileOperationW(void *) { return 0x78; } // DE_ACCESSDENIEDSRC: no program sweeps folders away
static BOOL own_DragQueryPoint(void *, POINT *) { return FALSE; }
static UINT own_ExtractIconExW(const WCHAR *, int, void *, void *, UINT) { return 0; }
static HRESULT own_SetCurrentProcessExplicitAppUserModelID(const WCHAR *) { return S_OK; }

// -- Devices ---------------------------------------------------------------------------------------------------------------

static DWORD own_CM_Register_Notification(const void *, void *, void *, void **out) { return out ? void(*out = nullptr) : void(), 0x20; } // CR_CALL_NOT_IMPLEMENTED
static DWORD own_CM_Unregister_Notification(void *) { return 0; }
static void own_HidD_GetHidGuid(GUID *out) { static const GUID hid = {0x4d1e55b2, 0xf16f, 0x11cf, {0x88, 0xcb, 0, 0x11, 0x11, 0, 0, 0x30}}; if (out) *out = hid; }
static BOOL own_HidD_GetAttributes(HANDLE, void *) { return fails(ERROR_INVALID_HANDLE); }
static BOOL own_HidD_GetPreparsedData(HANDLE, void **) { return fails(ERROR_INVALID_HANDLE); }
static BOOL own_HidD_FreePreparsedData(void *) { return fails(ERROR_INVALID_HANDLE); }
static BOOL own_HidD_GetProductString(HANDLE, void *, ULONG) { return fails(ERROR_INVALID_HANDLE); }
static LONG own_HidP_GetCaps(void *, void *) { return static_cast<LONG>(0xc0110001u); } // HIDP_STATUS_INVALID_PREPARSED_DATA

// -- The user's folder, reports of errors, and what ntdll says of the process ------------------------------------------

template <class T, auto Folder> static BOOL profile(HANDLE, T *out, DWORD *room)
{
    T path[MAX_PATH] = {};
    if (!room) return fails(ERROR_INVALID_PARAMETER);
    if (Folder(nullptr, CSIDL_PROFILE, nullptr, 0, path) != S_OK) return fails(ERROR_PATH_NOT_FOUND);
    DWORD size = 1;
    while (path[size - 1]) ++size;
    const DWORD had = std::exchange(*room, size);
    if (!out || had < size) return fails(ERROR_INSUFFICIENT_BUFFER);
    return std::memcpy(out, path, size * sizeof(T)), TRUE;
}
static UINT own_GetErrorMode()
{
    const UINT mode = SetErrorMode(0);
    return SetErrorMode(mode), mode;
}
static std::atomic<DWORD> report_flags; // Windows Error Reporting, which does not report anything here
static HRESULT own_WerSetFlags(DWORD flags) { return report_flags = flags, S_OK; }
static HRESULT own_WerGetFlags(HANDLE, DWORD *out) { return *out = report_flags, S_OK; }
static uint64_t own_RtlGetCurrentPeb() { return M64(guest_cpu64()->teb + 0x60); }

BRIDGE_TABLE64(guest_system64) {
    {"GetUserProfileDirectoryA", automatic64<&profile<char, &SHGetFolderPathA>>, reinterpret_cast<const void *>(&profile<char, &SHGetFolderPathA>)},
    {"GetUserProfileDirectoryW", automatic64<&profile<WCHAR, &SHGetFolderPathW>>, reinterpret_cast<const void *>(&profile<WCHAR, &SHGetFolderPathW>)},
    OWN64(GetErrorMode), OWN64(WerSetFlags), OWN64(WerGetFlags), OWN64(RtlGetCurrentPeb),
    OWN64(CreateJobObjectA), OWN64(CreateJobObjectW), OWN64(AssignProcessToJobObject), OWN64(SetInformationJobObject), OWN64(QueryInformationJobObject), OWN64(TerminateJobObject),
    OWN64(IsProcessInJob), OWN64(OpenProcessToken), OWN64(OpenThreadToken), OWN64(GetTokenInformation), OWN64(LookupPrivilegeValueW), OWN64(LookupPrivilegeValueA),
    OWN64(AdjustTokenPrivileges), OWN64(RoInitialize), OWN64(RoUninitialize), OWN64(RoGetActivationFactory), OWN64(RoActivateInstance), OWN64(WindowsCreateString),
    OWN64(WindowsCreateStringReference), OWN64(WindowsDeleteString), OWN64(WindowsGetStringRawBuffer), OWN64(CoSetProxyBlanket), OWN64(CoInitializeSecurity), OWN64(DoDragDrop),
    OWN64(CreateStreamOnHGlobal), OWN64(GetCurrentPackageId), OWN64(GetSystemTimes), OWN64(NtQuerySystemInformation), OWN64(BCryptOpenAlgorithmProvider),
    OWN64(BCryptCloseAlgorithmProvider), OWN64(AvSetMmThreadCharacteristicsW), OWN64(AvSetMmThreadCharacteristicsA), OWN64(AvRevertMmThreadCharacteristics),
    OWN64(ActivateAudioInterfaceAsync), OWN64(DXGIGetDebugInterface), OWN64(DXGIGetDebugInterface1),
    OWN64(AdjustWindowRectExForDpi), OWN64(EnableNonClientDpiScaling), OWN64(SetThreadDpiAwarenessContext),
    OWN64(GetProcessDpiAwareness), OWN64(RegisterTouchWindow), OWN64(GetTouchInputInfo), OWN64(CloseTouchInputHandle), OWN64(GetWindowRgn), OWN64(UpdateLayeredWindow),
    OWN64(FindWindowExW), OWN64(LoadKeyboardLayoutW), OWN64(VkKeyScanExW), OWN64(mouse_event), OWN64(AppendMenuW), OWN64(InsertMenuItemW), OWN64(DwmFlush),
    OWN64(DwmEnableBlurBehindWindow), OWN64(DwmExtendFrameIntoClientArea), OWN64(DwmGetWindowAttribute), OWN64(SHFileOperationA), OWN64(SHFileOperationW), OWN64(DragQueryPoint),
    OWN64(ExtractIconExW), OWN64(SetCurrentProcessExplicitAppUserModelID), OWN64(CM_Register_Notification), OWN64(CM_Unregister_Notification), OWN64(HidD_GetHidGuid),
    OWN64(HidD_GetAttributes), OWN64(HidD_GetPreparsedData), OWN64(HidD_FreePreparsedData), OWN64(HidD_GetProductString), OWN64(HidP_GetCaps), CALL64(GetClassNameA), OWN64(GetClassNameW),
    OWN64(CopyIcon), OWN64(mciSendStringW), OWN64(RegNotifyChangeKeyValue), OWN64(K32EnumProcessModules), SAME64("EnumProcessModules", own_K32EnumProcessModules),
    OWN64(K32GetModuleInformation), SAME64("GetModuleInformation", own_K32GetModuleInformation), OWN64(K32GetModuleBaseNameW), SAME64("GetModuleBaseNameW", own_K32GetModuleBaseNameW),
    OWN64(K32GetModuleBaseNameA), SAME64("GetModuleBaseNameA", own_K32GetModuleBaseNameA), CALL64(if_nametoindex),
    {nullptr, nullptr, nullptr},
};
