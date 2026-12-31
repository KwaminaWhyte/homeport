// Other programs of the game, started and watched by a 64-bit program. What they can and cannot do is in kit/src/platform/posix/processes.c.
#include "crt64.h"
#include "threads64.h"

#include <shellapi.h>

#include "programs.h"

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

const HANDLE *handles_to_give64(const void *startup, HANDLE out[3], std::vector<HANDLE> &made); // bridge64_kernel.cpp
struct Given { // the standard handles for the next program
    explicit Given(const void *startup) : all(handles_to_give64(startup, room, made)) {}
    ~Given() { const DWORD error = GetLastError(); for (HANDLE one : made) CloseHandle(one); SetLastError(error); }
    HANDLE room[3];
    std::vector<HANDLE> made;
    const HANDLE *all;
};
static BOOL own_CreateProcessA(const char *application, char *command, void *, void *, BOOL, DWORD flags, void *environment, const char *folder, const void *startup, PROCESS_INFORMATION *info)
{
    const Given given(startup);
    STARTUPINFOA standard = {};
    if (given.all) standard.dwFlags = STARTF_USESTDHANDLES, standard.hStdInput = given.all[0], standard.hStdOutput = given.all[1], standard.hStdError = given.all[2];
    return CreateProcessA(application, command, nullptr, nullptr, FALSE, flags, environment, folder, &standard, info);
}
static BOOL own_CreateProcessW(const WCHAR *application, WCHAR *command, void *, void *, BOOL, DWORD flags, void *environment, const WCHAR *folder, const void *startup, PROCESS_INFORMATION *info)
{
    enum { WIDE_ENVIRONMENT = 0x400 };
    if (!info) return fails(ERROR_INVALID_PARAMETER);
    const Given given(startup);
    return programs::Start(application, command, environment, flags & WIDE_ENVIRONMENT, folder).run(info, given.all, flags & CREATE_SUSPENDED);
}
static BOOL own_TerminateProcess(HANDLE process, DWORD code)
{
    if (process != GetCurrentProcess()) return TerminateProcess(process, code);
    std::fflush(nullptr);
    last_words(static_cast<int>(code));
    ExitProcess(static_cast<UINT>(code));
}

struct ShellRun { DWORD size, flags; HWND window; const void *verb, *file, *parameters, *folder; int show; HINSTANCE instance; void *list, *type; HKEY key; DWORD hot_key; HANDLE icon, process; };
static_assert(sizeof(ShellRun) == 112, "SHELLEXECUTEINFO of a 64-bit program");
template <class T> std::string page_text(const void *text) // as the kit's A calls want it
{
    if constexpr (sizeof(T) == 1) return static_cast<const char *>(text);
    const std::string whole = programs::utf8(static_cast<const WCHAR *>(text));
    std::string own(whole.size() * 2 + 1, 0);
    return rr95_program_text(whole.c_str(), &own[0], own.size()) ? std::string(own.c_str()) : whole;
}
template <class T> BOOL shell_execute_ex(ShellRun *run)
{
    enum { WORKED = 32, KEEP_PROCESS = 0x40 };
    if (!run || run->size < sizeof *run) return fails(ERROR_INVALID_PARAMETER);
    std::string texts[4];
    const char *plain[4];
    const void *const given[] = {run->verb, run->file, run->parameters, run->folder};
    for (int i = 0; i < 4; ++i) plain[i] = given[i] ? (texts[i] = page_text<T>(given[i])).c_str() : nullptr;
    HANDLE process = nullptr;
    const int result = kit_shell_execute(plain[0], plain[1], plain[2], plain[3], run->flags & KEEP_PROCESS ? &process : nullptr);
    run->instance = reinterpret_cast<HINSTANCE>(static_cast<uintptr_t>(result));
    if (run->flags & KEEP_PROCESS) run->process = process; // a page or a document is no program of the game
    return result > WORKED ? TRUE : fails(result == 5 ? ERROR_ACCESS_DENIED : ERROR_FILE_NOT_FOUND);
}
static BOOL own_ShellExecuteExW(ShellRun *run) { return shell_execute_ex<WCHAR>(run); }
static BOOL own_ShellExecuteExA(ShellRun *run) { return shell_execute_ex<char>(run); }

// _spawn* and _exec*: see programs.h. `Words` says that they follow one by one.
template <class T, bool Replace, bool Words, bool Environment, bool Around> void spawn(Cpu64 *c)
{
    const uint64_t first[] = {c->rcx, c->rdx, c->r8, c->r9};
    const int at = Replace ? 0 : 1;
    const auto text = [](const void *address) { return address ? programs::utf8(static_cast<const T *>(address)) : std::string(); };
    programs::Spawn next;
    if (!Replace) next.mode = static_cast<int>(c->rcx);
    next.around = Around;
    next.file = text(reinterpret_cast<const void *>(first[at]));
    const void *const *environment = nullptr;
    if (Words) {
        auto word = reinterpret_cast<const void *const *>(rest64(c, static_cast<size_t>(at) + 1));
        for (; *word; ++word) next.word(text(*word));
        if (Environment) environment = static_cast<const void *const *>(word[1]);
    } else {
        for (auto list = reinterpret_cast<const void *const *>(first[at + 1]); list && *list; ++list) next.word(text(*list));
        if (Environment) environment = reinterpret_cast<const void *const *>(first[at + 2]);
    }
    for (; environment && *environment; ++environment) next.entry(text(*environment));
    HANDLE process = nullptr;
    int error = 0;
    if (!next.run(&process, &error, [] { std::fflush(nullptr), last_words(0), ExitProcess(0); })) return *crt_errno64() = error, finish64(c, ~0ull);
    if (next.mode != programs::Spawn::WAIT) return finish64(c, reinterpret_cast<uint64_t>(process));
    guest_wait([process] { return WaitForSingleObject(process, 0) != WAIT_TIMEOUT; }, INFINITE, {nullptr, 0, 0, process}); // the program's other threads go on
    DWORD code = 0;
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    finish64(c, static_cast<uint64_t>(static_cast<int64_t>(static_cast<int>(code))));
}
template <class T, bool Replace, bool Words, bool Environment, bool Around> Bridge64 entry(const char *name)
    { return {name, raw64<&spawn<T, Replace, Words, Environment, Around>>, reinterpret_cast<const void *>(&spawn<T, Replace, Words, Environment, Around>)}; }
#define SPAWN64(form, words, environment, around) \
    entry<char, false, words, environment, around>("_spawn" form), entry<WCHAR, false, words, environment, around>("_wspawn" form), \
    entry<char, true, words, environment, around>("_exec" form), entry<WCHAR, true, words, environment, around>("_wexec" form)

BRIDGE_TABLE64(guest_programs64) {
    OWN64(CreateProcessA), OWN64(CreateProcessW), OWN64(TerminateProcess), OWN64(ShellExecuteExW), OWN64(ShellExecuteExA),
    SPAWN64("l", true, false, false), SPAWN64("le", true, true, false), SPAWN64("lp", true, false, true), SPAWN64("lpe", true, true, true),
    SPAWN64("v", false, false, false), SPAWN64("ve", false, true, false), SPAWN64("vp", false, false, true), SPAWN64("vpe", false, true, true),
    {nullptr, nullptr, nullptr},
};
