// What a program asks about devices, threads and handles, and the variables of the C library that MinGW's programs read. No device is there.
#include "report.h"

typedef unsigned short u16;
struct Guid { u32 a; u16 b, c; unsigned char d[8]; };
API int __lc_codepage;
API u32 __lc_handle[6];
API HANDLE __stdcall SetupDiGetClassDevsA(const Guid *, const char *, HANDLE, u32);
API int __stdcall SetupDiEnumDeviceInterfaces(HANDLE, void *, const Guid *, u32, void *);
API int __stdcall SetupDiDestroyDeviceInfoList(HANDLE);
API void __stdcall HidD_GetHidGuid(Guid *);
API unsigned char __stdcall HidD_GetAttributes(HANDLE, void *);
API unsigned char __stdcall HidD_SetFeature(HANDLE, void *, u32);
API HANDLE __stdcall GetCurrentThread();
API HANDLE __stdcall CreateEventA(void *, int, int, const char *);
API u32 __stdcall SignalObjectAndWait(HANDLE, HANDLE, u32, int);
API u32 __stdcall WaitForSingleObject(HANDLE, u32);
API int __stdcall SetThreadPriorityBoost(HANDLE, int);
API int __stdcall GetThreadPriorityBoost(HANDLE, int *);
API int __stdcall SetHandleInformation(HANDLE, u32, u32);
API int __stdcall GetHandleInformation(HANDLE, u32 *);
API u32 __stdcall QueryDosDeviceA(const char *, char *, u32);
API int __stdcall EnumSystemLocalesW(int(__stdcall *)(const u16 *), u32);
API HANDLE __stdcall RegisterEventSourceA(const char *, const char *);
API int __stdcall RegCreateKeyExA(HANDLE, const char *, u32, char *, u32, u32, void *, HANDLE *, u32 *);
API int __stdcall RegSetValueExA(HANDLE, const char *, u32, u32, const void *, u32);
API int __stdcall RegQueryValueA(HANDLE, const char *, char *, int *);
API int __stdcall RegQueryValueW(HANDLE, const u16 *, u16 *, int *);
API int __stdcall RegCloseKey(HANDLE);
API int __stdcall RegDeleteKeyA(HANDLE, const char *);
API int __stdcall SetEnvironmentVariableA(const char *, const char *);
API u32 __stdcall GetEnvironmentVariableA(const char *, char *, u32);
API HANDLE __stdcall CreateSemaphoreExW(void *, int, int, const u16 *, u32, u32);
API int __stdcall ReleaseSemaphore(HANDLE, int, int *);
API int __stdcall GetUserDefaultLocaleName(u16 *, int);
API HANDLE __stdcall FindFirstVolumeW(u16 *, u32);
API int __stdcall FindVolumeClose(HANDLE);
API int __stdcall GetVolumeInformationW(const u16 *, u16 *, u32, u32 *, u32 *, u32 *, u16 *, u32);
API int __stdcall EnumDisplayDevicesW(const u16 *, u32, void *, u32);
API int __stdcall GetUserProfileDirectoryW(HANDLE, u16 *, u32 *);
API long __stdcall SHParseDisplayName(const u16 *, void *, void **, u32, u32 *);
API int __stdcall SHGetPathFromIDListW(const void *, u16 *);
API void __stdcall CoTaskMemFree(void *);
API HANDLE __stdcall SetupDiGetClassDevsExW(const Guid *, const u16 *, HANDLE, u32, HANDLE, const u16 *, void *);
API u32 __stdcall GetSecurityInfo(HANDLE, int, u32, void **, void **, void **, void **, void **);
API u32 __stdcall SetEntriesInAclW(u32, void *, void *, void **);
API u32 __stdcall SetSecurityInfo(HANDLE, int, u32, void *, void *, void *, void *);
API int __stdcall ExtEscape(HANDLE, int, int, const char *, int, char *);
API void __stdcall AVIFileInit();
API long __stdcall AVIFileOpenW(void **, const u16 *, u32, void *);
API void __stdcall AVIFileExit();
API u32 __stdcall GetLastError();

static int locales;
static bool american;
static int __stdcall locale(const u16 *name) { return american |= name[0] == '0' && name[1] == '4' && name[2] == '0' && name[3] == '9' && !name[4], ++locales < 3; }

static void devices()
{
    Guid hid = {};
    HidD_GetHidGuid(&hid);
    say("the kind of HID", hid.a == 0x4d1e55b2 && hid.b == 0xf16f && hid.d[7] == 0x30);
    HANDLE list = SetupDiGetClassDevsA(&hid, nullptr, nullptr, 18);
    char room[28] = {28};
    say("an empty list of devices", list != (HANDLE)-1 && !SetupDiEnumDeviceInterfaces(list, nullptr, &hid, 0, room) && GetLastError() == 259 && SetupDiDestroyDeviceInfoList(list));
    say("no device to speak to", !HidD_GetAttributes((HANDLE)-1, room) && !HidD_SetFeature((HANDLE)-1, room, 8) && GetLastError() == 6);
    say("no disk behind a letter", !QueryDosDeviceA("Q:", room, sizeof room) && GetLastError() == 2 && !RegisterEventSourceA(nullptr, "test"));
}

static void threads()
{
    int off = 7;
    u32 flags = 7;
    say("a thread's boost", SetThreadPriorityBoost(GetCurrentThread(), 1) && GetThreadPriorityBoost(GetCurrentThread(), &off) && !off);
    HANDLE one = CreateEventA(nullptr, 0, 0, nullptr), two = CreateEventA(nullptr, 0, 1, nullptr);
    say("set one, wait for another", SignalObjectAndWait(one, two, 0, 0) == 0 && WaitForSingleObject(one, 0) == 0 && WaitForSingleObject(two, 0) == 258);
    say("and the time runs out", SignalObjectAndWait(one, two, 5, 0) == 258 && SignalObjectAndWait(nullptr, two, 0, 0) == ~0u);
    say("a handle's flags", SetHandleInformation(GetCurrentThread(), 1, 0) && GetHandleInformation(GetCurrentThread(), &flags) && !flags);
}

static void registry()
{
    HANDLE key = nullptr;
    char text[8] = "before";
    u16 wide[8] = {};
    int size = sizeof text;
    RegDeleteKeyA((HANDLE)0x80000001, "Software\\devices test\\one"); // of a run that did not reach its end
    RegCreateKeyExA((HANDLE)0x80000001, "Software\\devices test\\one", 0, nullptr, 0, 0xf003f, nullptr, &key, nullptr);
    say("a key without a text", !RegQueryValueA(key, nullptr, text, &size) && size == 1 && !text[0]);
    RegSetValueExA(key, nullptr, 0, 1, "four", 5);
    size = sizeof text;
    say("a key's own text", !RegQueryValueA((HANDLE)0x80000001, "Software\\devices test\\one", text, &size) && size == 5 && text[0] == 'f' && text[3] == 'r' && !text[4]);
    size = 0;
    say("how long it is", !RegQueryValueA(key, "", nullptr, &size) && size == 5);
    size = 2;
    say("too little room", RegQueryValueA(key, nullptr, text, &size) == 234);
    size = sizeof wide;
    say("the wide one", !RegQueryValueW(key, nullptr, wide, &size) && size == 10 && wide[0] == 'f' && !wide[4]);
    say("no such key", RegQueryValueA(key, "none", text, &size) == 2);
    RegCloseKey(key);
    RegDeleteKeyA((HANDLE)0x80000001, "Software\\devices test\\one");
}

// Microsoft's C library keeps the folder of each drive so, and says that a folder did not change when it cannot.
static void drives()
{
    char text[8] = {};
    say("the folder on a drive", SetEnvironmentVariableA("=q:", "Q:\\one") && GetEnvironmentVariableA("=Q:", text, sizeof text) == 6 && text[0] == 'Q' && text[5] == 'e');
    say("it is forgotten", SetEnvironmentVariableA("=Q:", nullptr) && !GetEnvironmentVariableA("=Q:", text, sizeof text) && GetLastError() == 203);
    say("no other name has a sign in it", !SetEnvironmentVariableA("a=b", "c") && GetLastError() == 87);
}

// What a program of 2016 imports beside the older calls. Each leaves the stack as it was: the next one would fail otherwise.
static const u16 *wide(const wchar_t *text) { return reinterpret_cast<const u16 *>(text); }
static void newer()
{
    static u16 text[260], kind[260], again[260];
    HANDLE four = CreateSemaphoreExW(nullptr, 1, 2, nullptr, 0, 0x1f0003);
    int before = -1;
    say("a semaphore with rights", four && WaitForSingleObject(four, 0) == 0 && WaitForSingleObject(four, 0) == 258 && ReleaseSemaphore(four, 2, &before) && !before);
    say("the user's language by name", GetUserDefaultLocaleName(text, 85) == 6 && text[0] == 'e' && text[4] == 'S' && !text[5] && !GetUserDefaultLocaleName(text, 5) && GetLastError() == 122);
    say("no volume has a name", FindFirstVolumeW(text, 260) == (HANDLE)-1 && GetLastError() == 18 && !FindVolumeClose((HANDLE)-1));
    u32 serial = 0, longest = 0, flags = 0;
    say("what a disk is", GetVolumeInformationW(wide(L"C:\\"), text, 260, &serial, &longest, &flags, kind, 260) && longest == 255 && kind[0]);
    say("a name that does not fit", !GetVolumeInformationW(wide(L"C:\\"), nullptr, 0, nullptr, nullptr, nullptr, kind, 1) && GetLastError() == 234);

    static u32 card[210] = {840};
    const u16 *name = (const u16 *)((const char *)card + 4);
    say("the screen", EnumDisplayDevicesW(nullptr, 0, card, 0) && name[0] == '\\' && name[4] == 'D' && ((u16 *)card)[34] && (card[81] & 5) == 5 && !EnumDisplayDevicesW(nullptr, 1, card, 0));

    u32 room = 0;
    say("how long the user's folder is", !GetUserProfileDirectoryW(nullptr, nullptr, &room) && GetLastError() == 122 && room > 3);
    const u32 whole = room;
    say("the user's folder", GetUserProfileDirectoryW(nullptr, text, &room) && room == whole && text[1] == ':' && text[room - 2] && !text[room - 1]);
    void *list = nullptr;
    say("the same as the shell's list", !SHParseDisplayName(text, nullptr, &list, 0x60000000, &flags) && list && flags == 0x60000000 && SHGetPathFromIDListW(list, again));
    u32 at = 0;
    while (text[at] && text[at] == again[at]) ++at;
    say("and back", at == whole - 1 && !again[at]);
    CoTaskMemFree(list);
    say("a place that is not there", SHParseDisplayName(wide(L"Q:\\none"), nullptr, &list, 0, nullptr) == (long)0x80070002 && !list);

    HANDLE none = SetupDiGetClassDevsExW(nullptr, nullptr, nullptr, 6, nullptr, nullptr, nullptr);
    say("an empty list, asked the newer way", none != (HANDLE)-1 && SetupDiDestroyDeviceInfoList(none));
    void *rights = text, *all = text;
    say("no rights of a file", GetSecurityInfo(four, 1, 4, nullptr, nullptr, &rights, nullptr, &all) == 50 && !rights && !all);
    rights = text;
    say("no list of rights", SetEntriesInAclW(0, nullptr, nullptr, &rights) == 50 && !rights && SetSecurityInfo(four, 1, 4, nullptr, nullptr, nullptr, nullptr) == 50);
    say("the screen has no escapes", !ExtEscape(nullptr, 8, 0, nullptr, 0, nullptr));
    void *film = text;
    AVIFileInit();
    say("no film is written", AVIFileOpenW(&film, wide(L"film.avi"), 0x1001, nullptr) < 0 && !film);
    AVIFileExit();
}

extern "C" void start()
{
    say("no page of letters is named", __lc_codepage == 0 && !__lc_handle[0] && !__lc_handle[5]);
    devices(), threads(), registry(), drives(), newer();
    say("locales with wide names", EnumSystemLocalesW(locale, 1) && locales == 3 && american);
    ExitProcess(failures);
}
