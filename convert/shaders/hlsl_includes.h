// #include in a shader's text. A program's own include object is asked for each file; without one, files are read relative to the
// including file's folder and the working directory. Include has open, close, valid and whether there is one; Data is an address.
#ifndef CONVERT_HLSL_INCLUDES_H
#define CONVERT_HLSL_INCLUDES_H

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

inline bool read_open_file(HANDLE file, std::string &out, LONGLONG most = 16 * 1024 * 1024) // and closes it
{
    if (!file || file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= most;
    if (ok) out.resize(static_cast<size_t>(size.QuadPart));
    size_t done = 0;
    while (ok && done < out.size()) {
        DWORD got = 0;
        DWORD ask = static_cast<DWORD>(std::min<size_t>(out.size() - done, 0x100000));
        ok = ReadFile(file, &out[done], ask, &got, nullptr) && got > 0;
        done += got;
    }
    CloseHandle(file);
    return ok;
}
inline bool read_host_bytes(const std::string &path, std::string &out)
{
    return read_open_file(CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr), out);
}

inline std::string dir_of(const std::string &path)
{
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

inline bool read_shader_file(const std::string &name, const std::string &dir, std::string &resolved, std::string &content)
{
    std::vector<std::string> tries;
    if (!dir.empty() && !(name.size() > 1 && name[1] == ':')) tries.push_back(dir + name);
    tries.push_back(name);
    for (const std::string &path : tries)
        if (read_host_bytes(path, content)) { resolved = path; return true; }
    return false;
}

inline bool include_name(const std::string &line, std::string &name, bool &system)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] != '#') return false;
    ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (line.compare(i, 7, "include") != 0) return false;
    i += 7;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size()) return false;
    char open = line[i], close = open == '"' ? '"' : open == '<' ? '>' : 0;
    if (!close) return false;
    size_t end = line.find(close, i + 1);
    if (end == std::string::npos) return false;
    name = line.substr(i + 1, end - i - 1);
    system = open == '<';
    return !name.empty();
}

inline std::string directive_word(const std::string &line)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] != '#') return "";
    ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    size_t start = i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || line[i] == '_')) ++i;
    return line.substr(start, i - start);
}

inline std::string word_rest(const std::string &line)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < line.size() && line[i] == '#') ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || line[i] == '_')) ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    size_t start = i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || (line[i] >= '0' && line[i] <= '9') || line[i] == '_')) ++i;
    return line.substr(start, i - start);
}

template <class Include, class Data>
bool expand_includes(std::string &out, const std::string &text, const Include &include, Data parent, const std::string &dir, int depth,
                     std::set<std::string> &macros, std::string &error, const std::string &file = "")
{
    if (depth > 32) { error = "shader: #include nested too deeply"; return false; }
    struct Cond { bool parent, taken, active; };
    std::vector<Cond> conds;
    bool active = true, in_comment = false;
    size_t at = 0;
    int number = 0;
    while (at < text.size() || (at == text.size() && at == 0)) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        bool last = end == text.size();
        at = last ? text.size() : end + 1;
        bool block_at_start = in_comment;
        ++number;
        for (size_t i = 0; i < line.size();) {
            if (in_comment) {
                if (i + 1 < line.size() && line[i] == '*' && line[i + 1] == '/') { in_comment = false; i += 2; }
                else ++i;
            } else {
                if (i + 1 < line.size() && line[i] == '/' && line[i + 1] == '/') break;
                if (i + 1 < line.size() && line[i] == '/' && line[i + 1] == '*') { in_comment = true; i += 2; }
                else ++i;
            }
        }
        if (!block_at_start) {
            std::string word = directive_word(line);
            if (word == "line") number = std::atoi(word_rest(line).c_str()) - 1; // as for the one that comes after the macros
            if (word == "ifdef" || word == "ifndef") {
                std::string macro = word_rest(line);
                bool defined = macros.count(macro) != 0;
                bool cond = word == "ifdef" ? defined : !defined;
                conds.push_back({active, cond, active && cond});
                active = active && cond;
                out += line; out += '\n';
                continue;
            }
            if (word == "else") {
                if (conds.empty()) { error = "shader: #else without #ifdef"; return false; }
                Cond &c = conds.back();
                c.active = c.parent && !c.taken;
                c.taken = true;
                active = c.active;
                out += line; out += '\n';
                continue;
            }
            if (word == "endif") {
                if (conds.empty()) { error = "shader: #endif without #ifdef"; return false; }
                active = conds.back().parent;
                conds.pop_back();
                out += line; out += '\n';
                continue;
            }
            if (word == "if") {
                std::string rest = line.substr(line.find('#') + 1);
                size_t k = 0;
                while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t')) ++k;
                while (k < rest.size() && ((rest[k] >= 'a' && rest[k] <= 'z') || (rest[k] >= 'A' && rest[k] <= 'Z'))) ++k;
                while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t')) ++k;
                bool cond = !(rest.substr(k).find_first_not_of(" \t\r") == std::string::npos) && rest.substr(k, 1) != "0";
                conds.push_back({active, cond, active && cond});
                active = active && cond;
                out += line; out += '\n';
                continue;
            }
            if (word == "define") {
                if (active) macros.insert(word_rest(line));
                out += line; out += '\n';
                continue;
            }
            if (word == "undef") {
                if (active) macros.erase(word_rest(line));
                out += line; out += '\n';
                continue;
            }
            std::string name;
            bool system = false;
            if (word == "include" && include_name(line, name, system)) {
                if (!active) continue;
                std::string content;
                out += "#line 1 \"" + name + "\"\n"; // for what the compiler says of a mistake
                if (include) {
                    Data data = {};
                    if (!include.valid()) {
                        error = "shader: ID3DXInclude has no Open and Close";
                        return false;
                    }
                    if (!include.open(system, name, parent, content, data)) {
                        error = "shader: ID3DXInclude could not open '" + name + "'";
                        return false;
                    }
                    bool ok = expand_includes(out, content, include, data, dir, depth + 1, macros, error, name);
                    include.close(data);
                    if (!ok) return false;
                } else {
                    std::string resolved;
                    if (!read_shader_file(name, dir, resolved, content)) {
                        error = "shader: could not open include file '" + name + "'";
                        return false;
                    }
                    if (!expand_includes(out, content, include, Data{}, dir_of(resolved), depth + 1, macros, error, name)) return false;
                }
                if (!out.empty() && out.back() != '\n') out += '\n';
                out += "#line " + std::to_string(number + 1) + " \"" + file + "\"\n";
                continue;
            }
        }
        out += line;
        if (!last) out += '\n';
    }
    return true;
}

#endif
