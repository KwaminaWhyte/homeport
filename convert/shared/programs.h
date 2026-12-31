// Starting other programs of the game (kit/src/platform/posix/processes.h), for the 32-bit and the 64-bit bridge: wide texts, and
// _spawn and _exec of Microsoft's C library.
#ifndef CONVERT_PROGRAMS_H
#define CONVERT_PROGRAMS_H

#include <windows.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kit/src/platform/posix/processes.h"

namespace programs {

inline std::string utf8(const WCHAR *text, int count = -1)
{
    if (!text) return {};
    std::string out(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, text, count, nullptr, 0, nullptr, nullptr)), 0);
    if (!out.empty()) WideCharToMultiByte(CP_UTF8, 0, text, count, &out[0], static_cast<int>(out.size()), nullptr, nullptr);
    while (!out.empty() && !out.back()) out.pop_back();
    return out;
}
inline std::string utf8(const char *text) // of an A call
{
    if (!text) return {};
    std::vector<WCHAR> wide(std::strlen(text) + 1);
    MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), static_cast<int>(wide.size()));
    return utf8(wide.data());
}

// The texts of a CreateProcessW. Null stays null.
struct Start {
    Start(const WCHAR *application, const WCHAR *command, const void *environment, bool wide, const WCHAR *folder)
        : texts{utf8(application), utf8(command), utf8(folder)}, given{application != nullptr, command != nullptr, folder != nullptr, environment != nullptr}
    {
        if (!environment) return;
        if (wide) for (auto at = static_cast<const WCHAR *>(environment); *at;) {
            const std::string entry = utf8(at);
            entries.append(entry.c_str(), entry.size() + 1);
            while (*at++) {}
        }
        else for (auto at = static_cast<const char *>(environment); *at; at += std::strlen(at) + 1) {
            const std::string entry = utf8(at);
            entries.append(entry.c_str(), entry.size() + 1);
        }
        entries += '\0';
    }
    bool run(PROCESS_INFORMATION *info, const HANDLE *standard = nullptr, bool suspended = false) const // see kit_start_handles
    {
        const KitStart start = {given[0] ? texts[0].c_str() : nullptr, given[1] ? texts[1].c_str() : nullptr, given[3] ? entries.c_str() : nullptr, given[2] ? texts[2].c_str() : nullptr, standard, suspended};
        return kit_process_start(&start, info);
    }
    std::string texts[3], entries;
    bool given[4];
};

inline int errno_of(DWORD error) { return error == ERROR_FILE_NOT_FOUND || error == ERROR_DIRECTORY ? ENOENT : error == ERROR_NO_SYSTEM_RESOURCES ? EAGAIN : ENOEXEC; }

// The names of the C library say what follows the program's name: l the words one by one, v a list of them; e an environment; p looks
// for the program in the PATH as well, which here is its own folder. The words are joined as they are, as Microsoft's library does.
struct Spawn {
    enum { WAIT = 0, REPLACE = 2, DETACH = 4 };
    int mode = REPLACE;
    bool around = false; // the p
    std::string file, command, environment; // UTF-8
    void word(const std::string &text) { command += command.empty() ? text : " " + text; }
    void entry(const std::string &text) { environment.append(text.c_str(), text.size() + 1); }

    // False with *error. A program that takes this one's place ends it here, as on Windows: `leave` is what exit does.
    template <class Leave> bool run(HANDLE *process, int *error, Leave leave)
    {
        PROCESS_INFORMATION info;
        const size_t name = file.find_last_of("\\/:") + 1;
        const std::string plain = file.find('.', name) == std::string::npos ? file + ".exe" : file;
        const std::string entries = environment.empty() ? "" : environment + '\0';
        bool started = false;
        if (around && !name) { // looked for as the first word of a command, and then given its own words
            char own[MAX_PATH * 4];
            const DWORD length = GetModuleFileNameA(nullptr, own, sizeof own);
            const std::string path = utf8(std::string(own, length).c_str());
            started = go(path.substr(0, path.find_last_of('\\') + 1) + plain, entries, &info);
        }
        if (!started && !go(plain, entries, &info)) return *error = errno_of(GetLastError()), false;
        CloseHandle(info.hThread);
        if (mode == REPLACE) leave();
        if (mode == DETACH) CloseHandle(info.hProcess), info.hProcess = nullptr;
        return *process = info.hProcess, true;
    }

private:
    bool go(const std::string &path, const std::string &entries, PROCESS_INFORMATION *info) const
    {
        const KitStart start = {path.c_str(), command.c_str(), entries.empty() ? nullptr : entries.c_str(), nullptr, nullptr, false};
        return kit_process_start(&start, info);
    }
};

} // namespace programs

#endif
