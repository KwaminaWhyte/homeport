// Calls of Windows Vista and later that 32-bit programs import beside the older ones, and rights, volumes and written films, which are not here:
// a program that asks is told so, and goes on. bridge64_*.cpp answers the same to 64-bit programs.
#include "bridge_absent.h"
#include "bridge_windows.h"

#include <shlobj.h>

#include <algorithm>

uint32_t path_as_list(const char *path); // bridge_shell_more.cpp

namespace {

enum : uint32_t { NO_FILE = 0x80070002, AVIERR_UNSUPPORTED = 0x80044065, AVIERR_BADHANDLE = 0x8004406a };
const char *const RIGHTS = "every file has the same rights", *const VOLUME = "volumes have no names of their own", *const WRITTEN = "AVI files are not written";

uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }
template <uint32_t Result, size_t Arguments> void answer(Cpu *c) { finish(c, Result, Arguments); }

uint32_t letters(const char *text) { return static_cast<uint32_t>(MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0)); } // 16-bit ones, with the 0
template <bool Wide> void create_semaphore_ex(Cpu *c) // the flags are reserved, and a handle may do everything here
{
    finish(c, windows(Wide ? "CreateSemaphoreW" : "CreateSemaphoreA", {argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3)}), 6);
}
void bridge_GetUserDefaultLocaleName(Cpu *c)
{
    static const char name[] = "en-US";
    const bool room = argument(c, 0) && static_cast<int32_t>(argument(c, 1)) >= static_cast<int32_t>(sizeof name);
    if (room) put_wide(name, argument(c, 0), sizeof name);
    else SetLastError(ERROR_INSUFFICIENT_BUFFER);
    finish(c, room ? sizeof name : 0, 2);
}
void bridge_GetVolumeInformationW(Cpu *c)
{
    const std::string root = ansi_text(argument(c, 0));
    const uint32_t name = argument(c, 1), name_room = argument(c, 2), system = argument(c, 6), system_room = argument(c, 7);
    char called[MAX_PATH] = "", kind[MAX_PATH] = "";
    DWORD serial = 0, longest = 0, flags = 0;
    if (!GetVolumeInformationA(argument(c, 0) ? root.c_str() : nullptr, called, sizeof called, &serial, &longest, &flags, kind, sizeof kind)) return finish(c, 0, 8);
    if (argument(c, 3)) M32(argument(c, 3)) = serial;
    if (argument(c, 4)) M32(argument(c, 4)) = longest;
    if (argument(c, 5)) M32(argument(c, 5)) = flags;
    auto give = [](const char *text, uint32_t out, uint32_t room) { return !out || (letters(text) <= room && put_wide(text, out, room) < room); };
    const bool good = give(called, name, name_room) && give(kind, system, system_room);
    if (!good) SetLastError(ERROR_MORE_DATA);
    finish(c, good, 8);
}
void bridge_EnumDisplayDevicesW(Cpu *c)
{
    enum : uint32_t { STRING = 68, STATE = 324, ID = 328, KEY = 584, WHOLE = 840 }; // Windows 2000 added the last two
    const std::string device = ansi_text(argument(c, 0));
    const uint32_t out = argument(c, 2), size = out ? M32(out) : 0;
    DISPLAY_DEVICEA found = {};
    found.cb = sizeof found;
    if (size < ID || !EnumDisplayDevicesA(argument(c, 0) ? device.c_str() : nullptr, argument(c, 1), &found, argument(c, 3))) return finish(c, 0, 4);
    put_wide(found.DeviceName, out + 4, 32), put_wide(found.DeviceString, out + STRING, 128);
    M32(out + STATE) = found.StateFlags;
    if (size >= WHOLE) put_wide(found.DeviceID, out + ID, 128), put_wide(found.DeviceKey, out + KEY, 128);
    finish(c, 1, 4);
}
template <bool Wide> void user_profile(Cpu *c)
{
    const uint32_t out = argument(c, 1), room = argument(c, 2);
    char path[MAX_PATH] = "";
    if (!room) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 3);
    if (SHGetFolderPathA(nullptr, CSIDL_PROFILE, nullptr, 0, path) != S_OK) return SetLastError(ERROR_PATH_NOT_FOUND), finish(c, 0, 3);
    const uint32_t size = Wide ? letters(path) : static_cast<uint32_t>(std::strlen(path) + 1), had = M32(room);
    M32(room) = size;
    if (!out || had < size) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 3);
    if (Wide) put_wide(path, out, size);
    else std::memcpy(&M8(out), path, size);
    finish(c, 1, 3);
}
void bridge_SHParseDisplayName(Cpu *c)
{
    enum : uint32_t { SFGAO_FOLDER_ = 0x20000000, SFGAO_FILESYSTEM_ = 0x40000000 };
    const std::string path = ansi_text(argument(c, 0));
    const uint32_t out = argument(c, 2), wanted = argument(c, 3), told = argument(c, 4);
    if (!out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 5);
    M32(out) = 0;
    if (told) M32(told) = 0;
    const DWORD kind = path.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesA(path.c_str());
    if (kind == INVALID_FILE_ATTRIBUTES) return finish(c, NO_FILE, 5);
    if (!(M32(out) = path_as_list(path.c_str()))) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 5);
    if (told) M32(told) = wanted & (SFGAO_FILESYSTEM_ | (kind & FILE_ATTRIBUTE_DIRECTORY ? SFGAO_FOLDER_ : 0u));
    finish(c, 0, 5);
}
// A list of rights is not made, and none is read or written: the error is the answer, and no place for a result holds one.
template <size_t First, size_t Last, size_t Arguments> void no_rights(Cpu *c)
{
    kit_absent("rights of files", RIGHTS);
    for (size_t i = First; i <= Last; ++i) if (argument(c, i)) M32(argument(c, i)) = 0;
    finish(c, ERROR_NOT_SUPPORTED, Arguments);
}
template <uint32_t Result, size_t Out, size_t Arguments> void no_film(Cpu *c)
{
    kit_absent("a film to write", WRITTEN);
    if (argument(c, Out)) M32(argument(c, Out)) = 0;
    finish(c, Result, Arguments);
}

} // namespace

BRIDGE_TABLE(guest_bridge_newer_calls) {
    {"CreateSemaphoreExA", create_semaphore_ex<false>}, {"CreateSemaphoreExW", create_semaphore_ex<true>}, OWN(GetUserDefaultLocaleName),
    OWN(GetVolumeInformationW), OWN(EnumDisplayDevicesW), {"GetUserProfileDirectoryA", user_profile<false>}, {"GetUserProfileDirectoryW", user_profile<true>}, OWN(SHParseDisplayName),
    ABSENT(FindFirstVolumeA, 2, -1, ERROR_NO_MORE_FILES, VOLUME), ABSENT(FindFirstVolumeW, 2, -1, ERROR_NO_MORE_FILES, VOLUME), ABSENT(FindNextVolumeA, 3, 0, ERROR_NO_MORE_FILES, VOLUME),
    ABSENT(FindNextVolumeW, 3, 0, ERROR_NO_MORE_FILES, VOLUME), ABSENT(FindVolumeClose, 1, 0, ERROR_INVALID_HANDLE, VOLUME),
    {"GetSecurityInfo", no_rights<3, 7, 8>}, {"GetNamedSecurityInfoA", no_rights<3, 7, 8>}, {"GetNamedSecurityInfoW", no_rights<3, 7, 8>}, {"SetEntriesInAclA", no_rights<3, 3, 4>}, {"SetEntriesInAclW", no_rights<3, 3, 4>},
    {"SetSecurityInfo", answer<ERROR_NOT_SUPPORTED, 7>}, {"SetNamedSecurityInfoA", answer<ERROR_NOT_SUPPORTED, 7>}, {"SetNamedSecurityInfoW", answer<ERROR_NOT_SUPPORTED, 7>},
    {"ExtEscape", answer<0, 6>}, // the screen knows none of them
    {"AVIFileInit", answer<0, 0>}, {"AVIFileExit", answer<0, 0>}, {"AVIFileOpenA", no_film<AVIERR_UNSUPPORTED, 0, 4>}, {"AVIFileOpenW", no_film<AVIERR_UNSUPPORTED, 0, 4>}, {"AVIFileRelease", answer<0, 1>},
    {"AVIFileCreateStreamA", no_film<AVIERR_BADHANDLE, 1, 3>}, {"AVIFileCreateStreamW", no_film<AVIERR_BADHANDLE, 1, 3>}, {"AVIMakeCompressedStream", no_film<AVIERR_UNSUPPORTED, 0, 4>}, {"AVISaveOptions", answer<0, 5>},
    {"AVIStreamSetFormat", answer<AVIERR_BADHANDLE, 4>}, {"AVIStreamWrite", answer<AVIERR_BADHANDLE, 8>}, {"AVIStreamRelease", answer<0, 1>},
    {nullptr, nullptr},
};
