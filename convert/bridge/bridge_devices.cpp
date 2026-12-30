// The PC's list of devices (SetupAPI), devices spoken to directly (HID), the log of events, stores of certificates, and small answers about
// threads, handles and disks.
// No device is in the list: controllers come through DirectInput, XInput and raw input. A program that looks for one of its own finds none.
#include "bridge_absent.h"
#include "bridge_windows.h"

namespace {

const char *const DEVICES = "no devices are listed", *const EVENTS = "there is no log of events", *const STORES = "there are no certificates",
    *const SYMBOLS = "there are no debug symbols", *const STATION = "there is one desktop, without a name";
enum : uint32_t { LIST = 0x5e70, HIDP_STATUS_INVALID_PREPARSED_DATA = 0xc0110001, CRYPT_E_NOT_FOUND_ = 0x80092004 };

template <uint32_t Result, size_t Arguments> void answer(Cpu *c) { finish(c, Result, Arguments); }

void bridge_HidD_GetHidGuid(Cpu *c)
{
    static const GUID hid = {0x4d1e55b2, 0xf16f, 0x11cf, {0x88, 0xcb, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30}};
    if (argument(c, 0)) std::memcpy(&M8(argument(c, 0)), &hid, sizeof hid);
    finish(c, 0, 1);
}
void not_set(Cpu *c) // whether a thread's or program's priority stays as it is, or what a handle has: nothing is set
{
    if (!argument(c, 1)) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 2);
    M32(argument(c, 1)) = 0;
    finish(c, 1, 2);
}
template <class Text, auto Open, auto Read> void value_of(Cpu *c) // RegQueryValue: the text of the key itself; a key without one has an empty text
{
    const uint32_t place = argument(c, 2), size = argument(c, 3);
    HKEY key = static_cast<HKEY>(object_of(argument(c, 0))), opened = nullptr;
    const Text *below = pointer<const Text>(argument(c, 1));
    if (place && !size) return finish(c, ERROR_INVALID_PARAMETER, 4);
    if (below && *below) if (LONG error = Open(key, below, 0, KEY_READ, &opened)) return finish(c, static_cast<uint32_t>(error), 4);
    DWORD type = REG_SZ, bytes = size ? M32(size) : 0;
    LONG error = Read(opened ? opened : key, nullptr, nullptr, &type, pointer<BYTE>(place), &bytes);
    if (error == ERROR_FILE_NOT_FOUND) {
        const bool room = !place || M32(size) >= sizeof(Text);
        if (place && room) std::memset(&M8(place), 0, sizeof(Text));
        bytes = sizeof(Text), error = room ? 0 : ERROR_MORE_DATA;
    } else if (!error && type != REG_SZ && type != REG_EXPAND_SZ) error = ERROR_INVALID_DATA;
    if (opened) RegCloseKey(opened);
    if (size) M32(size) = bytes;
    finish(c, static_cast<uint32_t>(error), 4);
}

} // namespace

BRIDGE_TABLE(guest_bridge_devices) {
    {"SetupDiGetClassDevsA", answer<LIST, 4>}, {"SetupDiGetClassDevsW", answer<LIST, 4>}, {"SetupDiDestroyDeviceInfoList", answer<1, 1>},
    ABSENT(SetupDiEnumDeviceInfo, 3, 0, ERROR_NO_MORE_ITEMS, DEVICES), ABSENT(SetupDiEnumDeviceInterfaces, 5, 0, ERROR_NO_MORE_ITEMS, DEVICES),
    ABSENT(SetupDiGetDeviceInstanceIdA, 5, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(SetupDiGetDeviceInstanceIdW, 5, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(SetupDiGetDeviceInterfaceAlias, 4, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(SetupDiGetDeviceInterfaceDetailA, 6, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(SetupDiGetDeviceInterfaceDetailW, 6, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(SetupDiGetDeviceRegistryPropertyA, 7, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(SetupDiGetDeviceRegistryPropertyW, 7, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(SetupDiOpenDeviceInterfaceRegKey, 4, -1, ERROR_INVALID_HANDLE, DEVICES), ABSENT(SetupDiOpenDevRegKey, 6, -1, ERROR_INVALID_HANDLE, DEVICES),
    OWN(HidD_GetHidGuid), ABSENT(HidD_GetAttributes, 2, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_GetPreparsedData, 2, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_FreePreparsedData, 1, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(HidD_GetFeature, 3, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_SetFeature, 3, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_GetInputReport, 3, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(HidD_SetOutputReport, 3, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_FlushQueue, 1, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_SetNumInputBuffers, 2, 0, ERROR_INVALID_HANDLE, DEVICES),
    ABSENT(HidD_GetProductString, 3, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_GetManufacturerString, 3, 0, ERROR_INVALID_HANDLE, DEVICES), ABSENT(HidD_GetSerialNumberString, 3, 0, ERROR_INVALID_HANDLE, DEVICES),
    {"HidP_GetCaps", answer<HIDP_STATUS_INVALID_PREPARSED_DATA, 2>},
    // The log of events
    ABSENT(RegisterEventSourceA, 2, 0, ERROR_CALL_NOT_IMPLEMENTED, EVENTS), ABSENT(RegisterEventSourceW, 2, 0, ERROR_CALL_NOT_IMPLEMENTED, EVENTS),
    ABSENT(ReportEventA, 9, 0, ERROR_INVALID_HANDLE, EVENTS), ABSENT(ReportEventW, 9, 0, ERROR_INVALID_HANDLE, EVENTS), ABSENT(DeregisterEventSource, 1, 0, ERROR_INVALID_HANDLE, EVENTS),
    // Certificates: no store opens
    ABSENT(CertOpenSystemStoreA, 2, 0, ERROR_FILE_NOT_FOUND, STORES), ABSENT(CertOpenSystemStoreW, 2, 0, ERROR_FILE_NOT_FOUND, STORES), ABSENT(CertOpenStore, 5, 0, ERROR_FILE_NOT_FOUND, STORES),
    ABSENT(CertCloseStore, 2, 0, ERROR_INVALID_HANDLE, STORES), ABSENT(CertEnumCertificatesInStore, 2, 0, CRYPT_E_NOT_FOUND_, STORES), {"CertFreeCertificateContext", answer<1, 1>},
    // The desktop, disks behind their letters, and debug symbols
    ABSENT(GetProcessWindowStation, 0, 0, ERROR_CALL_NOT_IMPLEMENTED, STATION), ABSENT(GetUserObjectInformationA, 5, 0, ERROR_INVALID_HANDLE, STATION),
    ABSENT(GetUserObjectInformationW, 5, 0, ERROR_INVALID_HANDLE, STATION), ABSENT(QueryDosDeviceA, 3, 0, ERROR_FILE_NOT_FOUND, DEVICES), ABSENT(QueryDosDeviceW, 3, 0, ERROR_FILE_NOT_FOUND, DEVICES),
    ABSENT(SymFromAddr, 5, 0, ERROR_NOT_SUPPORTED, SYMBOLS), ABSENT(UnDecorateSymbolName, 4, 0, ERROR_NOT_SUPPORTED, SYMBOLS),
    // Threads and handles: macOS decides itself how a waiting thread gets ahead
    {"SetThreadPriorityBoost", answer<1, 2>}, {"SetProcessPriorityBoost", answer<1, 2>}, {"GetThreadPriorityBoost", not_set}, {"GetProcessPriorityBoost", not_set},
    {"SetHandleInformation", answer<1, 3>}, {"GetHandleInformation", not_set},
    {"RegQueryValueA", value_of<char, RegOpenKeyExA, RegQueryValueExA>}, {"RegQueryValueW", value_of<WCHAR, RegOpenKeyExW, RegQueryValueExW>},
    {nullptr, nullptr},
};
