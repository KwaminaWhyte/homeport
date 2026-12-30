// What this PC does not have, in tables: see bridge_absent.h. What a program may ask about it is answered truthfully: there are none.
#include "bridge_absent.h"
#include "bridge_windows.h"

#include <mutex>
#include <set>

extern "C" void kit_trace(const char *kind, const char *format, ...);

void kit_absent(const char *name, const char *why)
{
    static std::mutex &lock = *new std::mutex; // never destroyed: threads may still ask while the program ends
    static auto &told = *new std::set<const char *>;
    std::lock_guard<std::mutex> hold(lock);
    if (told.insert(name).second) kit_trace("absent", "%s: %s", name, why);
}

namespace {

enum : uint32_t { DMLERR_DLL_NOT_INITIALIZED = 0x4003, DMLERR_SYS_ERROR = 0x400f, ERROR_NO_TOKEN = 1008 };

template <uint32_t Result, size_t Arguments> void answer(Cpu *c) { finish(c, Result, Arguments); }

const char *const METAFILE = "metafiles are not read or made", *const PRINTER = "there is no printer", *const DDE = "there are no other programs to talk to", *const CLIPBOARD = "the clipboard is not shared",
    *const CONSOLE = "there is no console", *const PORT = "there are no serial ports",
    *const SERVICES = "there are no services", *const TOKEN = "there are no access rights", *const NETWORK = "there is no network of PCs", *const OLE = "programs do not embed or drag each other's documents here";

void bridge_EnumPrinters(Cpu *c) // it works, and finds none
{
    if (argument(c, 5)) M32(argument(c, 5)) = 0;
    if (argument(c, 6)) M32(argument(c, 6)) = 0;
    finish(c, 1, 7);
}
void bridge_OpenPrinter(Cpu *c)
{
    kit_absent("OpenPrinter", PRINTER);
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    SetLastError(ERROR_INVALID_PRINTER_NAME);
    finish(c, 0, 3);
}
template <uint32_t Error, size_t Out, size_t Arguments> void no_object(Cpu *c) // an HRESULT, and no object at the place for one
{
    kit_absent("an OLE call", OLE);
    if (argument(c, Out)) M32(argument(c, Out)) = 0;
    finish(c, Error, Arguments);
}
void bridge_GetWorldTransform(Cpu *c) // pages are never turned or stretched
{
    const float same[6] = {1, 0, 0, 1, 0, 0};
    if (argument(c, 1)) std::memcpy(&M8(argument(c, 1)), same, sizeof same);
    finish(c, argument(c, 1) != 0, 2);
}
// A directory of people and PCs (LDAP). There is no server: nothing opens, and what needs an open one says that it is down.
enum : uint32_t { LDAP_SERVER_DOWN = 0x51, LDAP_PARAM_ERROR = 0x59 };
template <uint32_t Result> void directory(Cpu *c) { c->eax = Result, c->esp += 4; } // cdecl: the program removes the arguments
void open_directory(Cpu *c)
{
    kit_absent("ldap_init", "there is no directory server");
    SetLastError(LDAP_SERVER_DOWN);
    directory<0>(c);
}
void directory_error(Cpu *c)
{
    static const char down[] = "Server Down", wrong[] = "Parameter Error";
    static const uint32_t text = guest_copy(down, sizeof down), other = guest_copy(wrong, sizeof wrong);
    c->eax = argument(c, 0) == LDAP_SERVER_DOWN ? text : other, c->esp += 4;
}

void bridge_SetGraphicsMode(Cpu *c) { finish(c, argument(c, 1) == 1 /* GM_COMPATIBLE */, 2); }
void bridge_ModifyWorldTransform(Cpu *c) { finish(c, argument(c, 2) == 1 /* MWT_IDENTITY */, 3); }
void bridge_SetLayout(Cpu *c) { finish(c, argument(c, 1) ? GDI_ERROR : 0, 2); } // from left to right only
void bridge_GetProcessDefaultLayout(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 0;
    finish(c, argument(c, 0) != 0, 1);
}

} // namespace

BRIDGE_TABLE(guest_bridge_absent) {
    // Metafiles
    ABSENT(DeleteEnhMetaFile, 1, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(GetEnhMetaFileHeader, 3, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(PlayEnhMetaFile, 3, 0, ERROR_INVALID_HANDLE, METAFILE),
    ABSENT(GetWinMetaFileBits, 5, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(SetWinMetaFileBits, 4, 0, ERROR_NOT_SUPPORTED, METAFILE), ABSENT(CopyEnhMetaFileA, 2, 0, ERROR_INVALID_HANDLE, METAFILE),
    ABSENT(CopyEnhMetaFileW, 2, 0, ERROR_INVALID_HANDLE, METAFILE),
    ABSENT(GetEnhMetaFileBits, 3, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(GetEnhMetaFilePaletteEntries, 3, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(SetEnhMetaFileBits, 2, 0, ERROR_NOT_SUPPORTED, METAFILE),
    ABSENT(CloseEnhMetaFile, 1, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(CreateEnhMetaFileA, 4, 0, ERROR_NOT_SUPPORTED, METAFILE), ABSENT(CreateEnhMetaFileW, 4, 0, ERROR_NOT_SUPPORTED, METAFILE),
    ABSENT(GetEnhMetaFileA, 1, 0, ERROR_NOT_SUPPORTED, METAFILE), ABSENT(GetEnhMetaFileW, 1, 0, ERROR_NOT_SUPPORTED, METAFILE),
    ABSENT(GetEnhMetaFileDescriptionA, 3, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(GetEnhMetaFileDescriptionW, 3, 0, ERROR_INVALID_HANDLE, METAFILE),
    ABSENT(CreateMetaFileA, 1, 0, ERROR_NOT_SUPPORTED, METAFILE), ABSENT(CreateMetaFileW, 1, 0, ERROR_NOT_SUPPORTED, METAFILE), ABSENT(CloseMetaFile, 1, 0, ERROR_INVALID_HANDLE, METAFILE),
    ABSENT(DeleteMetaFile, 1, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(PlayMetaFile, 2, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(GetMetaFileA, 1, 0, ERROR_NOT_SUPPORTED, METAFILE),
    ABSENT(GetMetaFileW, 1, 0, ERROR_NOT_SUPPORTED, METAFILE),
    ABSENT(GetMetaFileBitsEx, 3, 0, ERROR_INVALID_HANDLE, METAFILE), ABSENT(SetMetaFileBitsEx, 2, 0, ERROR_NOT_SUPPORTED, METAFILE),
    // Printing
    {"EnumPrintersA", bridge_EnumPrinters}, {"EnumPrintersW", bridge_EnumPrinters}, {"OpenPrinterA", bridge_OpenPrinter}, {"OpenPrinterW", bridge_OpenPrinter}, ABSENT(ClosePrinter, 1, 0, ERROR_INVALID_HANDLE, PRINTER),
    ABSENT(DocumentPropertiesA, 6, -1, ERROR_INVALID_PRINTER_NAME, PRINTER), ABSENT(DocumentPropertiesW, 6, -1, ERROR_INVALID_PRINTER_NAME, PRINTER),
    ABSENT(DeviceCapabilitiesA, 5, -1, ERROR_INVALID_PRINTER_NAME, PRINTER), ABSENT(DeviceCapabilitiesW, 5, -1, ERROR_INVALID_PRINTER_NAME, PRINTER),
    ABSENT(GetDefaultPrinterA, 2, 0, ERROR_FILE_NOT_FOUND, PRINTER), ABSENT(GetDefaultPrinterW, 2, 0, ERROR_FILE_NOT_FOUND, PRINTER),
    ABSENT(StartDocA, 2, -1, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(StartDocW, 2, -1, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(EndDoc, 1, -1, ERROR_NOT_SUPPORTED, PRINTER),
    ABSENT(AbortDoc, 1, -1, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(StartPage, 1, -1, ERROR_NOT_SUPPORTED, PRINTER),
    ABSENT(EndPage, 1, -1, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(SetAbortProc, 2, -1, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(Escape, 5, 0, ERROR_NOT_SUPPORTED, PRINTER),
    ABSENT(ResetDCA, 2, 0, ERROR_NOT_SUPPORTED, PRINTER), ABSENT(ResetDCW, 2, 0, ERROR_NOT_SUPPORTED, PRINTER),
    // The screen's own
    {"GetSystemPaletteUse", answer<0, 1>}, {"SetSystemPaletteUse", answer<0, 2>},
    OWN(GetWorldTransform), ABSENT(SetWorldTransform, 2, 0, ERROR_NOT_SUPPORTED, "pages are not turned"), OWN(ModifyWorldTransform), OWN(SetGraphicsMode),
    {"GetGraphicsMode", answer<1, 1>}, {"GetLayout", answer<0, 1>}, OWN(SetLayout),
    ABSENT(SetLayeredWindowAttributes, 4, 0, ERROR_NOT_SUPPORTED, "windows cannot be seen through"), ABSENT(UpdateLayeredWindow, 9, 0, ERROR_NOT_SUPPORTED, "windows cannot be seen through"),
    ABSENT(LockWindowUpdate, 1, 0, ERROR_NOT_SUPPORTED, "windows stay as they are drawn"), ABSENT(SetSysColors, 3, 0, ERROR_ACCESS_DENIED, "the colours stay Windows' own"),
    ABSENT(SetMenuInfo, 2, 0, ERROR_NOT_SUPPORTED, "menus have one look"), ABSENT(GetMenuInfo, 2, 0, ERROR_NOT_SUPPORTED, "menus have one look"),
    ABSENT(GetComboBoxInfo, 2, 0, ERROR_NOT_SUPPORTED, "its parts are not windows"),
    OWN(GetProcessDefaultLayout), ABSENT(DrawStateA, 10, 0, ERROR_NOT_SUPPORTED, "not drawn"), ABSENT(DrawStateW, 10, 0, ERROR_NOT_SUPPORTED, "not drawn"),
    ABSENT(GrayStringA, 9, 0, ERROR_NOT_SUPPORTED, "not drawn"), ABSENT(GrayStringW, 9, 0, ERROR_NOT_SUPPORTED, "not drawn"),
    // The clipboard: see bridge_extra.cpp
    {"IsClipboardFormatAvailable", answer<0, 1>}, {"EnumClipboardFormats", answer<0, 1>}, {"CountClipboardFormats", answer<0, 0>}, {"GetClipboardOwner", answer<0, 0>}, {"GetClipboardSequenceNumber", answer<0, 0>},
    {"GetPriorityClipboardFormat", answer<0, 2>}, {"GetClipboardViewer", answer<0, 0>}, ABSENT(SetClipboardViewer, 1, 0, ERROR_NOT_SUPPORTED, CLIPBOARD),
    ABSENT(ChangeClipboardChain, 2, 0, ERROR_NOT_SUPPORTED, CLIPBOARD),
    ABSENT(GetClipboardFormatNameA, 3, 0, ERROR_INVALID_PARAMETER, CLIPBOARD), ABSENT(GetClipboardFormatNameW, 3, 0, ERROR_INVALID_PARAMETER, CLIPBOARD),
    // DDE
    {"DdeInitializeA", answer<DMLERR_SYS_ERROR, 4>}, {"DdeInitializeW", answer<DMLERR_SYS_ERROR, 4>}, ABSENT(DdeUninitialize, 1, 0, NO_ERROR, DDE), {"DdeGetLastError", answer<DMLERR_DLL_NOT_INITIALIZED, 1>},
    ABSENT(DdeClientTransaction, 8, 0, NO_ERROR, DDE), ABSENT(DdeConnect, 4, 0, NO_ERROR, DDE), ABSENT(DdeConnectList, 5, 0, NO_ERROR, DDE), ABSENT(DdeCreateDataHandle, 7, 0, NO_ERROR, DDE),
    ABSENT(DdeCreateStringHandleA, 3, 0, NO_ERROR, DDE), ABSENT(DdeCreateStringHandleW, 3, 0, NO_ERROR, DDE), ABSENT(DdeDisconnect, 1, 0, NO_ERROR, DDE), ABSENT(DdeDisconnectList, 1, 0, NO_ERROR, DDE),
    ABSENT(DdeFreeDataHandle, 1, 0, NO_ERROR, DDE),
    ABSENT(DdeFreeStringHandle, 2, 0, NO_ERROR, DDE), ABSENT(DdeKeepStringHandle, 2, 0, NO_ERROR, DDE), ABSENT(DdeGetData, 4, 0, NO_ERROR, DDE), ABSENT(DdeAccessData, 2, 0, NO_ERROR, DDE),
    ABSENT(DdeUnaccessData, 1, 0, NO_ERROR, DDE),
    ABSENT(DdeNameService, 4, 0, NO_ERROR, DDE), ABSENT(DdePostAdvise, 3, 0, NO_ERROR, DDE), ABSENT(DdeQueryStringA, 5, 0, NO_ERROR, DDE), ABSENT(DdeQueryStringW, 5, 0, NO_ERROR, DDE),
    ABSENT(DdeQueryConvInfo, 3, 0, NO_ERROR, DDE),
    ABSENT(DdeQueryNextServer, 2, 0, NO_ERROR, DDE), ABSENT(DdeSetUserHandle, 3, 0, NO_ERROR, DDE), ABSENT(DdeAbandonTransaction, 3, 0, NO_ERROR, DDE), ABSENT(UnpackDDElParam, 4, 0, ERROR_INVALID_PARAMETER, DDE),
    ABSENT(ReuseDDElParam, 5, 0, ERROR_INVALID_PARAMETER, DDE), ABSENT(FreeDDElParam, 2, 0, ERROR_INVALID_PARAMETER, DDE),
    // The console: more in bridge_extra.cpp
    ABSENT(AttachConsole, 1, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(SetConsoleCursorPosition, 2, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(SetConsoleCursorInfo, 2, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(GetConsoleCursorInfo, 2, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(FillConsoleOutputCharacterA, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(FillConsoleOutputCharacterW, 5, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(FillConsoleOutputAttribute, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(ReadConsoleOutputCharacterA, 5, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(ReadConsoleOutputCharacterW, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(ReadConsoleOutputA, 5, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(ReadConsoleOutputW, 5, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(WriteConsoleOutputA, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(WriteConsoleOutputW, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(ScrollConsoleScreenBufferA, 5, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(ScrollConsoleScreenBufferW, 5, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(WriteConsoleInputA, 4, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(WriteConsoleInputW, 4, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(FlushConsoleInputBuffer, 1, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(GetLargestConsoleWindowSize, 1, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(SetConsoleDisplayMode, 3, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(GetConsoleProcessList, 2, 0, ERROR_INVALID_HANDLE, CONSOLE),
    ABSENT(SetConsoleTitleW, 1, 0, ERROR_INVALID_HANDLE, CONSOLE), ABSENT(GenerateConsoleCtrlEvent, 2, 0, ERROR_INVALID_HANDLE, CONSOLE),
    // Serial ports
    ABSENT(BuildCommDCBA, 2, 0, ERROR_NOT_SUPPORTED, PORT), ABSENT(BuildCommDCBW, 2, 0, ERROR_NOT_SUPPORTED, PORT), ABSENT(GetCommState, 2, 0, ERROR_INVALID_HANDLE, PORT),
    ABSENT(SetCommState, 2, 0, ERROR_INVALID_HANDLE, PORT), ABSENT(GetCommTimeouts, 2, 0, ERROR_INVALID_HANDLE, PORT),
    ABSENT(SetCommTimeouts, 2, 0, ERROR_INVALID_HANDLE, PORT), ABSENT(SetupComm, 3, 0, ERROR_INVALID_HANDLE, PORT), ABSENT(ClearCommError, 3, 0, ERROR_INVALID_HANDLE, PORT),
    ABSENT(PurgeComm, 2, 0, ERROR_INVALID_HANDLE, PORT),
    ABSENT(EscapeCommFunction, 2, 0, ERROR_INVALID_HANDLE, PORT), ABSENT(GetCommModemStatus, 2, 0, ERROR_INVALID_HANDLE, PORT), ABSENT(SetCommMask, 2, 0, ERROR_INVALID_HANDLE, PORT),
    // News of a folder
    ABSENT(FindFirstChangeNotificationA, 3, -1, ERROR_NOT_SUPPORTED, "nobody watches a folder"), ABSENT(FindFirstChangeNotificationW, 3, -1, ERROR_NOT_SUPPORTED, "nobody watches a folder"),
    ABSENT(ReadDirectoryChangesW, 8, 0, 1 /* ERROR_INVALID_FUNCTION: not on this kind of disk */, "nobody watches a folder"),
    ABSENT(FindNextChangeNotification, 1, 0, ERROR_INVALID_HANDLE, "nobody watches a folder"), ABSENT(FindCloseChangeNotification, 1, 0, ERROR_INVALID_HANDLE, "nobody watches a folder"),
    // Users, rights and services
    ABSENT(OpenProcessToken, 3, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN), ABSENT(OpenThreadToken, 4, 0, ERROR_NO_TOKEN, TOKEN), ABSENT(AdjustTokenPrivileges, 6, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN),
    ABSENT(LookupPrivilegeValueA, 3, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN), ABSENT(LookupPrivilegeValueW, 3, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN),
    ABSENT(GetTokenInformation, 5, 0, ERROR_INVALID_HANDLE, TOKEN), ABSENT(AllocateAndInitializeSid, 11, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN),
    {"FreeSid", answer<0, 1>}, {"EqualSid", answer<0, 2>}, ABSENT(LookupAccountNameA, 7, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN), ABSENT(LookupAccountNameW, 7, 0, ERROR_CALL_NOT_IMPLEMENTED, TOKEN),
    ABSENT(OpenSCManagerA, 3, 0, ERROR_ACCESS_DENIED, SERVICES), ABSENT(OpenSCManagerW, 3, 0, ERROR_ACCESS_DENIED, SERVICES),
    ABSENT(OpenServiceA, 3, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(OpenServiceW, 3, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(CreateServiceA, 13, 0, ERROR_INVALID_HANDLE, SERVICES),
    ABSENT(CreateServiceW, 13, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(StartServiceA, 3, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(StartServiceW, 3, 0, ERROR_INVALID_HANDLE, SERVICES),
    ABSENT(DeleteService, 1, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(CloseServiceHandle, 1, 0, ERROR_INVALID_HANDLE, SERVICES), ABSENT(SetComputerNameA, 1, 0, ERROR_ACCESS_DENIED, TOKEN),
    ABSENT(SetComputerNameW, 1, 0, ERROR_ACCESS_DENIED, TOKEN),
    // A network of PCs; the error is the answer
    ABSENT(WNetGetConnectionA, 3, 2250 /* ERROR_NOT_CONNECTED */, 2250, NETWORK), ABSENT(WNetGetConnectionW, 3, 2250 /* ERROR_NOT_CONNECTED */, 2250, NETWORK),
    ABSENT(WNetGetUniversalNameA, 4, 2250, 2250, NETWORK), ABSENT(WNetGetUniversalNameW, 4, 2250, 2250, NETWORK), ABSENT(WNetOpenEnumA, 5, 1222 /* ERROR_NO_NETWORK */, 1222, NETWORK),
    ABSENT(WNetOpenEnumW, 5, 1222 /* ERROR_NO_NETWORK */, 1222, NETWORK),
    ABSENT(WNetEnumResourceA, 4, ERROR_INVALID_HANDLE, ERROR_INVALID_HANDLE, NETWORK), ABSENT(WNetEnumResourceW, 4, ERROR_INVALID_HANDLE, ERROR_INVALID_HANDLE, NETWORK),
    ABSENT(WNetCloseEnum, 1, ERROR_INVALID_HANDLE, ERROR_INVALID_HANDLE, NETWORK),
    // Volume controls, inputs and the sound of a CD: midi, wave and DirectSound are elsewhere
    {"mixerGetNumDevs", answer<0, 0>}, ABSENT(mixerOpen, 5, MMSYSERR_BADDEVICEID, NO_ERROR, "there is no mixer"),
    {"mixerClose", answer<MMSYSERR_INVALHANDLE, 1>}, {"mixerGetLineInfoA", answer<MMSYSERR_BADDEVICEID, 3>},
    {"mixerGetLineInfoW", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerGetLineControlsA", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerGetLineControlsW", answer<MMSYSERR_BADDEVICEID, 3>},
    {"mixerGetControlDetailsA", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerGetControlDetailsW", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerSetControlDetails", answer<MMSYSERR_BADDEVICEID, 3>},
    {"mixerGetDevCapsA", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerGetDevCapsW", answer<MMSYSERR_BADDEVICEID, 3>}, {"mixerGetID", answer<MMSYSERR_BADDEVICEID, 3>},
    {"mixerMessage", answer<MMSYSERR_BADDEVICEID, 4>}, {"midiInPrepareHeader", answer<MMSYSERR_INVALHANDLE, 3>}, {"midiInUnprepareHeader", answer<MMSYSERR_INVALHANDLE, 3>}, {"midiInAddBuffer", answer<MMSYSERR_INVALHANDLE, 3>},
    {"ldap_init", open_directory}, {"WLDAP32#143", open_directory}, {"ldap_err2string", directory_error}, {"WLDAP32#22", directory_error}, {"ldap_set_option", directory<LDAP_PARAM_ERROR>}, {"WLDAP32#211", directory<LDAP_PARAM_ERROR>},
    {"ldap_simple_bind_s", directory<LDAP_SERVER_DOWN>}, {"WLDAP32#60", directory<LDAP_SERVER_DOWN>}, {"ldap_search_s", directory<LDAP_SERVER_DOWN>}, {"WLDAP32#50", directory<LDAP_SERVER_DOWN>}, {"ldap_unbind_s", directory<LDAP_PARAM_ERROR>}, {"WLDAP32#46", directory<LDAP_PARAM_ERROR>},
    {"ldap_first_entry", directory<0>}, {"WLDAP32#26", directory<0>}, {"ldap_next_entry", directory<0>}, {"WLDAP32#27", directory<0>}, {"ldap_get_dn", directory<0>}, {"WLDAP32#30", directory<0>}, {"ldap_first_attribute", directory<0>}, {"WLDAP32#32", directory<0>},
    {"ldap_next_attribute", directory<0>}, {"WLDAP32#33", directory<0>}, {"ldap_get_values_len", directory<0>}, {"WLDAP32#35", directory<0>}, {"ldap_value_free_len", directory<0>}, {"WLDAP32#79", directory<0>}, {"ldap_memfree", directory<0>}, {"WLDAP32#200", directory<0>},
    {"ldap_msgfree", directory<0>}, {"WLDAP32#41", directory<0>}, {"ber_free", directory<0>}, {"WLDAP32#301", directory<0>},
    {"auxGetNumDevs", answer<0, 0>}, {"auxGetDevCapsA", answer<MMSYSERR_BADDEVICEID, 3>}, {"auxGetVolume", answer<MMSYSERR_BADDEVICEID, 2>}, {"auxSetVolume", answer<MMSYSERR_BADDEVICEID, 2>},
    {"midiInGetNumDevs", answer<0, 0>}, {"midiInGetDevCapsA", answer<MMSYSERR_BADDEVICEID, 3>}, ABSENT(midiInOpen, 5, MMSYSERR_BADDEVICEID, NO_ERROR, "there is no MIDI keyboard"),
    {"midiInClose", answer<MMSYSERR_INVALHANDLE, 1>}, {"midiInStart", answer<MMSYSERR_INVALHANDLE, 1>}, {"midiInStop", answer<MMSYSERR_INVALHANDLE, 1>}, {"midiInReset", answer<MMSYSERR_INVALHANDLE, 1>},
    // OLE
    {"RegisterDragDrop", answer<static_cast<uint32_t>(E_NOTIMPL), 2>}, {"RevokeDragDrop", answer<0x80040100u /* DRAGDROP_E_NOTREGISTERED */, 1>}, {"DoDragDrop", answer<static_cast<uint32_t>(E_NOTIMPL), 4>},
    {"OleSetClipboard", answer<0x800401d0u /* CLIPBRD_E_CANT_OPEN */, 1>}, {"OleGetClipboard", no_object<0x800401d0u, 0, 1>}, {"OleFlushClipboard", answer<0x800401d0u, 0>}, {"OleIsCurrentClipboard", answer<1 /* S_FALSE */, 1>},
    {"CoGetClassObject", no_object<0x80040154u /* REGDB_E_CLASSNOTREG */, 4, 5>}, {"CoLockObjectExternal", answer<static_cast<uint32_t>(E_NOTIMPL), 3>}, {"SHGetDesktopFolder", no_object<static_cast<uint32_t>(E_NOTIMPL), 0, 1>},
    {"GetActiveObject", no_object<0x800401e3u /* MK_E_UNAVAILABLE */, 2, 3>}, {"IsAccelerator", answer<0, 4>},
    // Other programs and the shell
    ABSENT(Shell_NotifyIconA, 2, 0, ERROR_NOT_SUPPORTED, "there is no place for small icons"), ABSENT(Shell_NotifyIconW, 2, 0, ERROR_NOT_SUPPORTED, "there is no place for small icons"),
    ABSENT(SHGetFileInfoA, 5, 0, ERROR_NOT_SUPPORTED, "files have no icons here"), ABSENT(SHGetFileInfoW, 5, 0, ERROR_NOT_SUPPORTED, "files have no icons here"),
    ABSENT(ExtractIconExA, 5, 0, ERROR_NOT_SUPPORTED, "icons are not taken from files"), ABSENT(ExtractIconExW, 5, 0, ERROR_NOT_SUPPORTED, "icons are not taken from files"),
    ABSENT(ExtractIconW, 3, 0, ERROR_NOT_SUPPORTED, "icons are not taken from files"), {"SHChangeNotify", answer<0, 4>},
    {"SHAutoComplete", answer<static_cast<uint32_t>(E_NOTIMPL), 2>},
    ABSENT(CreateToolhelp32Snapshot, 2, -1, ERROR_NOT_SUPPORTED, "other programs are not listed"), ABSENT(Process32First, 2, 0, ERROR_INVALID_HANDLE, "other programs are not listed"),
    ABSENT(Process32Next, 2, 0, ERROR_INVALID_HANDLE, "other programs are not listed"),
    ABSENT(Module32First, 2, 0, ERROR_INVALID_HANDLE, "libraries are not listed"), ABSENT(Module32Next, 2, 0, ERROR_INVALID_HANDLE, "libraries are not listed"),
    ABSENT(Thread32First, 2, 0, ERROR_INVALID_HANDLE, "threads are not listed"),
    ABSENT(Thread32Next, 2, 0, ERROR_INVALID_HANDLE, "threads are not listed"), ABSENT(CreateRemoteThread, 7, 0, ERROR_ACCESS_DENIED, "other programs are left alone"),
    ABSENT(VirtualAllocEx, 5, 0, ERROR_ACCESS_DENIED, "other programs are left alone"),
    {nullptr, nullptr},
};
