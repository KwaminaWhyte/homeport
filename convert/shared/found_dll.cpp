// A program may unpack a DLL while it runs, under any name, and load it. When that DLL was converted too, its contents tell which
// it is. When not, LoadLibrary fails as it must, for nothing that was not converted ever runs. But a copy is kept with a line about
// it in the game's folder of settings, and Homeport, which tries each new app once, converts it then and tries again.
#include "found_dll.h"
#include "guest_files.h"

#include <windows.h>

#include "../../kit/src/window/kit.h"

#include <CommonCrypto/CommonDigest.h>
#include <sys/stat.h>
#include <unistd.h>

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

#include "../../kit/src/platform/posix/code_page.h"
extern "C" bool rr95_native_path(const char *path, char *out, size_t size);

enum : size_t { LARGEST = 256u << 20, MOST = 32 };

static bool read_whole(const std::string &path, std::vector<unsigned char> &out)
{
    struct stat info;
    if (stat(path.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size < 64 || static_cast<uint64_t>(info.st_size) > LARGEST) return false;
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) return false;
    out.resize(static_cast<size_t>(info.st_size));
    const size_t got = fread(out.data(), 1, out.size(), file);
    fclose(file);
    return got == out.size();
}

static uint32_t number_at(const std::vector<unsigned char> &data, size_t at, size_t bytes)
{
    uint32_t value = 0;
    for (size_t i = 0; i < bytes && at + i < data.size(); ++i) value |= static_cast<uint32_t>(data[at + i]) << 8 * i;
    return value;
}
static bool is_dll(const std::vector<unsigned char> &data, uint16_t machine)
{
    const size_t header = number_at(data, 0x3c, 4);
    return number_at(data, 0, 2) == 0x5a4d && number_at(data, header, 4) == 0x4550 && number_at(data, header + 4, 2) == machine && number_at(data, header + 22, 2) & 0x2000;
}

static std::string beside_program()
{
    char own[MAX_PATH * 4] = "";
    GetModuleFileNameA(nullptr, own, sizeof own);
    const char *slash = kit_last_slash(own, "\\");
    return slash ? std::string(own, static_cast<size_t>(slash + 1 - own)) : "";
}
// Where Windows looks: the place that is named, or beside the program and then in the current folder. ".dll" may be left out.
static std::string file_of(std::string path)
{
    const char *slash = kit_last_slash(path.c_str(), "\\/");
    if (!std::strchr(slash ? slash : path.c_str(), '.')) path += ".dll";
    char native[4096];
    const bool whole = path[0] == '\\' || path[0] == '/' || (path.size() > 1 && path[1] == ':');
    for (const std::string &place : {whole ? path : beside_program() + path, path}) {
        if (rr95_native_path(place.c_str(), native, sizeof native) && !access(native, R_OK)) return native;
    }
    return "";
}

static bool lies_below(const std::string &file, const std::string &folder)
{
    char inner[PATH_MAX], outer[PATH_MAX];
    if (folder.empty() || !realpath(file.c_str(), inner) || !realpath(folder.c_str(), outer)) return false;
    const size_t length = strlen(outer);
    return !strncmp(inner, outer, length) && inner[length] == '/';
}

// The app's own folder of settings, where Homeport's games also have their files.
static std::string settings()
{
    const char *home = getenv("HOME");
    return home && *home ? std::string(home) + "/Library/Application Support/" + kit_program_name : "";
}
// Only what the game brought or wrote itself.
static bool is_the_games(const std::string &file)
{
    char program[4096];
    const char *temporary = getenv("TMPDIR");
    return (rr95_native_path(beside_program().c_str(), program, sizeof program) && lies_below(file, program)) || lies_below(file, settings()) || lies_below(file, temporary && *temporary ? temporary : "/tmp");
}

// Where Homeport looks after a trial. Empty when there is no such place.
static std::string kept()
{
    std::string folder = settings();
    if (folder.empty()) return folder;
    mkdir(folder.c_str(), 0700);
    folder += "/not converted";
    mkdir(folder.c_str(), 0700);
    return folder;
}
extern "C" void guest_dll_stopped(const char *name)
{
    const std::string folder = kept();
    FILE *out = folder.empty() ? nullptr : fopen((folder + "/stopped.txt").c_str(), "w");
    if (!out) return;
    fprintf(out, "%s\n", name);
    fclose(out);
}

// Code that the converter did not find runs step by step, which is slow. With its place Homeport converts it the next time, when the
// program's file has the same bytes there: a program may also write code over its own.
extern "C" void guest_start_unknown(uint32_t address, const unsigned char *code)
{
    const std::string folder = kept();
    FILE *file = folder.empty() ? nullptr : fopen((folder + "/starts.txt").c_str(), "a+");
    if (!file) return;
    char line[64], known[64];
    int length = snprintf(line, sizeof line, "0x%x ", address);
    for (int i = 0; i < 16; ++i) length += snprintf(line + length, sizeof line - static_cast<size_t>(length), "%02x", code[i]);
    strcpy(line + length, "\n");
    bool told = false; // the last time that it was played
    for (rewind(file); !told && fgets(known, sizeof known, file);) told = !strcmp(known, line);
    if (!told) fseek(file, 0, SEEK_END), fputs(line, file);
    fclose(file);
}

extern "C" void guest_program_missing(const char *file, bool listens)
{
    static std::set<std::string> told;
    char whole[PATH_MAX];
    if (!is_the_games(file) || !realpath(file, whole) || strchr(whole, '\n') || told.size() >= MOST || !told.insert(whole).second) return;
    const std::string folder = kept();
    FILE *out = folder.empty() ? nullptr : fopen((folder + "/programs.txt").c_str(), "a");
    if (!out) return;
    // One that listens to the game has nothing to do without it, such as a chess engine. A launcher ends when it has started the game.
    fprintf(out, "%s\t%s\n", listens ? "helper" : "part", whole);
    fclose(out);
}

void guest_level_asked(uint32_t level, bool refused, bool made)
{
    if (made) unlink((settings() + "/not converted/level.txt").c_str());
    if (!refused) return;
    const std::string folder = kept();
    FILE *out = folder.empty() ? nullptr : fopen((folder + "/level.txt").c_str(), "w");
    if (!out) return;
    fprintf(out, "%u_%u\n", level >> 12, level >> 8 & 15);
    fclose(out);
}

static void write_down(const std::string &file, const std::vector<unsigned char> &data, const std::string &hash)
{
    static std::set<std::string> told;
    if (told.size() >= MOST || !told.insert(hash).second) return;
    fprintf(stderr, "converted program: %s is a DLL that was not converted, so it is not loaded. SHA-256 %s\n", file.c_str(), hash.c_str());
    const std::string folder = kept();
    if (folder.empty()) return;
    const std::string copy = folder + "/" + hash + ".dll", unfinished = copy + "-" + std::to_string(getpid());
    if (!access(copy.c_str(), F_OK)) return;
    FILE *out = fopen(unfinished.c_str(), "wb");
    if (!out) return;
    const bool whole = fwrite(data.data(), 1, data.size(), out) == data.size();
    if (fclose(out) || !whole || rename(unfinished.c_str(), copy.c_str())) return void(unlink(unfinished.c_str()));
    if (FILE *list = fopen((folder + "/list.txt").c_str(), "a")) {
        fprintf(list, "%s %s\n", hash.c_str(), file.c_str());
        fclose(list);
    }
}

int guest_dll_in_file(const std::string &path, uint16_t machine)
{
    std::vector<unsigned char> data;
    const std::string file = path.empty() ? "" : file_of(path);
    if (file.empty() || !read_whole(file, data)) return -1;
    unsigned char hash[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data.data(), static_cast<CC_LONG>(data.size()), hash);
    std::string text;
    for (unsigned char byte : hash) text += "0123456789abcdef"[byte >> 4], text += "0123456789abcdef"[byte & 15];
    for (const GuestFile *known = guest_files; known->sha256; ++known) if (text == known->sha256) return static_cast<int>(known->module);
    if (is_dll(data, machine) && is_the_games(file)) write_down(file, data, text);
    return -1;
}
