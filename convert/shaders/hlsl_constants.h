// The constant table of a compiled shader, as D3DXCompileShader gives it, for both bridges.
#ifndef CONVERT_HLSL_CONSTANTS_H
#define CONVERT_HLSL_CONSTANTS_H

#include "hlsl_internal.h"
#include "../../kit/include_d3d9/d3d9.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

inline void table_u16(std::vector<BYTE> &b, size_t at, unsigned v) { b[at] = BYTE(v); b[at + 1] = BYTE(v >> 8); }
inline void table_u32(std::vector<BYTE> &b, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; ++i) b[at + size_t(i)] = BYTE(v >> (8 * i));
}

inline std::vector<BYTE> build_constant_table(const std::string &source, const char *entry, const char *profile, DWORD flags, bool &ok)
{
    ok = false;
    struct Entry { std::string name; WORD set, index, count; hlsl::Type type; std::vector<float> first; };
    std::vector<Entry> entries;
    hlsl::Program program;
    uint32_t version = 0;
    try {
        program = hlsl::parse_program(hlsl::preprocess(source));
        hlsl::place_globals(program, entry);
        for (const hlsl::Global &g : program.globals) {
            if (!g.reg_type) continue;
            Entry e = {};
            e.name = g.name;
            e.type = g.type;
            e.set = g.type.kind == hlsl::Type::Sampler ? 3 /* D3DXRS_SAMPLER */ : 2 /* D3DXRS_FLOAT4 */;
            e.index = WORD(g.reg_index);
            e.count = WORD(program.registers(g.type));
            if (!hlsl::first_value(program, g, e.first)) e.first.clear();
            entries.push_back(e);
        }
    } catch (...) {
        return {};
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.set != b.set ? a.set < b.set : a.index < b.index;
    });
    if (!std::strcmp(profile, "vs_2_0")) version = 0xFFFE0200u;
    else if (!std::strcmp(profile, "vs_3_0")) version = 0xFFFE0300u;
    else if (!std::strcmp(profile, "ps_3_0")) version = 0xFFFF0300u;
    else if (!std::strcmp(profile, "ps_2_0")) version = 0xFFFF0200u;
    std::vector<BYTE> out(28 + entries.size() * 20, 0);
    auto add_string = [&](const std::string &text) {
        while (out.size() & 3) out.push_back(0);
        uint32_t offset = static_cast<uint32_t>(out.size());
        out.insert(out.end(), text.begin(), text.end());
        out.push_back(0);
        return offset;
    };
    uint32_t creator = add_string("Porting kit HLSL compiler");
    uint32_t target = add_string(profile);
    // D3DXSHADER_TYPEINFO, and for a struct its D3DXSHADER_STRUCTMEMBERINFO: a name and a type each.
    const auto add_type = [&](const auto &self, const hlsl::Type &t) -> uint32_t {
        std::vector<uint32_t> members;
        if (t.is_struct()) {
            for (const hlsl::Field &f : program.structs.at(t.name).fields) {
                const uint32_t name = add_string(f.name);
                members.push_back(name), members.push_back(self(self, f.type));
            }
        }
        while (out.size() & 3) out.push_back(0);
        const size_t list = out.size(), at = list + 4 * members.size();
        out.resize(at + 16);
        for (size_t i = 0; i < members.size(); ++i) table_u32(out, list + 4 * i, members[i]);
        const bool object = t.is_object(), group = t.is_struct();
        int numbers = t.comps * std::max(t.rows, 1);
        if (group) { // as Direct3D counts it: a row, and all numbers in one
            numbers = 0;
            const auto count = [&](const auto &again, const hlsl::Type &of) -> int {
                int n = of.is_struct() ? 0 : of.comps * std::max(of.rows, 1);
                if (of.is_struct()) for (const hlsl::Field &f : program.structs.at(of.name).fields) n += again(again, f.type);
                return n * std::max(of.elements, 1);
            };
            numbers = count(count, t.element());
        }
        table_u16(out, at, object ? 4 : group ? 5 : t.rows ? 3 /* by columns */ : t.comps == 1 ? 0 : 1); // D3DXPC_...
        table_u16(out, at + 2, object ? 12 : group ? 0 : t.kind == hlsl::Type::Float ? 3 : t.kind == hlsl::Type::Bool ? 1 : 2); // D3DXPT_...
        table_u16(out, at + 4, unsigned(group || object ? 1 : std::max(t.rows, 1)));
        table_u16(out, at + 6, unsigned(group ? numbers : object ? 1 : t.comps));
        table_u16(out, at + 8, unsigned(std::max(t.elements, 1)));
        table_u16(out, at + 10, unsigned(members.size() / 2));
        table_u32(out, at + 12, members.empty() ? 0 : uint32_t(list));
        return uint32_t(at);
    };
    table_u32(out, 0, 28);
    table_u32(out, 4, creator);
    table_u32(out, 8, version);
    table_u32(out, 12, static_cast<uint32_t>(entries.size()));
    table_u32(out, 16, 28);
    table_u32(out, 20, flags);
    table_u32(out, 24, target);
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry &e = entries[i];
        const size_t info = 28 + i * 20;
        const uint32_t name = add_string(e.name), type = add_type(add_type, e.type);
        uint32_t first = 0;
        if (!e.first.empty()) {
            while (out.size() & 3) out.push_back(0);
            first = uint32_t(out.size());
            out.resize(out.size() + 4 * e.first.size());
            std::memcpy(out.data() + first, e.first.data(), 4 * e.first.size());
        }
        table_u32(out, info, name);
        table_u16(out, info + 4, e.set);
        table_u16(out, info + 6, e.index);
        table_u16(out, info + 8, e.count);
        table_u16(out, info + 10, 0);
        table_u32(out, info + 12, type);
        table_u32(out, info + 16, first);
    }
    ok = true;
    return out;
}

// The table as a comment behind the version of the shader: D3DXGetShaderConstantTable looks for it there.
inline void put_constant_table(std::vector<uint32_t> &code, const std::vector<BYTE> &table)
{
    if (code.empty() || table.empty()) return;
    std::vector<uint32_t> comment(2 + (table.size() + 3) / 4);
    if (comment.size() > 0x8000) return; // too long for a comment
    comment[0] = 0xfffe | uint32_t(comment.size() - 1) << 16, comment[1] = 0x42415443; // CTAB
    std::memcpy(&comment[2], table.data(), table.size());
    code.insert(code.begin() + 1, comment.begin(), comment.end());
}

#endif
