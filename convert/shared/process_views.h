// What one program sees of others: Toolhelp's snapshots and psapi, for both sizes. A game sees itself and the other programs of the same
// game (kit/src/platform/posix/processes.c), as each .exe is known by its name in the game's folder, and never the Mac's own programs.
// bridge_symbols.cpp and bridge64_symbols.cpp give the same as for symbols.h.
#ifndef CONVERT_PROCESS_VIEWS_H
#define CONVERT_PROCESS_VIEWS_H

namespace views {

using symbols::at, symbols::file_of, symbols::put_text, symbols::refuse;
enum : uint32_t { WIDE = sizeof(Word), NO_MORE = 18, BAD_LENGTH = 24, PARTIAL = 299, PROCESSES = 2, THREADS = 4, MODULES = 8 };
static std::vector<KitProcessSeen> programs()
{
    std::vector<KitProcessSeen> all(32);
    all.resize(static_cast<size_t>(kit_process_list(all.data(), static_cast<int>(all.size()))));
    return all;
}

// -- Snapshots
struct Snapshot { std::vector<KitProcessSeen> programs; std::vector<uint32_t> threads; std::vector<Image> modules; size_t at[3] = {}; };
static std::map<Word, Snapshot> snapshots;
static void closed(Word handle) { snapshots.erase(handle); }
static Word CreateToolhelp32Snapshot(uint32_t flags, uint32_t id)
{
    const bool own = !id || id == GetCurrentProcessId();
    if (flags & MODULES && !own) return refuse(PARTIAL), ~static_cast<Word>(0); // each program's memory is its own
    const Word handle = number(CreateEventA(nullptr, TRUE, FALSE, nullptr)); // something that CloseHandle takes
    Snapshot &taken = snapshots[handle] = {};
    if (flags & PROCESSES) taken.programs = programs();
    if (flags & THREADS) taken.threads = thread_numbers();
    if (flags & MODULES) taken.modules = images();
    return handle;
}
static Snapshot *next_of(Word handle, Word out, uint32_t size, int list, bool first, size_t count)
{
    auto found = snapshots.find(handle);
    if (found == snapshots.end()) return refuse(ERROR_INVALID_HANDLE), nullptr;
    if (!out || at<uint32_t>(out) < size) return refuse(out ? BAD_LENGTH : static_cast<uint32_t>(ERROR_INVALID_PARAMETER)), nullptr;
    if (first) found->second.at[list] = 0;
    if (found->second.at[list] >= count) return refuse(NO_MORE), nullptr;
    std::memset(&at<char>(out + 4), 0, size - 4);
    return &found->second;
}
static size_t count_of(Word handle, int list)
{
    auto found = snapshots.find(handle);
    return found == snapshots.end() ? 0 : list == 0 ? found->second.programs.size() : list == 1 ? found->second.threads.size() : found->second.modules.size();
}
template <class T, bool First> static uint32_t process(Word handle, Word out) // PROCESSENTRY32
{
    constexpr uint32_t threads = WIDE == 8 ? 28 : 20, size = (threads + 16 + 260 * sizeof(T) + WIDE - 1) & ~(WIDE - 1);
    Snapshot *taken = next_of(handle, out, size, 0, First, count_of(handle, 0));
    if (!taken) return 0;
    const KitProcessSeen &seen = taken->programs[taken->at[0]++];
    at<uint32_t>(out + 8) = seen.id, at<uint32_t>(out + threads) = 1, at<uint32_t>(out + threads + 4) = seen.parent, at<uint32_t>(out + threads + 8) = 8;
    return put_text<T>(out + threads + 16, 260, seen.name), 1;
}
template <bool First> static uint32_t thread(Word handle, Word out) // THREADENTRY32
{
    Snapshot *taken = next_of(handle, out, 28, 1, First, count_of(handle, 1));
    if (!taken) return 0;
    at<uint32_t>(out + 8) = taken->threads[taken->at[1]++], at<uint32_t>(out + 12) = GetCurrentProcessId(), at<uint32_t>(out + 16) = 8;
    return 1;
}
template <class T, bool First> static uint32_t module(Word handle, Word out) // MODULEENTRY32
{
    constexpr uint32_t base = WIDE == 8 ? 24 : 20, names = base + 3 * WIDE, size = (names + (256 + 260) * sizeof(T) + WIDE - 1) & ~(WIDE - 1);
    Snapshot *taken = next_of(handle, out, size, 2, First, count_of(handle, 2));
    if (!taken) return 0;
    const Image &image = taken->modules[taken->at[2]++];
    at<uint32_t>(out + 4) = 1, at<uint32_t>(out + 8) = GetCurrentProcessId(), at<uint32_t>(out + 12) = at<uint32_t>(out + 16) = 0xffff;
    at<Word>(out + base) = at<Word>(out + base + 2 * WIDE) = static_cast<Word>(image.base), at<uint32_t>(out + base + WIDE) = image.size;
    return put_text<T>(out + names, 256, file_of(image.path)), put_text<T>(out + names + 256 * sizeof(T), 260, image.path), 1;
}
static uint32_t no_heap(Word, Word) { return refuse(NO_MORE); }

// -- psapi
static uint32_t EnumProcesses(Word out, uint32_t room, Word needs)
{
    if (!out || !needs) return refuse(ERROR_INVALID_PARAMETER);
    uint32_t count = 0;
    for (const KitProcessSeen &seen : programs()) if ((count + 1) * 4 <= room) at<uint32_t>(out + count++ * 4) = seen.id;
    return at<uint32_t>(needs) = count * 4, 1;
}
static uint32_t EnumProcessModules(Word process, Word out, uint32_t room, Word needs)
{
    if (GetProcessId(object(process)) != GetCurrentProcessId()) return refuse(GetProcessId(object(process)) ? PARTIAL : static_cast<uint32_t>(ERROR_INVALID_HANDLE));
    uint32_t count = 0;
    for (const Image &image : images()) {
        if (out && (count + 1) * WIDE <= room) at<Word>(out + count * WIDE) = static_cast<Word>(image.base);
        ++count;
    }
    if (needs) at<uint32_t>(needs) = count * WIDE;
    return 1;
}
static uint32_t EnumProcessModulesEx(Word process, Word out, uint32_t room, Word needs, uint32_t) { return EnumProcessModules(process, out, room, needs); }
static bool image_of(Word process, Word module, Image &out)
{
    if (GetProcessId(object(process)) != GetCurrentProcessId()) {
        char path[1024];
        out = {};
        if (module || !kit_process_file(object(process), path, sizeof path)) return refuse(module ? PARTIAL : static_cast<uint32_t>(ERROR_INVALID_HANDLE));
        return out.path = path, true;
    }
    for (const Image &image : images()) if (!module || image.base == module) return out = image, true;
    return refuse(ERROR_INVALID_HANDLE);
}
static uint32_t GetModuleInformation(Word process, Word module, Word out, uint32_t room) // MODULEINFO
{
    Image image;
    if (!image_of(process, module, image)) return 0;
    if (!out || room < 3 * WIDE) return refuse(ERROR_INSUFFICIENT_BUFFER);
    const uint32_t entry = image.base ? at<uint32_t>(symbols::header(image) + 40) : 0;
    at<Word>(out) = static_cast<Word>(image.base), at<uint32_t>(out + WIDE) = image.size, at<Word>(out + 2 * WIDE) = entry ? static_cast<Word>(image.base + entry) : 0;
    return 1;
}
template <class T, bool Whole> static uint32_t module_name(Word process, Word module, Word out, uint32_t room)
{
    Image image;
    if (!image_of(process, module, image)) return 0;
    if (!out || !room) return refuse(ERROR_INVALID_PARAMETER);
    const std::string text = Whole ? image.path : file_of(image.path);
    if (put_text<T>(out, room, text); text.size() >= room) SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return static_cast<uint32_t>(std::min<size_t>(text.size(), room - 1));
}
static const char DISK[] = "\\Device\\HarddiskVolume1"; // how Windows itself writes C:
template <class T> static uint32_t image_file(Word process, Word out, uint32_t room) // GetProcessImageFileName
{
    Image image;
    if (!image_of(process, 0, image)) return 0;
    const std::string text = image.path.size() > 2 && image.path[1] == ':' ? DISK + image.path.substr(2) : image.path;
    if (!out || room <= text.size()) return refuse(ERROR_INSUFFICIENT_BUFFER);
    return put_text<T>(out, room, text), static_cast<uint32_t>(text.size());
}
template <class T> static uint32_t full_name(Word process, uint32_t as_device, Word out, Word room) // QueryFullProcessImageName
{
    Image image;
    if (!image_of(process, 0, image)) return 0;
    const std::string text = as_device && image.path.size() > 2 && image.path[1] == ':' ? DISK + image.path.substr(2) : image.path;
    if (!out || !room || at<uint32_t>(room) <= text.size()) return refuse(ERROR_INSUFFICIENT_BUFFER);
    return put_text<T>(out, at<uint32_t>(room), text), at<uint32_t>(room) = static_cast<uint32_t>(text.size()), 1;
}

#define VIEW_TWICE(X, name, ...) X(name, __VA_ARGS__) X("K32" name, __VA_ARGS__) // psapi.dll and kernel32.dll
#define VIEW_CALLS(X) X("CreateToolhelp32Snapshot", CreateToolhelp32Snapshot) X("Process32First", process<char, true>) X("Process32Next", process<char, false>) \
    X("Process32FirstW", process<WCHAR, true>) X("Process32NextW", process<WCHAR, false>) X("Thread32First", thread<true>) X("Thread32Next", thread<false>) \
    X("Module32First", module<char, true>) X("Module32Next", module<char, false>) X("Module32FirstW", module<WCHAR, true>) X("Module32NextW", module<WCHAR, false>) \
    X("Heap32ListFirst", no_heap) X("Heap32ListNext", no_heap) VIEW_TWICE(X, "EnumProcesses", EnumProcesses) VIEW_TWICE(X, "EnumProcessModules", EnumProcessModules) \
    VIEW_TWICE(X, "EnumProcessModulesEx", EnumProcessModulesEx) VIEW_TWICE(X, "GetModuleInformation", GetModuleInformation) \
    VIEW_TWICE(X, "GetModuleBaseNameA", module_name<char, false>) VIEW_TWICE(X, "GetModuleBaseNameW", module_name<WCHAR, false>) \
    VIEW_TWICE(X, "GetModuleFileNameExA", module_name<char, true>) VIEW_TWICE(X, "GetModuleFileNameExW", module_name<WCHAR, true>) \
    VIEW_TWICE(X, "GetProcessImageFileNameA", image_file<char>) VIEW_TWICE(X, "GetProcessImageFileNameW", image_file<WCHAR>) \
    X("QueryFullProcessImageNameA", full_name<char>) X("QueryFullProcessImageNameW", full_name<WCHAR>)

} // namespace views
#endif
