// The #defines and #includes that a 64-bit program gives with a shader's text.
#ifndef CONVERT_HLSL_INCLUDES64_H
#define CONVERT_HLSL_INCLUDES64_H

#include "bridge64.h"
#include "hlsl_includes.h"

struct Macro { const char *name, *value; };
// The program's ID3DInclude: a table with Open and Close, and nothing before them. 1 stands for Windows' own, which reads files.
class Included {
  public:
    explicit Included(uint64_t object) : object_(object > 1 ? object : 0) {}
    explicit operator bool() const { return object_ != 0; }
    bool valid() const { return M64(object_) != 0; }
    bool open(bool system, const std::string &name, const void *parent, std::string &text, const void *&data) const
    {
        const char *found = nullptr;
        UINT size = 0;
        const uint64_t arguments[] = {object_, system, reinterpret_cast<uint64_t>(name.c_str()), reinterpret_cast<uint64_t>(parent), reinterpret_cast<uint64_t>(&found), reinterpret_cast<uint64_t>(&size)};
        if (static_cast<HRESULT>(guest_callback64(M64(M64(object_)), arguments, 6).whole) < 0) return false;
        if (found) text.assign(found, size);
        return data = found, true;
    }
    void close(const void *data) const
    {
        const uint64_t arguments[] = {object_, reinterpret_cast<uint64_t>(data)};
        guest_callback64(M64(M64(object_) + 8), arguments, 2);
    }

  private:
    uint64_t object_;
};
// `whole`: what the program is told that the first text is, when it is asked for what that includes.
inline bool expanded(std::string &out, const std::string &source, const Macro *macros, uint64_t include, const std::string &folder, std::string &error, const void *whole = nullptr)
{
    std::string text;
    for (; macros && macros->name; ++macros) text += std::string("#define ") + macros->name + " " + (macros->value ? macros->value : "1") + "\n";
    text += "#line 1\n";
    std::set<std::string> known;
    return expand_includes(out, text + source, Included(include), whole, folder, 0, known, error);
}

#endif
