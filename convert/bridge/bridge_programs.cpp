// Other programs of the game, started and watched by a 32-bit program. What they can and cannot do is in kit/src/platform/posix/processes.c.
#include "bridge_crt.h"
#include "bridge_windows.h"

#include <shellapi.h>

#include "programs.h"

static uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }

static void tell_started(uint32_t out, const PROCESS_INFORMATION &info) // 16 bytes: two handles, two numbers
{
    if (!out) return;
    M32(out) = number_of(info.hProcess), M32(out + 4) = number_of(info.hThread);
    M32(out + 8) = info.dwProcessId, M32(out + 12) = info.dwThreadId;
}

static const HANDLE *handles_of(uint32_t startup, HANDLE out[3]) // what a STARTUPINFO of 68 bytes says about the standard handles
{
    STARTUPINFOA host = {};
    if (!startup) return nullptr;
    host.dwFlags = M32(startup + 44);
    if (host.dwFlags & STARTF_USESTDHANDLES) host.hStdInput = object_of(M32(startup + 56)), host.hStdOutput = object_of(M32(startup + 60)), host.hStdError = object_of(M32(startup + 64));
    return kit_start_handles(&host, out);
}

static void bridge_CreateProcessA(Cpu *c)
{
    PROCESS_INFORMATION info = {};
    STARTUPINFOA startup = {};
    HANDLE standard[3];
    if (handles_of(argument(c, 8), standard)) startup.dwFlags = STARTF_USESTDHANDLES, startup.hStdInput = standard[0], startup.hStdOutput = standard[1], startup.hStdError = standard[2];
    const BOOL started = CreateProcessA(pointer<char>(argument(c, 0)), pointer<char>(argument(c, 1)), nullptr, nullptr, FALSE, argument(c, 5) & ~0x400u,
                                        argument(c, 6) && !(argument(c, 5) & 0x400) ? &M8(argument(c, 6)) : nullptr, pointer<char>(argument(c, 7)), &startup, &info);
    tell_started(argument(c, 9), info);
    finish(c, static_cast<uint32_t>(started), 10);
}
static void bridge_CreateProcessW(Cpu *c)
{
    enum { WIDE_ENVIRONMENT = 0x400 };
    PROCESS_INFORMATION info = {};
    const programs::Start start(pointer<WCHAR>(argument(c, 0)), pointer<WCHAR>(argument(c, 1)), argument(c, 6) ? &M8(argument(c, 6)) : nullptr,
                                argument(c, 5) & WIDE_ENVIRONMENT, pointer<WCHAR>(argument(c, 7)));
    HANDLE standard[3];
    const bool started = start.run(&info, handles_of(argument(c, 8), standard), argument(c, 5) & CREATE_SUSPENDED);
    tell_started(argument(c, 9), info);
    finish(c, started, 10);
}
static void bridge_TerminateProcess(Cpu *c)
{
    if (argument(c, 0) != 0xffffffffu) return finish(c, static_cast<uint32_t>(TerminateProcess(take<HANDLE>(argument(c, 0)), argument(c, 1))), 2);
    std::fflush(nullptr);
    last_words(static_cast<int>(argument(c, 1)));
    ExitProcess(argument(c, 1));
}

template <bool Wide> void shell_execute_ex(Cpu *c) // 60 bytes: size, mask, window, verb, file, parameters, folder, show, result, ..., process
{
    enum : uint32_t { WORKED = 32, KEEP_PROCESS = 0x40 };
    const uint32_t io = argument(c, 0);
    TextOrNumber verb(M32(io + 12), Wide), file(M32(io + 16), Wide), parameters(M32(io + 20), Wide), folder(M32(io + 24), Wide);
    HANDLE process = nullptr;
    const auto result = static_cast<uint32_t>(kit_shell_execute(verb, file, parameters, folder, M32(io + 4) & KEEP_PROCESS ? &process : nullptr));
    M32(io + 32) = result;
    if (M32(io + 4) & KEEP_PROCESS) M32(io + 56) = process ? number_of(process) : 0; // a page or a document is no program of the game
    if (result <= WORKED) SetLastError(result == 5 ? ERROR_ACCESS_DENIED : ERROR_FILE_NOT_FOUND);
    finish(c, result > WORKED, 1);
}

// _spawn* and _exec*: see programs.h. `Words` says that they follow one by one.
template <class T> std::string text_at(uint32_t address) { return address ? programs::utf8(pointer<T>(address)) : ""; }
template <class T, bool Replace, bool Words, bool Environment, bool Around> void spawn(Cpu *c)
{
    programs::Spawn next;
    int i = 0;
    if (!Replace) next.mode = static_cast<int>(argument(c, i++));
    next.around = Around;
    next.file = text_at<T>(argument(c, i++));
    uint32_t environment = 0;
    if (Words) {
        for (; argument(c, i); ++i) next.word(text_at<T>(argument(c, i)));
        if (Environment) environment = argument(c, i + 1);
    } else {
        for (uint32_t list = argument(c, i); list && M32(list); list += 4) next.word(text_at<T>(M32(list)));
        if (Environment) environment = argument(c, i + 1);
    }
    for (; environment && M32(environment); environment += 4) next.entry(text_at<T>(M32(environment)));
    HANDLE process = nullptr;
    int error = 0;
    if (!next.run(&process, &error, [] { std::fflush(nullptr), last_words(0), ExitProcess(0); })) return *crt_errno() = error, crt_finish(c, ~0u);
    if (next.mode != programs::Spawn::WAIT) return crt_finish(c, process ? number_of(process) : 0);
    windows("WaitForSingleObject", {number_of(process), INFINITE}); // the program's other threads go on
    DWORD code = 0;
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    crt_finish(c, code);
}
#define SPAWN(form, words, environment, around) \
    {"_spawn" form, spawn<char, false, words, environment, around>}, {"_wspawn" form, spawn<WCHAR, false, words, environment, around>}, \
    {"_exec" form, spawn<char, true, words, environment, around>}, {"_wexec" form, spawn<WCHAR, true, words, environment, around>}

BRIDGE_TABLE(guest_bridge_programs) {
    OWN(CreateProcessA), OWN(CreateProcessW), OWN(TerminateProcess), CALL(OpenProcess), CALL(GetProcessId), CALL(WaitForInputIdle), CALL(WinExec),
    {"ShellExecuteExA", shell_execute_ex<false>}, {"ShellExecuteExW", shell_execute_ex<true>},
    SPAWN("l", true, false, false), SPAWN("le", true, true, false), SPAWN("lp", true, false, true), SPAWN("lpe", true, true, true),
    SPAWN("v", false, false, false), SPAWN("ve", false, true, false), SPAWN("vp", false, false, true), SPAWN("vpe", false, true, true), {nullptr, nullptr},
};
