// A small HLSL compiler for the Direct3D 9 shader models older games compile at run time.
#ifndef CONVERT_HLSL_COMPILE_H
#define CONVERT_HLSL_COMPILE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Compiles one entry point from HLSL source to Direct3D 9 shader bytecode (vs_3_0, ps_3_0 or ps_2_0).
bool hlsl_compile(const char *source, size_t size, const char *entry, const char *profile,
    std::vector<uint32_t> &code, std::string &error);

#endif
