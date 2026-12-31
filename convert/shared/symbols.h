// dbghelp for both sizes of program: which module an address lies in, which of its exports, and who called whom. There are no symbol
// files here, so names come from the export tables, as they do on Windows without a .pdb, and there are no lines. The numbers are where
// dbghelp.h has its fields, the same for both sizes. bridge_symbols.cpp and bridge64_symbols.cpp say, before they include this:
//   Word, call(function, {arguments})      an address in the program, and a call of one of its functions
//   images()                               the program and its DLLs that run, as Image
//   walk_begins(frame, context), walk_on(frame, context)   one step of a walk through the stack: see StackWalk64
//   text_for(text), release(address)       a copy that the program can read, and its end
#ifndef CONVERT_SYMBOLS_H
#define CONVERT_SYMBOLS_H

namespace symbols {

enum : uint32_t { INVALID_ADDRESS = 487, NO_MODULE = 126, NAME_ONLY = 0x1000, WALKS = 0x5ac };
template <class T> static T &at(uint64_t address) { return *reinterpret_cast<T *>(&M8(static_cast<Word>(address))); }
static uint32_t refuse(uint32_t error) { return SetLastError(error), 0; }

static bool initialized;
static uint32_t options;
static uint32_t SymInitialize(Word, Word, uint32_t) { return std::exchange(initialized, true) ? refuse(ERROR_INVALID_PARAMETER) : 1; }
static uint32_t SymCleanup(Word) { return std::exchange(initialized, false) ? 1 : refuse(ERROR_INVALID_HANDLE); }
static uint32_t SymGetOptions() { return options; }
static uint32_t SymSetOptions(uint32_t next) { return options = next; } // it answers with the new ones
static uint32_t SymRefreshModuleList(Word) { return initialized ? 1 : refuse(ERROR_INVALID_HANDLE); } // it is asked for each time
static uint32_t SymSetSearchPath(Word, Word) { return initialized ? 1 : refuse(ERROR_INVALID_HANDLE); }

static std::string file_of(const std::string &path) { return path.substr(path.find_last_of('\\') + 1); }
static std::string stem_of(const std::string &path) { const std::string file = file_of(path); return file.substr(0, file.find_last_of('.')); }
static bool image_with(uint64_t address, Image &out)
{
    for (const Image &one : images()) if (address >= one.base && address - one.base < one.size) return out = one, true;
    return refuse(NO_MODULE), false;
}
static uint64_t header(const Image &image) { return image.base + at<uint32_t>(image.base + 0x3c); }

struct Symbol { uint64_t address = 0, end = 0; std::string name; };
static bool for_each_export(const Image &image, const std::function<bool(uint64_t, const std::string &)> &tell) // true when it said enough
{
    const uint64_t pe = header(image), base = image.base, entry = pe + (at<uint16_t>(pe + 24) == 0x20b ? 136 : 120);
    const uint32_t first = at<uint32_t>(entry), size = at<uint32_t>(entry + 4);
    if (!first || first >= image.size) return false;
    const uint64_t table = base + first, functions = base + at<uint32_t>(table + 28), names = base + at<uint32_t>(table + 32), numbers = base + at<uint32_t>(table + 36);
    const uint32_t count = std::min(at<uint32_t>(table + 20), 65536u), named = std::min(at<uint32_t>(table + 24), 65536u);
    std::vector<const char *> known(count);
    for (uint32_t i = 0; i < named; ++i) if (const uint16_t which = at<uint16_t>(numbers + i * 2); which < count) known[which] = &at<char>(base + at<uint32_t>(names + i * 4));
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t place = at<uint32_t>(functions + i * 4);
        if (!place || place - first < size) continue; // there is none, or it stands for one of another DLL
        if (tell(base + place, known[i] ? known[i] : "Ordinal" + std::to_string(at<uint32_t>(table + 16) + i))) return true;
    }
    return false;
}
static bool symbol_at(uint64_t address, Image &image, Symbol &out)
{
    if (!initialized) return refuse(ERROR_INVALID_HANDLE);
    if (!image_with(address, image)) return false;
    out.end = image.base + image.size;
    for_each_export(image, [&](uint64_t place, const std::string &name) {
        if (place > address) out.end = std::min(out.end, place);
        else if (place > out.address) out.address = place, out.name = name;
        return false;
    });
    return out.address || refuse(INVALID_ADDRESS);
}

template <class T> static void put_text(uint64_t place, uint32_t room, const std::string &text) // shortened, and always ended
{
    if (!room) return;
    const size_t fits = std::min<size_t>(text.size(), room - 1);
    for (size_t i = 0; i < fits; ++i) at<T>(place + i * sizeof(T)) = static_cast<T>(static_cast<unsigned char>(text[i]));
    at<T>(place + fits * sizeof(T)) = 0;
}
template <class T> static void put_symbol(Word out, const Image &image, const Symbol &found) // SYMBOL_INFO
{
    enum { EXPORT = 0x200, TAG_PUBLIC = 10 };
    std::memset(&at<char>(out + 4), 0, 76); // MaxNameLen stays
    at<uint32_t>(out + 28) = static_cast<uint32_t>(found.end - found.address), at<uint64_t>(out + 32) = image.base, at<uint32_t>(out + 40) = EXPORT;
    at<uint64_t>(out + 56) = found.address, at<uint32_t>(out + 72) = TAG_PUBLIC, at<uint32_t>(out + 76) = static_cast<uint32_t>(found.name.size());
    put_text<T>(out + 84, at<uint32_t>(out + 80), found.name);
}
template <class T> static uint32_t from_address(Word, uint64_t address, Word away, Word out)
{
    Image image;
    Symbol found;
    if (!symbol_at(address, image, found)) return 0;
    if (away) at<uint64_t>(away) = address - found.address;
    return put_symbol<T>(out, image, found), 1;
}
static uint32_t SymFromName(Word, Word name, Word out) // name or module!name
{
    std::string wanted = &at<char>(name), module;
    if (const size_t mark = wanted.find('!'); mark != std::string::npos) module = wanted.substr(0, mark), wanted.erase(0, mark + 1);
    if (!initialized) return refuse(ERROR_INVALID_HANDLE);
    for (const Image &image : images()) {
        if (!module.empty() && strcasecmp(module.c_str(), stem_of(image.path).c_str())) continue;
        Symbol found;
        const bool there = for_each_export(image, [&](uint64_t place, const std::string &its) { return its == wanted ? found.address = found.end = place, found.name = its, true : false; });
        if (there) return put_symbol<char>(out, image, found), 1;
    }
    return refuse(NO_MODULE);
}
static uint32_t SymGetSymFromAddr64(Word, uint64_t address, Word away, Word out) // IMAGEHLP_SYMBOL64
{
    Image image;
    Symbol found;
    if (!symbol_at(address, image, found)) return 0;
    if (away) at<uint64_t>(away) = address - found.address;
    at<uint64_t>(out + 8) = found.address, at<uint32_t>(out + 16) = static_cast<uint32_t>(found.end - found.address), at<uint32_t>(out + 20) = 0;
    return put_text<char>(out + 28, at<uint32_t>(out + 24), found.name), 1;
}
static uint32_t no_line(Word, uint64_t, Word, Word) { return refuse(INVALID_ADDRESS); }

static uint64_t SymGetModuleBase64(Word, uint64_t address)
{
    Image image;
    return image_with(address, image) ? image.base : 0;
}
template <class T> static uint32_t module_info(Word, uint64_t address, Word out) // IMAGEHLP_MODULE64, of which older programs know less
{
    enum { EXPORTS = 4 };
    Image image;
    if (!initialized) return refuse(ERROR_INVALID_HANDLE);
    if (!image_with(address, image)) return 0;
    const uint32_t size = at<uint32_t>(out), names = 36 + 32 * sizeof(T);
    if (size < names + 512 * sizeof(T) || size > 0x1000) return refuse(ERROR_INVALID_PARAMETER);
    const uint64_t pe = header(image);
    std::memset(&at<char>(out + 4), 0, size - 4);
    at<uint64_t>(out + 8) = image.base, at<uint32_t>(out + 16) = image.size, at<uint32_t>(out + 20) = at<uint32_t>(pe + 8), at<uint32_t>(out + 24) = at<uint32_t>(pe + 88);
    at<uint32_t>(out + 32) = EXPORTS;
    put_text<T>(out + 36, 32, stem_of(image.path)), put_text<T>(out + names, 256, file_of(image.path)), put_text<T>(out + names + 256 * sizeof(T), 256, image.path);
    return 1;
}
static uint64_t load_module(Word, Word, Word path, Word, uint64_t base, uint32_t) // the converted ones are known already
{
    if (!initialized) return refuse(ERROR_INVALID_HANDLE);
    for (const Image &image : images()) if (base ? image.base == base : path && !strcasecmp(file_of(image.path).c_str(), file_of(&at<char>(path)).c_str())) return image.base;
    return refuse(ERROR_FILE_NOT_FOUND);
}
static uint32_t SymUnloadModule64(Word, uint64_t) { return 1; }
template <bool WithSize> static uint32_t each_module(Word, Word function, Word context)
{
    for (const Image &image : images()) {
        const Word name = text_for(WithSize ? image.path : stem_of(image.path));
        const uint32_t more = call_with_long(function, name, image.base, WithSize ? std::vector<Word>{image.size, context} : std::vector<Word>{context});
        release(name);
        if (!more) break;
    }
    return 1;
}
static Word ImageNtHeader(Word base) { return base && at<uint16_t>(base) == 0x5a4d ? static_cast<Word>(base + at<uint32_t>(base + 0x3c)) : refuse(ERROR_INVALID_PARAMETER); }

// STACKFRAME64: addresses of 16 bytes for the instruction 0, where it goes back to 16, the frame 32 and the stack 48; four arguments at 88;
// 32 bytes at 128 that belong to whoever walks. The first call describes the frame that it was given.
static uint32_t StackWalk64(uint32_t, Word, Word, Word frame, Word context, Word, Word, Word, Word)
{
    if (!frame) return refuse(ERROR_INVALID_PARAMETER);
    const bool first = at<uint32_t>(frame + 128) != WALKS;
    if (!(first ? walk_begins(frame, context) : walk_on(frame, context))) return 0;
    at<uint32_t>(frame + 128) = WALKS, at<uint32_t>(frame + 124) = 1;
    for (uint32_t i = 0; i < 4; ++i) at<uint32_t>(frame + i * 16 + 12) = 3; // AddrModeFlat
    return 1;
}

// ?name@Inner@Outer@@... says Outer::Inner::name. Without the option for names alone the types would belong to it too: those are not told
// here, and the name goes back as it came, as with one that is no C++ name.
static std::string plain_name(const std::string &name, uint32_t flags)
{
    if (name[0] != '?') {
        const size_t stack = name.find_last_of('@');
        return name[0] == '_' && stack != std::string::npos && stack > 1 ? name.substr(1, stack - 1) : name;
    }
    const size_t end = name.find("@@");
    if (!(flags & NAME_ONLY) || end == std::string::npos || name[1] == '?' || name.find_first_of("?$", 1) < end) return name;
    std::string out;
    for (size_t from = 1; from < end;) {
        const size_t to = std::min(name.find('@', from), end);
        out = name.substr(from, to - from) + (out.empty() ? "" : "::") + out, from = to + 1;
    }
    return out;
}
static uint32_t UnDecorateSymbolName(Word name, Word out, uint32_t room, uint32_t flags)
{
    if (!name || !out || !room) return refuse(ERROR_INVALID_PARAMETER);
    const std::string plain = plain_name(&at<char>(name), flags);
    put_text<char>(out, room, plain);
    return static_cast<uint32_t>(std::min<size_t>(plain.size(), room - 1));
}

// MiniDumpWriteDump stays a failure: the Mac writes its own report of a program that stopped.
static uint32_t MiniDumpWriteDump(Word, uint32_t, Word, uint32_t, Word, Word, Word) { return refuse(ERROR_NOT_SUPPORTED); }

#define SYMBOL_CALLS(X) X(SymInitialize) X(SymCleanup) X(SymGetOptions) X(SymSetOptions) X(SymRefreshModuleList) X(SymSetSearchPath) X(SymFromName) \
    X(SymGetSymFromAddr64) X(SymGetModuleBase64) X(SymUnloadModule64) X(ImageNtHeader) X(StackWalk64) X(UnDecorateSymbolName) X(MiniDumpWriteDump)
#define SYMBOL_CALLS_BY_KIND(X) X("SymInitializeW", SymInitialize) X("SymSetSearchPathW", SymSetSearchPath) X("SymFromAddr", from_address<char>) \
    X("SymFromAddrW", from_address<WCHAR>) X("SymGetLineFromAddr64", no_line) X("SymGetLineFromAddrW64", no_line) X("SymGetModuleInfo64", module_info<char>) \
    X("SymGetModuleInfoW64", module_info<WCHAR>) X("SymLoadModule64", load_module) X("SymEnumerateModules64", each_module<false>) X("EnumerateLoadedModules64", each_module<true>)

} // namespace symbols
#endif
