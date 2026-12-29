// Parts of Windows that are not here, and that programs do without: OpenGL, web requests, devices by their place in the machine,
// pipes to other programs, instruments that play into the computer, icons beside the clock. Each call fails as Windows documents it.
#include "bridge64.h"

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
template <DWORD Error, class... A> static BOOL refused(A...) { return fails(Error); }              // FALSE, 0 or a null handle
template <DWORD Error, class... A> static uint64_t no_pointer(A...) { return SetLastError(Error), 0; }
template <DWORD Error, class... A> static uint64_t no_handle(A...) { return SetLastError(Error), ~0ull; } // INVALID_HANDLE_VALUE
template <DWORD Answer, class... A> static DWORD answers(A...) { return Answer; }

using U = uint64_t;
#define ABSENT64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
enum : DWORD {
    NO_FORMAT = 2000,        // ERROR_INVALID_PIXEL_FORMAT
    NO_CONNECTION = 12029,   // ERROR_WINHTTP_CANNOT_CONNECT
    NO_ADDRESS = 12005,      // ERROR_WINHTTP_INVALID_URL
    NO_MORE = 259,           // ERROR_NO_MORE_ITEMS
    NO_PRIVILEGE = 1314,     // ERROR_PRIVILEGE_NOT_HELD
    NO_RESOURCE_TYPE = 1813, // ERROR_RESOURCE_TYPE_NOT_FOUND
    BAD_HANDLE = 6, NO_FILE = 2, NO_MORE_FILES = 18, NOT_SUPPORTED = 50,
};

// The set of devices exists, and is empty.
static uint64_t no_devices(U, U, U, U) { return 0x5e70; }

BRIDGE_TABLE64(guest_absent64) {
    ABSENT64("ChoosePixelFormat", refused<NO_FORMAT, U, U>), ABSENT64("SetPixelFormat", refused<NO_FORMAT, U, U, U>), ABSENT64("GetPixelFormat", refused<NO_FORMAT, U>),
    ABSENT64("DescribePixelFormat", refused<NO_FORMAT, U, U, U, U>), ABSENT64("SwapBuffers", refused<NO_FORMAT, U>),
    ABSENT64("wglCreateContext", no_pointer<NO_FORMAT, U>), ABSENT64("wglDeleteContext", refused<BAD_HANDLE, U>), ABSENT64("wglMakeCurrent", refused<BAD_HANDLE, U, U>),
    ABSENT64("wglShareLists", refused<BAD_HANDLE, U, U>), ABSENT64("wglGetProcAddress", no_pointer<NO_FILE, U>), ABSENT64("wglGetCurrentContext", no_pointer<0>),
    ABSENT64("wglGetCurrentDC", no_pointer<0>),

    ABSENT64("WinHttpOpen", no_pointer<NO_CONNECTION, U, U, U, U, U>), ABSENT64("WinHttpConnect", no_pointer<NO_CONNECTION, U, U, U, U>),
    ABSENT64("WinHttpOpenRequest", no_pointer<NO_CONNECTION, U, U, U, U, U, U, U>), ABSENT64("WinHttpCrackUrl", refused<NO_ADDRESS, U, U, U, U>),
    ABSENT64("WinHttpCloseHandle", refused<BAD_HANDLE, U>), ABSENT64("WinHttpQueryDataAvailable", refused<BAD_HANDLE, U, U>),
    ABSENT64("WinHttpQueryHeaders", refused<BAD_HANDLE, U, U, U, U, U, U>), ABSENT64("WinHttpReadData", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("WinHttpReceiveResponse", refused<BAD_HANDLE, U, U>), ABSENT64("WinHttpSendRequest", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("WinHttpSetStatusCallback", no_handle<BAD_HANDLE, U, U, U, U>), ABSENT64("WinHttpSetTimeouts", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("WinHttpSetOption", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("WinHttpAddRequestHeaders", refused<BAD_HANDLE, U, U, U, U>),

    ABSENT64("SetupDiGetClassDevsA", no_devices), ABSENT64("SetupDiGetClassDevsW", no_devices), ABSENT64("SetupDiDestroyDeviceInfoList", answers<TRUE, U>),
    ABSENT64("SetupDiEnumDeviceInfo", refused<NO_MORE, U, U, U>), ABSENT64("SetupDiEnumDeviceInterfaces", refused<NO_MORE, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInstanceIdA", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("SetupDiGetDeviceInstanceIdW", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInterfaceAlias", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("SetupDiGetDeviceInterfaceDetailA", refused<BAD_HANDLE, U, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceInterfaceDetailW", refused<BAD_HANDLE, U, U, U, U, U, U>), ABSENT64("SetupDiGetDeviceRegistryPropertyA", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("SetupDiGetDeviceRegistryPropertyW", refused<BAD_HANDLE, U, U, U, U, U, U, U>), ABSENT64("SetupDiOpenDeviceInterfaceRegKey", no_handle<BAD_HANDLE, U, U, U, U>),
    ABSENT64("CM_Get_Device_IDA", answers<13 /* CR_NO_SUCH_DEVNODE */, U, U, U, U>), ABSENT64("CM_Get_Parent", answers<13, U, U, U>), ABSENT64("CM_Locate_DevNodeA", answers<13, U, U, U>),

    ABSENT64("SetNamedPipeHandleState", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("TransactNamedPipe", refused<BAD_HANDLE, U, U, U, U, U, U, U>),
    ABSENT64("WaitNamedPipeW", refused<NO_FILE, U, U>), ABSENT64("PeekNamedPipe", refused<BAD_HANDLE, U, U, U, U, U, U>),
    ABSENT64("SetConsoleTitleW", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleTitleA", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleOutputCP", refused<BAD_HANDLE, U>),
    ABSENT64("SetConsoleCP", refused<BAD_HANDLE, U>), ABSENT64("SetConsoleScreenBufferSize", refused<BAD_HANDLE, U, U>), ABSENT64("PeekConsoleInputW", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("ReadConsoleInputW", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("GetNumberOfConsoleInputEvents", refused<BAD_HANDLE, U, U>),
    ABSENT64("SetConsoleCursorPosition", refused<BAD_HANDLE, U, U>), ABSENT64("SetConsoleCursorInfo", refused<BAD_HANDLE, U, U>), ABSENT64("GetConsoleCursorInfo", refused<BAD_HANDLE, U, U>),
    ABSENT64("FillConsoleOutputCharacterW", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("FillConsoleOutputAttribute", refused<BAD_HANDLE, U, U, U, U, U>),
    ABSENT64("GetThreadContext", refused<NOT_SUPPORTED, U, U>), ABSENT64("SetThreadContext", refused<NOT_SUPPORTED, U, U>),
    ABSENT64("CreateToolhelp32Snapshot", no_handle<NOT_SUPPORTED, U, U>), ABSENT64("Module32FirstW", refused<NO_MORE_FILES, U, U>), ABSENT64("Module32NextW", refused<NO_MORE_FILES, U, U>),
    ABSENT64("FindFirstVolumeW", no_handle<NO_MORE_FILES, U, U>), ABSENT64("FindNextVolumeW", refused<NO_MORE_FILES, U, U, U>), ABSENT64("FindVolumeClose", refused<BAD_HANDLE, U>),
    ABSENT64("SetSystemTime", refused<NO_PRIVILEGE, U>), ABSENT64("EnumResourceLanguagesA", refused<NO_RESOURCE_TYPE, U, U, U, U, U>),
    ABSENT64("EnumResourceNamesW", refused<NO_RESOURCE_TYPE, U, U, U, U>),

    ABSENT64("GetDeviceGammaRamp", refused<NOT_SUPPORTED, U, U>), ABSENT64("SetDeviceGammaRamp", refused<NOT_SUPPORTED, U, U>), ABSENT64("GetICMProfileW", refused<NOT_SUPPORTED, U, U, U>),
    ABSENT64("Shell_NotifyIconW", refused<NOT_SUPPORTED, U, U>), ABSENT64("Shell_NotifyIconA", refused<NOT_SUPPORTED, U, U>), ABSENT64("SHBrowseForFolderW", no_pointer<0, U>),
    ABSENT64("SetLayeredWindowAttributes", refused<NOT_SUPPORTED, U, U, U, U>), ABSENT64("SetWindowRgn", refused<NOT_SUPPORTED, U, U, U>), ABSENT64("SetParent", no_pointer<NOT_SUPPORTED, U, U>),
    ABSENT64("CreatePopupMenu", no_pointer<NOT_SUPPORTED>), ABSENT64("InsertMenuW", refused<BAD_HANDLE, U, U, U, U, U>), ABSENT64("SetMenuItemInfoW", refused<BAD_HANDLE, U, U, U, U>),
    ABSENT64("GetMenuItemInfoW", refused<BAD_HANDLE, U, U, U, U>), ABSENT64("EnumClipboardFormats", refused<0, U>), ABSENT64("GetClipboardFormatNameA", refused<BAD_HANDLE, U, U, U>),
    ABSENT64("GetClipboardSequenceNumber", answers<0>),
    ABSENT64("CoMarshalInterThreadInterfaceInStream", answers<0x80004001u /* E_NOTIMPL */, U, U, U>), ABSENT64("CoGetInterfaceAndReleaseStream", answers<0x80004001u, U, U, U>),
    ABSENT64("RegisterDragDrop", answers<0, U, U>), ABSENT64("RevokeDragDrop", answers<0, U>), // nothing is ever dropped

    ABSENT64("midiInGetNumDevs", answers<0>), ABSENT64("midiInGetDevCapsW", answers<MMSYSERR_BADDEVICEID, U, U, U>), ABSENT64("midiInGetDevCapsA", answers<MMSYSERR_BADDEVICEID, U, U, U>),
    ABSENT64("midiInOpen", answers<MMSYSERR_BADDEVICEID, U, U, U, U, U>), ABSENT64("midiInClose", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInStart", answers<MMSYSERR_INVALHANDLE, U>),
    ABSENT64("midiInStop", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInReset", answers<MMSYSERR_INVALHANDLE, U>), ABSENT64("midiInAddBuffer", answers<MMSYSERR_INVALHANDLE, U, U, U>),
    ABSENT64("midiInPrepareHeader", answers<MMSYSERR_INVALHANDLE, U, U, U>), ABSENT64("midiInUnprepareHeader", answers<MMSYSERR_INVALHANDLE, U, U, U>),
    {nullptr, nullptr, nullptr},
};
