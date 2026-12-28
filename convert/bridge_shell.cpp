// Shell calls: command line splitting, shell folders and icons.
#include "bridge.h"

#include <shlobj.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

static bool guest_trace()
{
    static const bool on = std::getenv("GUEST_TRACE") != nullptr;
    return on;
}
static void log_unimplemented(const char *name, const char *why)
{
    if (guest_trace()) std::fprintf(stderr, "%s: %s\n", name, why);
}

static bool command_space(uint16_t ch)
{
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' || ch == '\f';
}

// Microsoft's CommandLineToArgvW rules: the first argument is the program name, later ones
// use backslashes before quotes as escapes.
static std::vector<std::vector<uint16_t>> split_command_line(const uint16_t *line)
{
    std::vector<std::vector<uint16_t>> args;
    const uint16_t *p = line;
    while (true) {
        while (*p && command_space(*p)) ++p;
        if (!*p) break;
        std::vector<uint16_t> arg;
        if (args.empty()) {
            if (*p == '"') {
                ++p;
                while (*p && *p != '"') arg.push_back(*p++);
                if (*p == '"') ++p;
            } else {
                while (*p && !command_space(*p)) arg.push_back(*p++);
            }
        } else {
            bool quoted = false;
            while (*p) {
                if (*p == '\\') {
                    const uint16_t *run = p;
                    while (*p == '\\') ++p;
                    size_t count = static_cast<size_t>(p - run);
                    if (*p == '"') {
                        arg.insert(arg.end(), count / 2, static_cast<uint16_t>('\\'));
                        if (count % 2) {
                            arg.push_back('"');
                            ++p;
                        } else {
                            quoted = !quoted;
                            ++p;
                        }
                    } else {
                        arg.insert(arg.end(), count, static_cast<uint16_t>('\\'));
                    }
                } else if (*p == '"') {
                    if (quoted && p[1] == '"') {
                        arg.push_back('"');
                        p += 2;
                    } else {
                        quoted = !quoted;
                        ++p;
                    }
                } else if (!quoted && command_space(*p)) {
                    break;
                } else {
                    arg.push_back(*p++);
                }
            }
        }
        args.push_back(std::move(arg));
        if (!*p) break;
    }
    return args;
}

static void bridge_CommandLineToArgvW(Cpu *c)
{
    uint32_t line = argument(c, 0), argc = argument(c, 1);
    if (!line) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 2);
    }
    auto args = split_command_line(pointer<uint16_t>(line));
    size_t total = 4 * (args.size() + 1);
    for (const auto &arg : args) total += (arg.size() + 1) * 2;
    uint32_t block = guest_alloc(static_cast<uint32_t>(total));
    if (!block) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return finish(c, 0, 2);
    }
    uint32_t at = block + static_cast<uint32_t>(4 * (args.size() + 1));
    for (size_t i = 0; i < args.size(); ++i) {
        M32(block + static_cast<uint32_t>(i * 4)) = at;
        for (uint16_t ch : args[i]) {
            M16(at) = ch;
            at += 2;
        }
        M16(at) = 0;
        at += 2;
    }
    M32(block + static_cast<uint32_t>(args.size() * 4)) = 0;
    if (argc) M32(argc) = static_cast<uint32_t>(args.size());
    finish(c, block, 2);
}

static void bridge_ExtractIconA(Cpu *c)
{
    log_unimplemented("ExtractIconA", "icons cannot be extracted from files");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 3);
}

/* SHGetKnownFolderPath gives the guest its own buffer: the kit allocates with CoTaskMemAlloc in the
 * host heap, which a 32-bit pointer could not address, so the string is copied into a tracked guest
 * block (freed by the guest's bridged CoTaskMemFree) and the host copy is freed. */
static void bridge_SHGetKnownFolderPath(Cpu *c)
{
    uint32_t id = argument(c, 0), out = argument(c, 3);
    if (!out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
    LPWSTR host_path = nullptr;
    REFKNOWNFOLDERID rfid = id ? pointer<const KNOWNFOLDERID>(id) : nullptr;
    HRESULT result = SHGetKnownFolderPath(rfid, argument(c, 1), nullptr /* the kit has one user */, &host_path);
    if (FAILED(result) || !host_path) {
        if (host_path) CoTaskMemFree(host_path);
        M32(out) = 0;
        finish(c, static_cast<uint32_t>(result ? result : E_FAIL), 4);
        return;
    }
    size_t length = 0;
    {
        /* A volatile scan: clang would turn about otherwise into the Mac's 4-byte wcslen for wchar_t. */
        const volatile WCHAR *text = host_path;
        while (text[length]) ++length;
    }
    uint32_t block = guest_task_alloc(static_cast<uint32_t>((length + 1) * 2));
    if (!block) {
        CoTaskMemFree(host_path);
        M32(out) = 0;
        return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 4);
    }
    for (size_t i = 0; i <= length; ++i) M16(block + static_cast<uint32_t>(i * 2)) = static_cast<uint16_t>(host_path[i]);
    CoTaskMemFree(host_path);
    M32(out) = block;
    finish(c, static_cast<uint32_t>(S_OK), 4);
}

static void bridge_SHGetPathFromIDListA(Cpu *c)
{
    log_unimplemented("SHGetPathFromIDListA", "shell item lists (PIDLs) are not implemented");
    BOOL ok = SHGetPathFromIDListA(argument(c, 0) ? pointer<const ITEMIDLIST>(argument(c, 0)) : nullptr,
                                   argument(c, 1) ? pointer<char>(argument(c, 1)) : nullptr);
    finish(c, static_cast<uint32_t>(ok), 2);
}

static void bridge_SHGetPathFromIDListW(Cpu *c)
{
    log_unimplemented("SHGetPathFromIDListW", "shell item lists (PIDLs) are not implemented");
    BOOL ok = SHGetPathFromIDListW(argument(c, 0) ? pointer<const ITEMIDLIST>(argument(c, 0)) : nullptr,
                                   argument(c, 1) ? pointer<WCHAR>(argument(c, 1)) : nullptr);
    finish(c, static_cast<uint32_t>(ok), 2);
}

BRIDGE_TABLE(guest_bridge_shell) {
    OWN(CommandLineToArgvW), CALL(SHGetSpecialFolderPathA), CALL(SHGetSpecialFolderPathW),
    CALL(SHCreateDirectoryExA), CALL(SHCreateDirectoryExW), OWN(ExtractIconA),
    OWN(SHGetKnownFolderPath), OWN(SHGetPathFromIDListA), OWN(SHGetPathFromIDListW), {nullptr, nullptr},
};
