// Files by the calls of ntdll that Microsoft documents: NtCreateFile, and NtQueryDirectoryFile, which .NET lists folders with.
#include "bridge64.h"
#include "format64.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>

std::string open_path64(HANDLE file); // bridge64_files.cpp

namespace {

struct Status { union { uint32_t status; void *pointer; }; uint64_t information; };
struct Text { USHORT bytes, room; WCHAR *text; };
struct Named { ULONG size; HANDLE folder; const Text *name; ULONG attributes; void *security, *quality; };

enum : uint32_t {
    GOOD = 0, BUFFER_OVERFLOW = 0x80000005, NO_MORE_FILES = 0x80000006, INVALID_INFO_CLASS = 0xc0000003, LENGTH_MISMATCH = 0xc0000004,
    INVALID_HANDLE = 0xc0000008, INVALID_PARAMETER = 0xc000000d, NO_SUCH_FILE = 0xc000000f, ACCESS_DENIED = 0xc0000022, NAME_NOT_FOUND = 0xc0000034,
    NAME_COLLISION = 0xc0000035, PATH_NOT_FOUND = 0xc000003a, SHARING_VIOLATION = 0xc0000043, IS_A_FOLDER = 0xc00000ba, NOT_A_FOLDER = 0xc0000103, UNSUCCESSFUL = 0xc0000001,
};
struct Pair { uint32_t status; DWORD error; };
constexpr Pair errors[] = {
    {INVALID_HANDLE, ERROR_INVALID_HANDLE}, {INVALID_PARAMETER, ERROR_INVALID_PARAMETER}, {NAME_NOT_FOUND, ERROR_FILE_NOT_FOUND}, {NO_SUCH_FILE, ERROR_FILE_NOT_FOUND},
    {PATH_NOT_FOUND, ERROR_PATH_NOT_FOUND}, {ACCESS_DENIED, ERROR_ACCESS_DENIED}, {IS_A_FOLDER, ERROR_ACCESS_DENIED}, {SHARING_VIOLATION, ERROR_SHARING_VIOLATION},
    {NAME_COLLISION, ERROR_ALREADY_EXISTS}, {NAME_COLLISION, ERROR_FILE_EXISTS}, {NO_MORE_FILES, ERROR_NO_MORE_FILES}, {0xc0000011, ERROR_HANDLE_EOF},
    {NOT_A_FOLDER, 267}, {BUFFER_OVERFLOW, 234}, {LENGTH_MISMATCH, 24}, {INVALID_INFO_CLASS, ERROR_INVALID_PARAMETER}, {UNSUCCESSFUL, 31},
};
uint32_t status_of(DWORD error)
{
    for (const Pair &p : errors) if (p.error == error) return p.status;
    return UNSUCCESSFUL;
}
DWORD own_RtlNtStatusToDosError(uint32_t status)
{
    if (!status) return 0;
    for (const Pair &p : errors) if (p.status == status) return p.error;
    return 317; // ERROR_MR_MID_NOT_FOUND
}

// The folders that are being listed, by their handles.
struct Listing { HANDLE find = nullptr; WIN32_FIND_DATAW next; bool waits = false; };
std::mutex &one = *new std::mutex;
std::unordered_map<HANDLE, Listing> &listings = *new std::unordered_map<HANDLE, Listing>;

// How each kind of entry begins, and where its name is. All but the plain names share their first 64 bytes.
struct Kind { ULONG number, name; };
constexpr Kind kinds[] = {{1, 64}, {2, 68}, {3, 94}, {12, 12}, {37, 104}, {38, 80}};

struct Entry { ULONG next, index; FILETIME made, read, written, changed; int64_t size, allocated; ULONG attributes, name_bytes, extra; };

uint32_t list(HANDLE folder, BYTE *out, ULONG room, ULONG number, bool single, const Text *wanted, bool again, uint64_t *used)
{
    const Kind *kind = std::find_if(std::begin(kinds), std::end(kinds), [&](const Kind &k) { return k.number == number; });
    if (kind == std::end(kinds)) return INVALID_INFO_CLASS;
    if (room < kind->name + 2) return LENGTH_MISMATCH;
    const std::lock_guard<std::mutex> lock(one);
    Listing &listing = listings[folder];
    const bool first = !listing.find || again;
    if (first) {
        if (listing.find) FindClose(listing.find);
        listing = {};
        std::string path = open_path64(folder);
        if (path.empty()) return listings.erase(folder), INVALID_HANDLE;
        path += '\\';
        std::u16string all = to_wide64(path.data(), path.size());
        all += wanted && wanted->bytes ? std::u16string(reinterpret_cast<const char16_t *>(wanted->text), wanted->bytes / 2) : u"*";
        const HANDLE find = FindFirstFileW(reinterpret_cast<const WCHAR *>(all.c_str()), &listing.next);
        if (find == INVALID_HANDLE_VALUE) return listings.erase(folder), GetLastError() == ERROR_FILE_NOT_FOUND ? NO_SUCH_FILE : status_of(GetLastError());
        listing.find = find, listing.waits = true;
    }
    ULONG at = 0, last = 0;
    bool any = false;
    while (listing.waits) {
        const WIN32_FIND_DATAW &found = listing.next;
        ULONG letters = 0;
        while (letters < MAX_PATH && found.cFileName[letters]) ++letters;
        if (at + kind->name + 2 * letters > room) {
            if (any) break;
            return BUFFER_OVERFLOW; // not even one: it stays for the next call
        }
        Entry entry = {};
        entry.made = found.ftCreationTime, entry.read = found.ftLastAccessTime, entry.written = entry.changed = found.ftLastWriteTime;
        entry.size = static_cast<int64_t>(found.nFileSizeHigh) << 32 | found.nFileSizeLow, entry.allocated = (entry.size + 4095) & ~4095ll;
        entry.attributes = found.dwFileAttributes, entry.name_bytes = 2 * letters;
        std::memset(out + at, 0, kind->name);
        if (number == 12) std::memcpy(out + at + 8, &entry.name_bytes, 4);
        else std::memcpy(out + at, &entry, std::min<size_t>(kind->name, 68));
        std::memcpy(out + at + kind->name, found.cFileName, 2 * letters);
        const ULONG step = at - last;
        if (any) std::memcpy(out + last, &step, 4);
        *used = at + kind->name + 2 * letters;
        any = true, last = at, at = static_cast<ULONG>((*used + 7) & ~7ull);
        listing.waits = FindNextFileW(listing.find, &listing.next);
        if (single) break;
    }
    return any ? GOOD : NO_MORE_FILES;
}

uint32_t own_NtQueryDirectoryFile(HANDLE folder, HANDLE event, void *, void *, Status *status, BYTE *out, ULONG room, ULONG number, BYTE single, const Text *wanted, BYTE again)
{
    uint64_t used = 0;
    const uint32_t result = list(folder, out, room, number, single, wanted, again, &used);
    status->pointer = nullptr, status->status = result, status->information = used;
    if (event && !result) SetEvent(event);
    return result;
}

uint32_t own_NtCreateFile(HANDLE *out, DWORD access, const Named *named, Status *status, const int64_t *, ULONG attributes, ULONG share, ULONG how, ULONG options, void *, ULONG)
{
    enum { FOLDER = 1, WRITE_THROUGH = 2, SEQUENTIAL = 4, NOT_A_FOLDER_ASKED = 0x40, RANDOM = 0x800, DELETE_WHEN_CLOSED = 0x1000 };
    enum { SUPERSEDE, OPEN, CREATE, OPEN_IF, OVERWRITE, OVERWRITE_IF };
    auto ends = [&](uint32_t result, uint64_t information) { return status->pointer = nullptr, status->status = result, status->information = information, result; };
    *out = nullptr;
    if (!named || !named->name || how > OVERWRITE_IF) return ends(INVALID_PARAMETER, 0);
    std::u16string path(reinterpret_cast<const char16_t *>(named->name->text), named->name->bytes / 2);
    if (named->folder) {
        const std::string folder = open_path64(named->folder);
        if (folder.empty()) return ends(INVALID_HANDLE, 0);
        path = to_wide64(folder.data(), folder.size()) + (path.empty() ? u"" : u"\\") + path;
    } else if (path.rfind(u"\\??\\UNC\\", 0) == 0) path.replace(0, 7, u"\\");
    else if (path.rfind(u"\\??\\", 0) == 0) path.erase(0, 4);
    const auto name = reinterpret_cast<const WCHAR *>(path.c_str());
    DWORD now = GetFileAttributesW(name);
    const bool there = now != INVALID_FILE_ATTRIBUTES;
    if (there && (options & FOLDER) && !(now & FILE_ATTRIBUTE_DIRECTORY)) return ends(NOT_A_FOLDER, 0);
    if (there && (options & NOT_A_FOLDER_ASKED) && (now & FILE_ATTRIBUTE_DIRECTORY)) return ends(IS_A_FOLDER, 0);
    if (there && how == CREATE) return ends(NAME_COLLISION, 0);
    if (!there && (options & FOLDER) && (how == CREATE || how == OPEN_IF) && !CreateDirectoryW(name, nullptr)) return ends(status_of(GetLastError()), 0);
    const DWORD opening = options & FOLDER ? OPEN_EXISTING : how == OPEN ? OPEN_EXISTING : how == CREATE ? CREATE_NEW : how == OPEN_IF ? OPEN_ALWAYS : how == OVERWRITE ? TRUNCATE_EXISTING : CREATE_ALWAYS;
    DWORD wanted = access & (GENERIC_READ | GENERIC_WRITE | GENERIC_ALL | GENERIC_EXECUTE | DELETE);
    if (access & 0x1) wanted |= GENERIC_READ;          // FILE_READ_DATA, or the names in a folder
    if (!(options & FOLDER) && (access & 0x6)) wanted |= GENERIC_WRITE; // FILE_WRITE_DATA, FILE_APPEND_DATA
    const DWORD flags = (attributes & 0xffff) | FILE_FLAG_BACKUP_SEMANTICS | (options & WRITE_THROUGH ? FILE_FLAG_WRITE_THROUGH : 0) | (options & SEQUENTIAL ? FILE_FLAG_SEQUENTIAL_SCAN : 0) |
                        (options & RANDOM ? FILE_FLAG_RANDOM_ACCESS : 0) | (options & DELETE_WHEN_CLOSED ? FILE_FLAG_DELETE_ON_CLOSE : 0);
    const HANDLE file = CreateFileW(name, wanted, share, nullptr, opening, flags, nullptr);
    if (file == INVALID_HANDLE_VALUE) return ends(status_of(GetLastError()), 0);
    *out = file;
    return ends(GOOD, !there ? 2 : how == SUPERSEDE ? 0 : how >= OVERWRITE ? 3 : 1); // FILE_CREATED, _SUPERSEDED, _OVERWRITTEN, _OPENED
}

}

void folder_closed64(HANDLE folder) // no more of it is wanted
{
    const std::lock_guard<std::mutex> lock(one);
    const auto found = listings.find(folder);
    if (found == listings.end()) return;
    FindClose(found->second.find);
    listings.erase(found);
}

BRIDGE_TABLE64(guest_ntfiles64) {
    OWN64(NtCreateFile), OWN64(NtQueryDirectoryFile), OWN64(RtlNtStatusToDosError), {nullptr, nullptr, nullptr},
};
