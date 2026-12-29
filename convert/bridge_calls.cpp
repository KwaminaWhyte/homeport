// Windows calls whose arguments the bridge can convert from the kit's declaration alone.
#include "bridge.h"

#include <imm.h>
#include <shellapi.h>
#include <winver.h>

SAME_LAYOUT(WIN32_FIND_DATAW, 592);
SAME_LAYOUT(MEMORYSTATUSEX, 64);
SAME_LAYOUT(ACCEL, 6);

BRIDGE_TABLE(guest_bridge_calls) {
    CALL(BitBlt), CALL(CharUpperA), CALL(CharUpperBuffA), CALL(CheckDlgButton), CALL(CheckMenuItem), CALL(CheckRadioButton), CALL(ClientToScreen), CALL(CloseHandle),
    CALL(CombineRgn), CALL(CompareFileTime), CALL(CompareStringA), CALL(CopyFileA), CALL(CopyFileW), CALL(ClipCursor), CALL(DebugBreak), CALL(GetLastActivePopup), CALL(CopyRect), CALL(CreateBitmap), CALL(CreateCompatibleBitmap),
    CALL(CreateCompatibleDC), CALL(CreateFontA), CALL(CreateDirectoryA), CALL(CreateDirectoryW), CALL(CreateFileMappingA), CALL(CreateFontIndirectA), CALL(CreatePen), CALL(CreateRectRgn), CALL(CreateRectRgnIndirect),
    CALL(CreateSolidBrush), CALL(DeleteDC), CALL(DeleteFileA), CALL(DeleteMenu), CALL(DeleteFileW), CALL(DeleteObject), CALL(DestroyCursor), CALL(DestroyIcon), CALL(DestroyMenu),
    CALL(AdjustWindowRectEx), CALL(DragAcceptFiles), CALL(DragFinish), CALL(DragQueryFileA), CALL(DrawMenuBar), CALL(DrawTextA), CALL(EnableMenuItem), CALL(EnableWindow), CALL(EndDialog), CALL(EqualRect), CALL(FileTimeToLocalFileTime),
    CALL(FileTimeToSystemTime), CALL(FillRect), CALL(FindClose), CALL(FindFirstFileW), CALL(FindNextFileA), CALL(FindNextFileW), CALL(FindWindowA), CALL(FlushFileBuffers), CALL(ExtTextOutA),
    CALL(FrameRect), CALL(GetACP), CALL(GetActiveWindow), CALL(GetAsyncKeyState), CALL(GetBkColor), CALL(GetBkMode), CALL(GetCPInfo), CALL(GetCapture),
    CALL(GetClientRect), CALL(GetComputerNameA), CALL(GetCurrentDirectoryA), CALL(GetCurrentDirectoryW), CALL(GetCurrentObject), CALL(GetCurrentProcess), CALL(GetCurrentProcessId),
    CALL(GetCurrentThread), CALL(GetCurrentThreadId), CALL(GetCursorPos), CALL(GetDC), CALL(GetDesktopWindow), CALL(GetDeviceCaps),
    CALL(GetDateFormatA), CALL(GetDiskFreeSpaceA), CALL(GetDriveTypeW), CALL(GetEnvironmentVariableA), CALL(GetEnvironmentVariableW), CALL(ExpandEnvironmentStringsW), CALL(GetExitCodeProcess), CALL(GetFileAttributesW), CALL(GetFullPathNameW), CALL(GetDlgCtrlID), CALL(GetDlgItem), CALL(GetDlgItemInt), CALL(GetDlgItemTextA), CALL(GetDoubleClickTime),
    CALL(GetFileAttributesA), BUFFERS(GetFileAttributesExA, 1 << 2), BUFFERS(GetFileAttributesExW, 1 << 2), CALL(GetFileSize), CALL(GetFileSizeEx), CALL(GetFileTime), CALL(GetLongPathNameA), CALL(GetLongPathNameW), CALL(GetShortPathNameA), CALL(GetShortPathNameW), CALL(GetTempFileNameW), CALL(GetStringTypeExA), CALL(GetStringTypeExW), BUFFERS(GetFileVersionInfoA, 1 << 3), CALL(GetFileVersionInfoSizeA), CALL(GetFocus),
    CALL(GetForegroundWindow), CALL(GetFullPathNameA), CALL(GetKeyNameTextA), CALL(GetKeyState), CALL(GetKeyboardState), CALL(GetMapMode), CALL(ToAscii), CALL(GetLastError),
    CALL(GetLocaleInfoA), CALL(GetLocaleInfoW), CALL(GetLocalTime), CALL(GetLogicalDrives), CALL(GetMenu), CALL(GetMenuItemCount), CALL(GetMenuState), CALL(GetNextDlgTabItem), CALL(GetOEMCP), CALL(GetObjectType), CALL(GetParent), CALL(GetPixel), CALL(GetPrivateProfileIntW), CALL(GetPrivateProfileStringA), CALL(GetPrivateProfileStringW), CALL(GetProfileStringA), CALL(WriteProfileStringA),
    CALL(GetRgnBox), CALL(GetStockObject), CALL(GetSubMenu), CALL(GetStringTypeA), CALL(GetStringTypeW), CALL(GetSysColor), CALL(GetSystemDefaultUILanguage),
    CALL(GetSystemMenu), CALL(GetSystemDirectoryA), CALL(GetSystemDirectoryW), CALL(GetSystemWindowsDirectoryW), CALL(GetSystemMetrics), CALL(GetSystemTime), CALL(GetSystemTimeAsFileTime), CALL(GetTempFileNameA), CALL(GetTempPathA), CALL(GetTempPathW), CALL(GetTextAlign), CALL(LockFile), CALL(UnlockFile),
    CALL(GetTextColor), CALL(GetTextExtentPoint32A), CALL(GetTextFaceA), CALL(GetTextMetricsA), CALL(GetPriorityClass), CALL(GetThreadLocale),
    CALL(GetTimeFormatA), CALL(GetUserDefaultLangID), CALL(GetUserDefaultLCID), CALL(GetUserDefaultUILanguage), CALL(GetSystemDefaultLCID), CALL(GetVolumeInformationA), CALL(GetWindowPlacement), CALL(GetWindowRect),
    CALL(GetWindowTextA), CALL(GetWindowTextLengthA), CALL(GetWindowsDirectoryA), CALL(GetWindowsDirectoryW), CALL(GlobalFlags), CALL(GlobalMemoryStatusEx), CALL(ImmAssociateContext), CALL(ImmGetContext), CALL(ImmGetOpenStatus), CALL(ImmReleaseContext), CALL(ImmSetOpenStatus), CALL(InflateRect), CALL(IntersectClipRect),
    CALL(IntersectRect), CALL(InvalidateRect), CALL(IsCharLowerA), CALL(IsDlgButtonChecked), CALL(IsIconic), CALL(IsRectEmpty), CALL(IsWindow),
    CALL(IsWindowEnabled), CALL(IsWindowVisible), CALL(KillTimer), CALL(LCMapStringA), CALL(LCMapStringW), CALL(LPtoDP), CALL(LineTo),
    CALL(LoadAcceleratorsA), CALL(TrackPopupMenu), CALL(CreateAcceleratorTableA), CALL(CopyAcceleratorTableA), CALL(DestroyAcceleratorTable), CALL(LoadBitmapA), CALL(LoadCursorA), CALL(LoadIconA), CALL(LoadImageA), CALL(LoadMenuA), CALL(LoadStringA), CALL(LocalFileTimeToFileTime),
    CALL(MapDialogRect), CALL(MapVirtualKeyA), CALL(MessageBeep), CALL(MessageBoxA), CALL(MoveFileA), CALL(MoveFileExA), CALL(MoveFileExW), CALL(MoveFileW), CALL(MoveToEx), CALL(MoveWindow), CALL(MulDiv),
    CALL(MultiByteToWideChar), CALL(OffsetRect), CALL(OpenIcon), CALL(OutputDebugStringA), CALL(OutputDebugStringW), CALL(PatBlt), CALL(PlaySoundA),
    CALL(PostQuitMessage), CALL(QueryPerformanceFrequency), CALL(RegCloseKey), CALL(RegCreateKeyA), CALL(RegCreateKeyW),
    CALL(RegCreateKeyExW), CALL(RegDeleteKeyA), CALL(RegDeleteKeyW), CALL(RegDeleteKeyExA), CALL(RegDeleteKeyExW), CALL(RegDeleteValueA), CALL(RegDeleteValueW),
    CALL(RegEnumKeyW), CALL(RegEnumKeyExA), CALL(RegEnumKeyExW), CALL(RegEnumValueA), CALL(RegEnumValueW),
    CALL(RegFlushKey), CALL(RegOpenKeyW), CALL(RegOpenKeyExA), CALL(RegOpenKeyExW),
    CALL(RegQueryValueExA), CALL(RegQueryValueExW), CALL(RegSetValueExA), CALL(RegSetValueExW), CALL(RegSetValueW), CALL(RemoveDirectoryW),
    CALL(RegisterWindowMessageA), CALL(Rectangle), CALL(ReleaseCapture), CALL(ReleaseDC), CALL(ResetEvent), CALL(RestoreDC), CALL(SaveDC),
    CALL(ScreenToClient), CALL(SelectClipRgn), CALL(SelectObject), CALL(SetActiveWindow), CALL(SetBkColor), CALL(SetBkMode), CALL(SetCapture),
    CALL(SetCursor), CALL(SetCursorPos), CALL(SetDIBColorTable), CALL(SetDlgItemInt), CALL(SetDlgItemTextA), CALL(SetEndOfFile), CALL(SetCurrentDirectoryW), CALL(SetEnvironmentVariableA), CALL(SetEnvironmentVariableW), CALL(SetEvent), CALL(SetPriorityClass),
    CALL(SetFileAttributesA), CALL(SetFilePointer), CALL(SetFileTime), CALL(SetFocus), CALL(SetForegroundWindow), CALL(SetLastError),
    CALL(SetMapMode), CALL(SetMenu), CALL(SetPixel), CALL(SetRect), CALL(SetRectEmpty), CALL(SetRectRgn), CALL(SetTextAlign), CALL(SetTextColor),
    CALL(SetViewportExtEx), CALL(SetWindowExtEx), CALL(SetWindowPlacement), CALL(SetWindowPos), CALL(SetWindowTextA), CALL(ShellExecuteA), CALL(ShowCursor), CALL(ShowWindow),
    CALL(StretchBlt), CALL(SubtractRect), BUFFERS(SystemParametersInfoA, 1 << 2), BUFFERS(SystemParametersInfoW, 1 << 2), CALL(SystemTimeToFileTime), CALL(TextOutA),
    CALL(UnionRect), CALL(UpdateWindow), CALL(ValidateRect), CALL(VerQueryValueA), CALL(WaitMessage),
    CALL(WideCharToMultiByte), CALL(WritePrivateProfileStringA), CALL(WritePrivateProfileStringW), CALL(joyGetNumDevs), CALL(joyReleaseCapture), CALL(joySetCapture),
    CALL(joySetThreshold), CALL(lstrcmpA), CALL(lstrcatA), CALL(lstrcmpiA), CALL(lstrcmpiW), CALL(lstrcpyA), CALL(lstrcpynA), CALL(lstrlenA), CALL(lstrlenW), CALL(midiOutReset), CALL(midiStreamClose),
    CALL(midiStreamOpen), CALL(midiStreamPause), CALL(midiStreamProperty), CALL(midiStreamRestart), CALL(midiStreamStop), CALL(mmioAscend),
    CALL(mmioClose), CALL(mmioDescend), CALL(mmioRead), CALL(sndPlaySoundA), CALL(timeBeginPeriod), CALL(timeEndPeriod), CALL(timeGetDevCaps), {nullptr, nullptr},
};
