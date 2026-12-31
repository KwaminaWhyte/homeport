/* The entry points of the Media Control Interface that take structures: ANSI, wide, and what they need no device for. */
#include "internal.h"
#include "mci.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MCIERROR sysinfo(MCIDEVICEID id, DWORD_PTR flags, const MCI_SYSINFO_PARMSA *p)
{
    if (!p || !p->lpstrReturn || !p->dwRetSize) return MCIERR_NULL_PARAMETER_BLOCK;
    const bool any = id == MCI_ALL_DEVICE_ID || !p->wDeviceType;
    const char *name;
    UINT type;
    bool there;
    char found[MAX_PATH] = "";
    DWORD count = 0;
    if (flags & MCI_SYSINFO_OPEN) count = mci_open_count(any ? 0 : p->wDeviceType, p->dwNumber, found, sizeof found);
    else for (size_t i = 0; (name = mci_type_name(i, &type, &there)); ++i) {
        if (there && (any || type == p->wDeviceType) && ++count == p->dwNumber) snprintf(found, sizeof found, "%s", name);
    }
    if (flags & MCI_SYSINFO_QUANTITY) { /* a number, not a text */
        if (p->dwRetSize < sizeof count) return MCIERR_PARAM_OVERFLOW;
        memcpy(p->lpstrReturn, &count, sizeof count);
        return MCIERR_SUCCESS;
    }
    if (!(flags & (MCI_SYSINFO_NAME | MCI_SYSINFO_INSTALLNAME))) return MCIERR_MISSING_PARAMETER;
    if (!found[0]) return MCIERR_OUTOFRANGE;
    if (strlen(found) >= p->dwRetSize) return MCIERR_PARAM_OVERFLOW;
    snprintf(p->lpstrReturn, p->dwRetSize, "%s", found);
    return MCIERR_SUCCESS;
}

MCIERROR WINAPI mciSendCommandA(MCIDEVICEID device, UINT message, DWORD_PTR flags, DWORD_PTR parameter)
{
    void *parms = (void *)(uintptr_t)parameter;
    if (message == MCI_SYSINFO) return sysinfo(device, flags, parms);
    return mci_do(device, message, flags, parms);
}

static bool to_narrow(LPCWSTR wide, char *out, int size)
{
    out[0] = 0;
    return !wide || WideCharToMultiByte(CP_ACP, 0, wide, -1, out, size, NULL, NULL) > 0;
}

static void to_wide(const char *text, LPWSTR out, DWORD size)
{
    if (out && size && !MultiByteToWideChar(CP_ACP, 0, text, -1, out, (int)size)) out[size - 1] = 0;
}

MCIERROR WINAPI mciSendCommandW(MCIDEVICEID device, UINT message, DWORD_PTR flags, DWORD_PTR parameter)
{
    void *parms = (void *)(uintptr_t)parameter;
    char one[MAX_PATH * 4], two[MAX_PATH * 4], three[MAX_PATH * 4];
    if (!parms) return mciSendCommandA(device, message, flags, parameter);
    if (message == MCI_OPEN) {
        MCI_OPEN_PARMSW *w = parms;
        const bool longer = (flags & (MCI_DGV_OPEN_WS | MCI_DGV_OPEN_PARENT)) != 0;
        MCI_DGV_OPEN_PARMSA a = {0};
        if (longer) memcpy(&a, parms, sizeof a);
        const bool by_id = (flags & MCI_OPEN_TYPE_ID) != 0;
        if ((!by_id && !to_narrow(w->lpstrDeviceType, one, sizeof one)) || !to_narrow(w->lpstrElementName, two, sizeof two) || !to_narrow(w->lpstrAlias, three, sizeof three))
            return MCIERR_PARAM_OVERFLOW;
        a.dwCallback = w->dwCallback;
        a.lpstrDeviceType = by_id ? (LPSTR)(uintptr_t)w->lpstrDeviceType : w->lpstrDeviceType ? one : NULL;
        a.lpstrElementName = w->lpstrElementName ? two : NULL;
        a.lpstrAlias = w->lpstrAlias ? three : NULL;
        const MCIERROR error = mciSendCommandA(device, message, flags, (DWORD_PTR)(uintptr_t)&a);
        if (!error) w->wDeviceID = a.wDeviceID;
        return error;
    }
    if (message == MCI_INFO) {
        MCI_INFO_PARMSW *w = parms;
        MCI_INFO_PARMSA a = {w->dwCallback, one, sizeof one};
        one[0] = 0;
        const MCIERROR error = mciSendCommandA(device, message, flags, (DWORD_PTR)(uintptr_t)&a);
        if (!error) to_wide(one, w->lpstrReturn, w->dwRetSize);
        return error;
    }
    if (message == MCI_SAVE) {
        const MCI_SAVE_PARMSW *w = parms;
        if (!to_narrow(w->lpfilename, one, sizeof one)) return MCIERR_PARAM_OVERFLOW;
        MCI_SAVE_PARMSA a = {w->dwCallback, w->lpfilename ? one : NULL};
        return mciSendCommandA(device, message, flags, (DWORD_PTR)(uintptr_t)&a);
    }
    if (message == MCI_SYSINFO && !(flags & MCI_SYSINFO_QUANTITY)) {
        MCI_SYSINFO_PARMSW *w = parms;
        MCI_SYSINFO_PARMSA a = {w->dwCallback, one, sizeof one, w->dwNumber, w->wDeviceType};
        const MCIERROR error = mciSendCommandA(device, message, flags, (DWORD_PTR)(uintptr_t)&a);
        if (!error) to_wide(one, w->lpstrReturn, w->dwRetSize);
        return error;
    }
    if (message == MCI_WINDOW && flags & MCI_DGV_WINDOW_TEXT) {
        MCI_DGV_WINDOW_PARMS a = *(const MCI_DGV_WINDOW_PARMS *)parms;
        if (!to_narrow((LPCWSTR)(const void *)a.lpstrText, one, sizeof one)) return MCIERR_PARAM_OVERFLOW;
        a.lpstrText = one;
        return mciSendCommandA(device, message, flags, (DWORD_PTR)(uintptr_t)&a);
    }
    return mciSendCommandA(device, message, flags, parameter); /* no text in the others */
}

MCIERROR WINAPI mciSendStringW(LPCWSTR command, LPWSTR out, UINT size, HWND callback)
{
    const int length = command ? WideCharToMultiByte(CP_ACP, 0, command, -1, NULL, 0, NULL, NULL) : 0;
    char *narrow = length > 0 ? malloc((size_t)length) : NULL, answer[1024] = "";
    if (narrow) WideCharToMultiByte(CP_ACP, 0, command, -1, narrow, length, NULL, NULL);
    const UINT room = size < sizeof answer ? size : (UINT)sizeof answer;
    const MCIERROR error = mciSendStringA(narrow, out ? answer : NULL, out ? room : 0, callback);
    free(narrow);
    to_wide(answer, out, size);
    return error;
}

MCIDEVICEID WINAPI mciGetDeviceIDA(LPCSTR device)
{
    if (device && !lstrcmpiA(device, "all")) return MCI_ALL_DEVICE_ID;
    return mci_named(device);
}

MCIDEVICEID WINAPI mciGetDeviceIDW(LPCWSTR device)
{
    char name[MAX_PATH * 4];
    return device && to_narrow(device, name, sizeof name) ? mciGetDeviceIDA(name) : 0;
}

BOOL WINAPI mciGetErrorStringA(MCIERROR error, LPSTR text, UINT size)
{
    if (!text || !size) return FALSE;
    const char *message;
    switch (error) {
    case MCIERR_SUCCESS: message = "The command completed successfully."; break;
    case MCIERR_INVALID_DEVICE_ID: message = "The specified device is not open or is not recognized by MCI."; break;
    case MCIERR_UNRECOGNIZED_KEYWORD: message = "The command contains an unrecognized keyword."; break;
    case MCIERR_UNRECOGNIZED_COMMAND: message = "The command is not recognized."; break;
    case MCIERR_HARDWARE: message = "The device cannot play audio."; break;
    case MCIERR_INVALID_DEVICE_NAME: message = "The specified device name is not recognized."; break;
    case MCIERR_MISSING_COMMAND_STRING: message = "The command string is missing."; break;
    case MCIERR_UNSUPPORTED_FUNCTION: message = "The function is not supported."; break;
    case MCIERR_FILE_NOT_FOUND: message = "The file was not found."; break;
    case MCIERR_DEVICE_NOT_INSTALLED: message = "The device driver was not installed."; break;
    case MCIERR_INVALID_FILE: message = "The file cannot be played on this device."; break;
    case MCIERR_FILENAME_REQUIRED: message = "A filename is required."; break;
    case MCIERR_DEVICE_TYPE_REQUIRED: message = "A device type is required."; break;
    case MCIERR_EXTENSION_NOT_FOUND: message = "The file extension is not recognized."; break;
    case MCIERR_OUTOFRANGE: message = "The value is out of range."; break;
    case MCIERR_BAD_TIME_FORMAT: message = "The time format is not supported."; break;
    case MCIERR_DUPLICATE_ALIAS: message = "The alias is already in use."; break;
    case MCIERR_MISSING_PARAMETER: message = "A required parameter is missing."; break;
    case MCIERR_BAD_INTEGER: message = "An integer parameter is invalid."; break;
    case MCIERR_FLAGS_NOT_COMPATIBLE: message = "The flags are mutually incompatible."; break;
    case MCIERR_MUST_USE_SHAREABLE: message = "The file is open and must be shared."; break;
    case MCIERR_NONAPPLICABLE_FUNCTION: message = "The function is not applicable to this device."; break;
    case MCIERR_DEVICE_OPEN: message = "The device is open already."; break;
    case MCIERR_FILE_NOT_SAVED: message = "The file was not saved."; break;
    case MCIERR_UNNAMED_RESOURCE: message = "A file name is needed to save this."; break;
    case MCIERR_NEW_REQUIRES_ALIAS: message = "A new file needs an alias."; break;
    case MCIERR_WAVE_INPUTSUNSUITABLE: message = "No device here can record in this format."; break;
    case MCIERR_WAVE_OUTPUTSUNSUITABLE: message = "No device here can play this format."; break;
    default: snprintf(text, size, "MCI error %lu", (unsigned long)error); return TRUE;
    }
    snprintf(text, size, "%s", message);
    return error != MCIERR_SUCCESS;
}

BOOL WINAPI mciGetErrorStringW(MCIERROR error, LPWSTR text, UINT size)
{
    char narrow[256];
    if (!text || !size) return FALSE;
    const BOOL known = mciGetErrorStringA(error, narrow, sizeof narrow);
    to_wide(narrow, text, size);
    return known;
}
