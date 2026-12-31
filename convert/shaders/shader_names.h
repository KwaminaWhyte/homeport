// The instructions and registers of Direct3D 9's shader models, for the assembler and for the way back.
#ifndef CONVERT_SHADER_NAMES_H
#define CONVERT_SHADER_NAMES_H

#include <cstdint>

namespace shader_names {

/* Models as major << 8 | minor: 2_x, 2_a and 2_b are 2.1, and the models in software are 2.255 and 3.255. */
struct Instruction {
    const char *name;
    uint16_t code;
    int8_t results, sources;
    uint16_t vertex, vertex_last, pixel, pixel_last; // 0: not for these shaders
    uint8_t control;
};
constexpr uint16_t ANY = 0xffff;
inline const Instruction INSTRUCTIONS[] = {
    {"nop", 0, 0, 0, 0x100, ANY, 0x100, ANY, 0}, {"mov", 1, 1, 1, 0x100, ANY, 0x100, ANY, 0}, {"add", 2, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"sub", 3, 1, 2, 0x100, ANY, 0x100, ANY, 0}, {"mad", 4, 1, 3, 0x100, ANY, 0x100, ANY, 0}, {"mul", 5, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"rcp", 6, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"rsq", 7, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"dp3", 8, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"dp4", 9, 1, 2, 0x100, ANY, 0x102, ANY, 0}, {"min", 10, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"max", 11, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"slt", 12, 1, 2, 0x100, ANY, 0, 0, 0}, {"sge", 13, 1, 2, 0x100, ANY, 0, 0, 0}, {"exp", 14, 1, 1, 0x100, ANY, 0x200, ANY, 0},
    {"log", 15, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"lit", 16, 1, 1, 0x100, ANY, 0, 0, 0}, {"dst", 17, 1, 2, 0x100, ANY, 0, 0, 0},
    {"lrp", 18, 1, 3, 0x200, ANY, 0x100, ANY, 0}, {"frc", 19, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"m4x4", 20, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"m4x3", 21, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"m3x4", 22, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"m3x3", 23, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"m3x2", 24, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"call", 25, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"callnz", 26, 0, 2, 0x200, ANY, 0x201, ANY, 0},
    {"loop", 27, 0, 2, 0x200, ANY, 0x300, ANY, 0}, {"ret", 28, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"endloop", 29, 0, 0, 0x200, ANY, 0x300, ANY, 0},
    {"label", 30, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"pow", 32, 1, 2, 0x200, ANY, 0x200, ANY, 0}, {"crs", 33, 1, 2, 0x200, ANY, 0x200, ANY, 0},
    {"sgn", 34, 1, 3, 0x200, ANY, 0, 0, 0}, {"abs", 35, 1, 1, 0x200, ANY, 0x200, ANY, 0},
    {"nrm", 36, 1, 1, 0x200, ANY, 0x200, ANY, 0}, {"sincos", 37, 1, 3, 0x200, 0x2ff, 0x200, 0x2ff, 0}, {"sincos", 37, 1, 1, 0x300, ANY, 0x300, ANY, 0},
    {"rep", 38, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"endrep", 39, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"if", 40, 0, 1, 0x200, ANY, 0x201, ANY, 0},
    {"else", 42, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"endif", 43, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"break", 44, 0, 0, 0x201, ANY, 0x201, ANY, 0},
    {"mova", 46, 1, 1, 0x200, ANY, 0, 0, 0}, {"texcoord", 64, 1, 0, 0, 0, 0x100, 0x103, 0}, {"texcrd", 64, 1, 1, 0, 0, 0x104, 0x104, 0},
    {"texkill", 65, 1, 0, 0, 0, 0x100, ANY, 0}, {"tex", 66, 1, 0, 0, 0, 0x100, 0x103, 0}, {"texld", 66, 1, 1, 0, 0, 0x104, 0x104, 0},
    {"texld", 66, 1, 2, 0, 0, 0x200, ANY, 0}, {"texldp", 66, 1, 2, 0, 0, 0x200, ANY, 1}, {"texldb", 66, 1, 2, 0, 0, 0x200, ANY, 2},
    {"texbem", 67, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texbeml", 68, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texreg2ar", 69, 1, 1, 0, 0, 0x100, 0x103, 0},
    {"texreg2gb", 70, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x2pad", 71, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x2tex", 72, 1, 1, 0, 0, 0x100, 0x103, 0},
    {"texm3x3pad", 73, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x3tex", 74, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x3spec", 76, 1, 2, 0, 0, 0x100, 0x103, 0},
    {"texm3x3vspec", 77, 1, 1, 0, 0, 0x100, 0x103, 0}, {"expp", 78, 1, 1, 0x100, ANY, 0, 0, 0}, {"logp", 79, 1, 1, 0x100, ANY, 0, 0, 0},
    {"cnd", 80, 1, 3, 0, 0, 0x100, 0x104, 0}, {"texreg2rgb", 82, 1, 1, 0, 0, 0x102, 0x103, 0}, {"texdp3tex", 83, 1, 1, 0, 0, 0x102, 0x103, 0},
    {"texm3x2depth", 84, 1, 1, 0, 0, 0x103, 0x103, 0}, {"texdp3", 85, 1, 1, 0, 0, 0x102, 0x103, 0}, {"texm3x3", 86, 1, 1, 0, 0, 0x102, 0x103, 0},
    {"texdepth", 87, 1, 0, 0, 0, 0x104, 0x104, 0}, {"cmp", 88, 1, 3, 0, 0, 0x102, ANY, 0}, {"bem", 89, 1, 2, 0, 0, 0x104, 0x104, 0},
    {"dp2add", 90, 1, 3, 0, 0, 0x200, ANY, 0}, {"dsx", 91, 1, 1, 0, 0, 0x201, ANY, 0}, {"dsy", 92, 1, 1, 0, 0, 0x201, ANY, 0},
    {"texldd", 93, 1, 4, 0, 0, 0x201, ANY, 0}, {"texldl", 95, 1, 2, 0x300, ANY, 0x300, ANY, 0}, {"breakp", 96, 0, 1, 0x201, ANY, 0x201, ANY, 0},
    {"phase", 0xfffd, 0, 0, 0, 0, 0x104, 0x104, 0},
};
/* With a comparison behind the name: if_gt, break_lt, setp_ne. */
inline const Instruction COMPARED[] = {{"if", 41, 0, 2, 0x201, ANY, 0x201, ANY, 0}, {"break", 45, 0, 2, 0x201, ANY, 0x201, ANY, 0}, {"setp", 94, 1, 2, 0x201, ANY, 0x201, ANY, 0}};
inline const char *const COMPARISONS[] = {"", "gt", "eq", "ge", "lt", "ne", "le"};

/* The kinds of registers, by their number in the codes. */
enum Kind { TEMPORARY, INPUT, CONSTANT, ADDRESS, RASTER, COLOR, OUTPUT, WHOLE, TARGET, DEPTH, SAMPLER, CONSTANT_2, CONSTANT_3, CONSTANT_4, TRUTH, LOOP, HALF, MISCELLANEOUS, LABEL, PREDICATE };
enum Use { READ = 1, WRITE = 2 };
struct RegisterName { const char *name; Kind kind; bool counted; int index; uint8_t vertex, pixel; uint16_t first, last; };
inline const RegisterName REGISTERS[] = {
    {"r", TEMPORARY, true, 0, READ | WRITE, READ | WRITE, 0x100, ANY}, {"v", INPUT, true, 0, READ, READ, 0x100, ANY}, {"c", CONSTANT, true, 0, READ, READ, 0x100, ANY},
    {"a", ADDRESS, true, 0, READ | WRITE, 0, 0x100, ANY}, {"t", ADDRESS, true, 0, 0, READ | WRITE, 0x100, 0x2ff}, {"i", WHOLE, true, 0, READ, READ, 0x200, ANY},
    {"b", TRUTH, true, 0, READ, READ, 0x200, ANY}, {"s", SAMPLER, true, 0, READ, READ, 0x200, ANY}, {"l", LABEL, true, 0, READ, READ, 0x200, ANY},
    {"p", PREDICATE, true, 0, READ | WRITE, READ | WRITE, 0x201, ANY}, {"al", LOOP, false, 0, READ, READ, 0x200, ANY},
    {"opos", RASTER, false, 0, WRITE, 0, 0x100, 0x2ff}, {"ofog", RASTER, false, 1, WRITE, 0, 0x100, 0x2ff}, {"opts", RASTER, false, 2, WRITE, 0, 0x100, 0x2ff},
    {"od", COLOR, true, 0, WRITE, 0, 0x100, 0x2ff}, {"ot", OUTPUT, true, 0, WRITE, 0, 0x100, 0x2ff}, {"o", OUTPUT, true, 0, WRITE, 0, 0x300, ANY},
    {"oc", TARGET, true, 0, 0, WRITE, 0x200, ANY}, {"odepth", DEPTH, false, 0, 0, WRITE, 0x200, ANY},
    {"vpos", MISCELLANEOUS, false, 0, 0, READ, 0x300, ANY}, {"vface", MISCELLANEOUS, false, 1, 0, READ, 0x300, ANY},
};
inline const char *const USAGES[] = {"position", "blendweight", "blendindices", "normal", "psize", "texcoord", "tangent", "binormal", "tessfactor", "positiont", "color", "fog", "depth", "sample"};

} // namespace shader_names

#endif
