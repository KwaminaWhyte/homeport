// A small HLSL compiler for the Direct3D 9 shader models older games compile at run time.
#ifndef CONVERT_HLSL_COMPILE_H
#define CONVERT_HLSL_COMPILE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Compiles one entry point from HLSL source to Direct3D 9 shader bytecode (vs_3_0, vs_2_0, ps_3_0 or ps_2_0).
bool hlsl_compile(const char *source, size_t size, const char *entry, const char *profile,
    std::vector<uint32_t> &code, std::string &error);

// The same for models 4 and 5 (vs_4_0, ps_5_0, cs_5_0, ...): the file with its signatures and the names of its constants, as D3DCompile gives it.
bool hlsl_compile10(const std::string &source, const char *entry, const char *profile, std::vector<uint8_t> &shader, std::string &error);
// For any of these targets, with the flags of D3DCompile that say how matrices lie.
bool hlsl_compile_any(const std::string &source, const char *entry, const char *profile, uint32_t flags, std::vector<uint8_t> &shader, std::string &error);

#endif
