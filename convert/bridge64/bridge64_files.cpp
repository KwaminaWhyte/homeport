// What a 64-bit program asks and changes about an open file by its handle: name, times, size, and that it goes when it is closed.
#include "bridge64.h"
#include "format64.h"

#include <fcntl.h>
#include <unistd.h>

#include <unordered_map>

extern "C" int rr95_file_descriptor(HANDLE handle);
extern "C" bool rr95_windows_path(const char *native, char *out, size_t size);

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

void folder_closed64(HANDLE folder); // bridge64_ntfiles.cpp
std::string open_path64(HANDLE file);
static std::string path_of(HANDLE file) // as Windows writes it; empty when it is no file
{
    char native[1024], path[1024];
    const int number = rr95_file_descriptor(file);
    return number >= 0 && !fcntl(number, F_GETPATH, native) && rr95_windows_path(native, path, sizeof path) ? path : "";
}
std::string open_path64(HANDLE file) { return path_of(file); }
static DWORD own_GetFinalPathNameByHandleW(HANDLE file, WCHAR *out, DWORD room, DWORD)
{
    std::string path = path_of(file);
    if (path.empty()) return static_cast<DWORD>(fails(ERROR_INVALID_HANDLE));
    path.insert(0, "\\\\?\\");
    const std::u16string text = to_wide64(path.data(), path.size());
    if (text.size() >= room) return static_cast<DWORD>(text.size() + 1);
    std::memcpy(out, text.c_str(), (text.size() + 1) * 2);
    return static_cast<DWORD>(text.size());
}

// Files to delete when their handle is closed.
static std::unordered_map<HANDLE, std::string> &going = *new std::unordered_map<HANDLE, std::string>;
static BOOL own_CloseHandle(HANDLE handle)
{
    port_close64(handle);
    folder_closed64(handle);
    auto found = going.find(handle);
    if (found == going.end()) return CloseHandle(handle);
    const std::string path = found->second;
    going.erase(found);
    const BOOL done = CloseHandle(handle);
    if (!DeleteFileA(path.c_str())) RemoveDirectoryA(path.c_str());
    return done;
}

struct Basic { FILETIME made, read, written, changed; DWORD attributes, none; };
struct Standard { int64_t allocated, size; DWORD links; BYTE going, folder; };
struct Tag { DWORD attributes, tag; };
struct Id { uint64_t volume, low, high; };
struct Rename { DWORD how, none; HANDLE folder; DWORD bytes; WCHAR name[1]; };
enum { BASIC = 0, STANDARD = 1, RENAME = 3, DISPOSITION = 4, ALLOCATION = 5, END = 6, TAG = 9, ID = 18, DISPOSITION_MORE = 21, RENAME_MORE = 22 };

static BOOL own_GetFileInformationByHandleEx(HANDLE file, int kind, void *out, DWORD room)
{
    BY_HANDLE_FILE_INFORMATION info;
    const size_t size = kind == BASIC ? sizeof(Basic) : kind == STANDARD ? sizeof(Standard) : kind == TAG ? sizeof(Tag) : kind == ID ? sizeof(Id) : 0;
    if (!size || room < size) return fails(ERROR_INVALID_PARAMETER);
    if (!GetFileInformationByHandle(file, &info)) return FALSE;
    const int64_t length = static_cast<int64_t>(info.nFileSizeHigh) << 32 | info.nFileSizeLow;
    const bool folder = info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
    if (kind == BASIC) *static_cast<Basic *>(out) = {info.ftCreationTime, info.ftLastAccessTime, info.ftLastWriteTime, info.ftLastWriteTime, info.dwFileAttributes, 0};
    else if (kind == STANDARD) *static_cast<Standard *>(out) = {(length + 4095) & ~4095ll, length, info.nNumberOfLinks, going.count(file) != 0, folder};
    else if (kind == TAG) *static_cast<Tag *>(out) = {info.dwFileAttributes, 0};
    else *static_cast<Id *>(out) = {info.dwVolumeSerialNumber, static_cast<uint64_t>(info.nFileIndexHigh) << 32 | info.nFileIndexLow, 0};
    return TRUE;
}
static BOOL own_SetFileInformationByHandle(HANDLE file, int kind, const void *from, DWORD size)
{
    if (kind == BASIC && size >= sizeof(Basic)) {
        const auto times = static_cast<const Basic *>(from);
        auto given = [](const FILETIME &t) { return t.dwLowDateTime || t.dwHighDateTime ? &t : nullptr; };
        return SetFileTime(file, given(times->made), given(times->read), given(times->written));
    }
    if ((kind == RENAME || kind == RENAME_MORE) && size >= sizeof(Rename)) {
        const auto to = static_cast<const Rename *>(from);
        const std::string path = path_of(file);
        if (path.empty()) return fails(ERROR_INVALID_HANDLE);
        const std::string name = to_narrow64(to->name, to->bytes / 2);
        if (!MoveFileExA(path.c_str(), name.c_str(), to->how & 1 ? MOVEFILE_REPLACE_EXISTING : 0)) return FALSE;
        if (auto found = going.find(file); found != going.end()) found->second = name;
        return TRUE;
    }
    if ((kind == DISPOSITION && size) || (kind == DISPOSITION_MORE && size >= 4)) {
        if (!(*static_cast<const BYTE *>(from) & 1)) return going.erase(file), TRUE;
        const std::string path = path_of(file);
        return path.empty() ? fails(ERROR_INVALID_HANDLE) : (going[file] = path, TRUE);
    }
    if (kind == ALLOCATION) return TRUE;
    if (kind == END && size >= 8) return ftruncate(rr95_file_descriptor(file), *static_cast<const int64_t *>(from)) ? fails(ERROR_INVALID_HANDLE) : TRUE;
    return fails(ERROR_INVALID_PARAMETER);
}

BRIDGE_TABLE64(guest_files64) {
    OWN64(CloseHandle), OWN64(GetFinalPathNameByHandleW), OWN64(GetFileInformationByHandleEx), OWN64(SetFileInformationByHandle), {nullptr, nullptr, nullptr},
};
