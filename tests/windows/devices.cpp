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

extern "C" void start()
{
    say("no page of letters is named", __lc_codepage == 0 && !__lc_handle[0] && !__lc_handle[5]);
    devices(), threads(), registry(), drives();
    say("locales with wide names", EnumSystemLocalesW(locale, 1) && locales == 3 && american);
    ExitProcess(failures);
}
