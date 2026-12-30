// Parts of Windows that are not here, and that programs do without: web requests, devices by their place in the machine,
// pipes to other programs, instruments that play into the computer, icons beside the clock, certificates, reports of crashes. Each call fails as Windows documents it.
#include "bridge64.h"

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
template <DWORD Error, class... A> static BOOL refused(A...) { return fails(Error); }              // FALSE, 0 or a null handle
template <DWORD Error, class... A> static uint64_t no_pointer(A...) { return SetLastError(Error), 0; }
template <DWORD Error, class... A> static uint64_t no_handle(A...) { return SetLastError(Error), ~0ull; } // INVALID_HANDLE_VALUE
template <DWORD Error, class... A> static int fails_with(A...) { return SetLastError(Error), -1; }          // SOCKET_ERROR
template <DWORD Answer, class... A> static DWORD answers(A...) { return Answer; }

using U = uint64_t;
#define ABSENT64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
enum : DWORD {
    NO_CONNECTION = 12029,   // ERROR_WINHTTP_CANNOT_CONNECT
    NO_ADDRESS = 12005,      // ERROR_WINHTTP_INVALID_URL
    NO_MORE = 259,           // ERROR_NO_MORE_ITEMS
    NO_PRIVILEGE = 1314,     // ERROR_PRIVILEGE_NOT_HELD
    NO_RESOURCE_TYPE = 1813, // ERROR_RESOURCE_TYPE_NOT_FOUND
    BAD_HANDLE = 6, NO_FILE = 2, NO_MORE_FILES = 18, NOT_SUPPORTED = 50,
    NOT_FOR_SOCKETS = 10045, // WSAEOPNOTSUPP
    NO_NAME = 9003,          // DNS_ERROR_RCODE_NAME_ERROR
    NO_CERTIFICATE = 0x80092004, NO_KEY_KIND = 0x80090008, NO_TRUST = 0x800b0001, // CRYPT_E_NOT_FOUND, NTE_BAD_ALGID, TRUST_E_PROVIDER_UNKNOWN
};

// The set of devices exists, and is empty.
static uint64_t no_devices(U, U, U, U) { return 0x5e70; }

// Readers of the screen: none listens, so a program that tells them things is heard by nobody.
static DWORD no_object(U, void **out)
{
    if (out) *out = nullptr;
    return 0x80004005; // E_FAIL
}
static DWORD no_value(void **out) { return no_object(0, out); }

// Counters of the system's work: they can be asked for, and there are none, as on a Windows where they are switched off.
static DWORD no_counters(U, U, void **query)
{
    if (!query) return 0xc0000bbd; // PDH_INVALID_ARGUMENT
    *query = reinterpret_cast<void *>(0x9d40);
    return 0;
}
static DWORD no_counter(U, U, U, void **counter)
{
    if (counter) *counter = nullptr;
    return 0xc0000bb8; // PDH_CSTATUS_NO_OBJECT
}

static DWORD no_class(U, U, U, U, void **out)
{
    if (out) *out = nullptr;
    return 0x80040154; // REGDB_E_CLASSNOTREG
}

BRIDGE_TABLE64(guest_absent64) {
    ABSENT64("WinHttpOpen", no_pointer<NO_CONNECTION, U, U, U, U, U>), ABSENT64("WinHttpConnect", no_pointer<NO_CONNECTION, U, U, U, U>),
    ABSENT64("WinHttpOpenRequest", no_pointer<NO_CONNECTION, U, U, U, U, U, U, U>), ABSENT64("WinHttpCrackUrl", refused<NO_ADDRESS, U, U, U, U>),
    ABSENT64("WinHttpCloseHandle", refused<BAD_HANDLE, U>), ABSENT64("WinHttpQueryDataAvailable", refused<BAD_HANDLE, U, U>),
    ABSENT64("WinHttpQueryHeaders", refused<BAD_HANDLE, U, U, U, U, U, U>), ABSENT64("WinHttpReadData", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("WinHttpReceiveResponse", refused<BAD_HANDLE, U, U>), ABSENT64("WinHttpSendRequest", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("WinHttpSetStatusCallback", no_handle<BAD_HANDLE, U, U, U, U>), ABSENT64("WinHttpSetTimeouts", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("WinHttpSetOption", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("WinHttpAddRequestHeaders", refused<BAD_HANDLE, U, U, U, U>),

    ABSENT64("UiaLookupId", answers<0, U, U>), ABSENT64("UiaClientsAreListening", answers<FALSE>), ABSENT64("UiaReturnRawElementProvider", no_pointer<0, U, U, U, U>),
    ABSENT64("UiaHostProviderFromHwnd", no_object), ABSENT64("UiaGetReservedNotSupportedValue", no_value), ABSENT64("UiaGetReservedMixedAttributeValue", no_value),
    ABSENT64("UiaRaiseAutomationEvent", answers<0, U, U>), ABSENT64("UiaRaiseAutomationPropertyChangedEvent", answers<0, U, U, U, U>), ABSENT64("UiaRaiseNotificationEvent", answers<0, U, U, U, U, U>),
    ABSENT64("UiaRaiseStructureChangedEvent", answers<0, U, U, U, U>), ABSENT64("UiaDisconnectProvider", answers<0, U>), ABSENT64("UiaDisconnectAllProviders", answers<0>),

    ABSENT64("PdhOpenQueryA", no_counters), ABSENT64("PdhOpenQueryW", no_counters), ABSENT64("PdhCloseQuery", answers<0, U>), ABSENT64("PdhRemoveCounter", answers<0xc0000bbc /* PDH_INVALID_HANDLE */, U>),
    ABSENT64("PdhAddCounterA", no_counter), ABSENT64("PdhAddCounterW", no_counter), ABSENT64("PdhAddEnglishCounterA", no_counter), ABSENT64("PdhAddEnglishCounterW", no_counter),
    ABSENT64("PdhCollectQueryData", answers<0x800007d5 /* PDH_NO_DATA */, U>), ABSENT64("PdhGetFormattedCounterValue", answers<0xc0000bbc, U, U, U, U>),

    ABSENT64("SetupDiGetClassDevsA", no_devices), ABSENT64("SetupDiGetClassDevsW", no_devices), ABSENT64("SetupDiDestroyDeviceInfoList", answers<TRUE, U>),
    ABSENT64("SetupDiEnumDeviceInfo", refused<NO_MORE, U, U, U>), ABSENT64("SetupDiEnumDeviceInterfaces", refused<NO_MORE, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInstanceIdA", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("SetupDiGetDeviceInstanceIdW", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInterfaceAlias", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("SetupDiGetDeviceInterfaceDetailA", refused<BAD_HANDLE, U, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInterfaceDetailW", refused<BAD_HANDLE, U, U, U, U, U, U>), ABSENT64("SetupDiGetDeviceRegistryPropertyA", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceRegistryPropertyW", refused<BAD_HANDLE, U, U, U, U, U, U, U>), ABSENT64("SetupDiOpenDeviceInterfaceRegKey", no_handle<BAD_HANDLE, U, U, U, U>),
    ABSENT64("CM_Get_Device_IDA", answers<13 /* CR_NO_SUCH_DEVNODE */, U, U, U, U>), ABSENT64("CM_Get_Parent", answers<13, U, U, U>), ABSENT64("CM_Locate_DevNodeA", answers<13, U, U, U>),

    ABSENT64("SetNamedPipeHandleState", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("TransactNamedPipe", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("WaitNamedPipeW", refused<NO_FILE, U, U>), ABSENT64("CreateNamedPipeW", no_handle<NOT_SUPPORTED, U, U, U, U, U, U, U, U>),
    ABSENT64("SetConsoleTitleW", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleTitleA", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleOutputCP", refused<BAD_HANDLE, U>),
    ABSENT64("SetConsoleCP", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleScreenBufferSize", refused<BAD_HANDLE, U, U>), ABSENT64("PeekConsoleInputW", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("ReadConsoleInputW", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("GetNumberOfConsoleInputEvents", refused<BAD_HANDLE, U, U>), ABSENT64("FlushConsoleInputBuffer", refused<BAD_HANDLE, U>),
    ABSENT64("SetConsoleCursorPosition", refused<BAD_HANDLE, U, U>), ABSENT64("SetConsoleCursorInfo", refused<BAD_HANDLE, U, U>), ABSENT64("GetConsoleCursorInfo", refused<BAD_HANDLE, U, U>),
    ABSENT64("FillConsoleOutputCharacterW", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("FillConsoleOutputAttribute", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("GetThreadContext", refused<NOT_SUPPORTED, U, U>), ABSENT64("SetThreadContext", refused<NOT_SUPPORTED, U, U>),
    ABSENT64("CreateToolhelp32Snapshot", no_handle<NOT_SUPPORTED, U, U>), ABSENT64("Module32FirstW", refused<NO_MORE_FILES, U, U>), ABSENT64("Module32NextW", refused<NO_MORE_FILES, U, U>),
    ABSENT64("Process32First", refused<NO_MORE_FILES, U, U>), ABSENT64("Process32Next", refused<NO_MORE_FILES, U, U>), ABSENT64("Process32FirstW", refused<NO_MORE_FILES, U, U>),
    ABSENT64("Process32NextW", refused<NO_MORE_FILES, U, U>), ABSENT64("Thread32First", refused<NO_MORE_FILES, U, U>), ABSENT64("Thread32Next", refused<NO_MORE_FILES, U, U>),
    ABSENT64("FindFirstVolumeW", no_handle<NO_MORE_FILES, U, U>), ABSENT64("FindNextVolumeW", refused<NO_MORE_FILES, U, U, U>), ABSENT64("FindVolumeClose", refused<BAD_HANDLE, U>),
    ABSENT64("SetSystemTime", refused<NO_PRIVILEGE, U>), ABSENT64("EnumResourceLanguagesA", refused<NO_RESOURCE_TYPE, U, U, U, U, U>),
    ABSENT64("EnumResourceNamesW", refused<NO_RESOURCE_TYPE, U, U, U, U>),

    // Consoles, and news of a folder.
    ABSENT64("GenerateConsoleCtrlEvent", refused<BAD_HANDLE, U, U>), ABSENT64("SetConsoleActiveScreenBuffer", refused<BAD_HANDLE, U>), ABSENT64("PeekConsoleInputA", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("ReadConsoleA", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("WriteConsoleInputA", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("CreateConsoleScreenBuffer", no_handle<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("GetConsoleProcessList", refused<BAD_HANDLE, U, U>),
    ABSENT64("ReadDirectoryChangesW", refused<1 /* ERROR_INVALID_FUNCTION: not on this kind of disk */, U, U, U, U, U, U, U, U>),
    ABSENT64("FindFirstChangeNotificationW", no_handle<NOT_SUPPORTED, U, U, U>), ABSENT64("FindFirstChangeNotificationA", no_handle<NOT_SUPPORTED, U, U, U>), ABSENT64("FindNextChangeNotification", refused<BAD_HANDLE, U>), ABSENT64("FindCloseChangeNotification", refused<BAD_HANDLE, U>),

    // Reports of crashes: nobody takes them, and code has no names.
    ABSENT64("WerRegisterRuntimeExceptionModule", answers<0x80004005u /* E_FAIL */, U, U>), ABSENT64("SymFromAddrW", refused<126 /* ERROR_MOD_NOT_FOUND */, U, U, U, U>),
    ABSENT64("SymSetOptions", answers<0, U>), ABSENT64("SymGetOptions", answers<0>), ABSENT64("ConvertStringSecurityDescriptorToSecurityDescriptorW", refused<NOT_SUPPORTED, U, U, U, U>),
    ABSENT64("BuildSecurityDescriptorW", answers<NOT_SUPPORTED, U, U, U, U, U, U, U, U, U>), ABSENT64("BuildExplicitAccessWithNameW", answers<0, U, U, U, U, U>),
    ABSENT64("GetSecurityInfo", answers<NOT_SUPPORTED, U, U, U, U, U, U, U, U>), // a new file gets the rights that every file gets

    // Certificates and signatures: the stores do not open, nothing is found, nothing is trusted.
    ABSENT64("CertOpenStore", no_pointer<NO_FILE, U, U, U, U, U>), ABSENT64("PFXImportCertStore", no_pointer<NOT_SUPPORTED, U, U, U>), ABSENT64("CertCloseStore", refused<BAD_HANDLE, U, U>),
    ABSENT64("CertEnumCertificatesInStore", no_pointer<NO_CERTIFICATE, U, U>), ABSENT64("CertFindCertificateInStore", no_pointer<NO_CERTIFICATE, U, U, U, U, U, U>),
    ABSENT64("CertAddCertificateContextToStore", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("CertCreateCertificateChainEngine", refused<NOT_SUPPORTED, U, U>), ABSENT64("CertFreeCertificateChainEngine", answers<0, U>),
    ABSENT64("CertGetCertificateChain", refused<NOT_SUPPORTED, U, U, U, U, U, U, U, U>), ABSENT64("CertFreeCertificateChain", answers<0, U>), ABSENT64("CertFreeCertificateContext", answers<TRUE, U>),
    ABSENT64("CertFreeCRLContext", answers<TRUE, U>), ABSENT64("CertFreeCTLContext", answers<TRUE, U>), ABSENT64("CertFindExtension", no_pointer<0, U, U, U>), ABSENT64("CertGetNameStringW", refused<0, U, U, U, U, U, U>),
    ABSENT64("CertGetNameStringA", refused<0, U, U, U, U, U, U>), ABSENT64("CryptQueryObject", refused<NO_CERTIFICATE, U, U, U, U, U, U, U, U, U, U, U>), ABSENT64("CryptDecodeObjectEx", refused<NOT_SUPPORTED, U, U, U, U, U, U, U, U>),
    ABSENT64("CryptStringToBinaryA", refused<NOT_SUPPORTED, U, U, U, U, U, U, U>), ABSENT64("CryptStringToBinaryW", refused<NOT_SUPPORTED, U, U, U, U, U, U, U>),
    ABSENT64("CryptVerifyMessageSignature", refused<NO_CERTIFICATE, U, U, U, U, U, U, U>), ABSENT64("CryptImportKey", refused<NO_KEY_KIND, U, U, U, U, U, U>), ABSENT64("CryptEncrypt", refused<NO_KEY_KIND, U, U, U, U, U, U, U>),
    ABSENT64("CryptDestroyKey", refused<BAD_HANDLE, U>), ABSENT64("WinVerifyTrust", answers<NO_TRUST, U, U, U>), ABSENT64("ImageEnumerateCertificates", refused<NOT_SUPPORTED, U, U, U, U, U>),
    ABSENT64("ImageGetCertificateData", refused<NOT_SUPPORTED, U, U, U, U>), ABSENT64("ImageGetCertificateHeader", refused<NOT_SUPPORTED, U, U, U>),

    ABSENT64("CryptDecrypt", refused<NO_KEY_KIND, U, U, U, U, U, U>), ABSENT64("CryptDeriveKey", refused<NO_KEY_KIND, U, U, U, U, U>),
    ABSENT64("SymGetSymFromAddr64", refused<126, U, U, U, U>), ABSENT64("SymGetModuleInfo64", refused<126, U, U, U>),
    ABSENT64("DisableProcessWindowsGhosting", answers<0>), // Windows' own picture of a window whose program stands still
    ABSENT64("LockSetForegroundWindow", answers<TRUE, U>), ABSENT64("QueryDosDeviceA", refused<NO_FILE, U, U, U>), ABSENT64("QueryDosDeviceW", refused<NO_FILE, U, U, U>),

    // Serial ports: none opens, so no handle is one.
    ABSENT64("BuildCommDCBA", refused<BAD_HANDLE, U, U>), ABSENT64("BuildCommDCBW", refused<BAD_HANDLE, U, U>), ABSENT64("GetCommState", refused<BAD_HANDLE, U, U>),
    ABSENT64("SetCommState", refused<BAD_HANDLE, U, U>), ABSENT64("GetCommTimeouts", refused<BAD_HANDLE, U, U>), ABSENT64("SetCommTimeouts", refused<BAD_HANDLE, U, U>),
    ABSENT64("SetupComm", refused<BAD_HANDLE, U, U, U>), ABSENT64("ClearCommError", refused<BAD_HANDLE, U, U, U>), ABSENT64("PurgeComm", refused<BAD_HANDLE, U, U>),
    ABSENT64("SetCommMask", refused<BAD_HANDLE, U, U>), ABSENT64("GetCommMask", refused<BAD_HANDLE, U, U>), ABSENT64("WaitCommEvent", refused<BAD_HANDLE, U, U, U>),
    ABSENT64("EscapeCommFunction", refused<BAD_HANDLE, U, U>), ABSENT64("GetCommModemStatus", refused<BAD_HANDLE, U, U>),

    ABSENT64("SetDCBrushColor", answers<0xffffffffu /* CLR_INVALID */, U, U>), ABSENT64("SHOpenFolderAndSelectItems", answers<0x80004001u, U, U, U, U>),

    // How the network is laid out.
    ABSENT64("GetIpAddrTable", answers<NOT_SUPPORTED, U, U, U>), ABSENT64("GetIpForwardTable2", answers<NOT_SUPPORTED, U, U>), ABSENT64("GetBestInterfaceEx", answers<NOT_SUPPORTED, U, U>), ABSENT64("FreeMibTable", answers<0, U>),
    ABSENT64("DnsQuery_UTF8", answers<NO_NAME, U, U, U, U, U, U>), ABSENT64("DnsFree", answers<0, U, U>), ABSENT64("WinHttpSetCredentials", refused<BAD_HANDLE, U, U, U, U, U, U>),

    ABSENT64("GetICMProfileW", refused<NOT_SUPPORTED, U, U, U>),
    ABSENT64("Shell_NotifyIconW", refused<NOT_SUPPORTED, U, U>), ABSENT64("Shell_NotifyIconA", refused<NOT_SUPPORTED, U, U>),
    ABSENT64("SetLayeredWindowAttributes", refused<NOT_SUPPORTED, U, U, U, U>),
    ABSENT64("EnumClipboardFormats", refused<0, U>), ABSENT64("GetClipboardFormatNameA", refused<BAD_HANDLE, U, U, U>), ABSENT64("GetClipboardSequenceNumber", answers<0>),
    ABSENT64("CoGetClassObject", no_class), ABSENT64("OleSetContainedObject", answers<0x80004001u, U, U>), ABSENT64("EnableThemeDialogTexture", answers<0x80004001u, U, U>), // no themes
    ABSENT64("CoMarshalInterThreadInterfaceInStream", answers<0x80004001u /* E_NOTIMPL */, U, U, U>), ABSENT64("CoGetInterfaceAndReleaseStream", answers<0x80004001u, U, U, U>),
    ABSENT64("RegisterDragDrop", answers<0, U, U>), ABSENT64("RevokeDragDrop", answers<0, U>), // nothing is ever dropped

    ABSENT64("WSADuplicateSocketW", fails_with<NOT_FOR_SOCKETS, U, U, U>), ABSENT64("WSADuplicateSocketA", fails_with<NOT_FOR_SOCKETS, U, U, U>), // for another process
    ABSENT64("midiInGetNumDevs", answers<0>), ABSENT64("midiInGetDevCapsW", answers<MMSYSERR_BADDEVICEID, U, U, U>), ABSENT64("midiInGetDevCapsA", answers<MMSYSERR_BADDEVICEID, U, U, U>),
    ABSENT64("midiInOpen", answers<MMSYSERR_BADDEVICEID, U, U, U, U, U>), ABSENT64("midiInClose", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInStart", answers<MMSYSERR_INVALHANDLE, U>),
    ABSENT64("midiInStop", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInReset", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInAddBuffer", answers<MMSYSERR_INVALHANDLE, U, U, U>),
    ABSENT64("midiInPrepareHeader", answers<MMSYSERR_INVALHANDLE, U, U, U>), ABSENT64("midiInUnprepareHeader", answers<MMSYSERR_INVALHANDLE, U, U, U>),
    {nullptr, nullptr, nullptr},
};
