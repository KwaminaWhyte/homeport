// The converter's assembler of Direct3D 9 shaders, checked without a window: codes worked out by hand from Microsoft's description of
// them, and what a shader works out.
#include "shader_assembler.h"
#include "shader_disassembler.h"
#include "shader_values.h"

#include <cstdio>

static int failures;
static void say(const char *what, bool right) { if (!right) fprintf(stderr, "wrong: %s\n", what), ++failures; }

static void codes(const char *what, const char *text, const std::vector<uint32_t> &expected)
{
    std::vector<uint32_t> code;
    std::string error;
    const bool made = shader_assemble(text, code, error);
    say(what, made && code == expected);
    if (!made) fprintf(stderr, "  %s\n", error.c_str());
    else if (code != expected) for (uint32_t word : code) fprintf(stderr, "  %08x\n", word);
    // And back: the text of these codes makes the same codes again.
    std::vector<uint32_t> again;
    std::string back;
    const bool taken_apart = shader_disassemble(code.data(), code.size(), false, "back", back);
    if (taken_apart && shader_assemble(back, again, error) && again == code) return;
    fprintf(stderr, "wrong: %s, taken apart\n%s%s\n", what, back.c_str(), error.c_str()), ++failures;
}
static void refused(const char *text, const char *expected)
{
    std::vector<uint32_t> code;
    std::string error;
    const bool made = shader_assemble(text, code, error);
    say(text, !made && code.empty() && error.find(expected) != std::string::npos);
    if (made || error.find(expected) == std::string::npos) fprintf(stderr, "  it says: %s\n", error.c_str());
}
static ShaderValues::Four value(const char *text, uint32_t kind, std::map<uint32_t, ShaderValues::Four> before = {})
{
    std::vector<uint32_t> code;
    std::string error;
    ShaderValues run;
    run.registers = before;
    if (!shader_assemble(text, code, error) || !run.run(code)) fprintf(stderr, "wrong: %s%s\n", error.c_str(), run.trouble.c_str()), ++failures;
    return run.registers[ShaderValues::place(kind, 0)];
}

int main()
{
    // Model 1: an instruction does not say how long it is, and a0.x needs no code of its own.
    codes("vs_1_1", "vs.1.1 ; the model\ndcl_position v0\ndcl_texcoord1 v3\ndef c4, 1, -0.5, 2.0f, 1e-1\nmov a0.x, v3.x\nm4x4 oPos, v0, c0\nmad r1.xy, v3, -c[a0.x + 5].wzyx, c4.x\nmov oT1.xy, r1\n",
        {0xfffe0101, 0x1f, 0x80000000, 0x900f0000, 0x1f, 0x80010005, 0x900f0003, 0x51, 0xa00f0004, 0x3f800000, 0xbf000000, 0x40000000, 0x3dcccccd, 1, 0xb0010000, 0x90000003,
         0x14, 0xc00f0000, 0x90e40000, 0xa0e40000, 4, 0x80030001, 0x90e40003, 0xa11b2005, 0xa0000004, 1, 0xe0030001, 0x80e40001, 0xffff});
    codes("ps_1_1", "ps_1_1\ntex t0\nmul_x2_sat r0.rgb, t0_bx2, 1-v0\n+mov r0.a, -t0_bias.a\ncnd r0, r0.a, c0, v1\n",
        {0xffff0101, 0x42, 0xb00f0000, 5, 0x81170000, 0xb4e40000, 0x96e40000, 0x40000001, 0x80080000, 0xb3ff0000, 0x50, 0x800f0000, 0x80ff0000, 0xa0e40000, 0x90e40001, 0xffff});
    codes("ps_1_4", "ps_1_4\ntexcrd r0.rgb, t0_dw.xyw\ntexld r1, t1\nphase\ntexld r2, r0_dz\nadd_d2 r0, r1_x2, -r2\n",
        {0xffff0104, 0x40, 0x80070000, 0xbaf40000, 0x42, 0x800f0001, 0xb0e40001, 0xfffd, 0x42, 0x800f0002, 0x89e40000, 2, 0x8f0f0000, 0x87e40001, 0x81e40002, 0xffff});
    // From model 2 on, bits 24 to 27 are the words behind it, and what stands in [ ] is a code behind its register.
    codes("ps_2_0", "ps_2_0\ndcl t0.xy\ndcl_pp v0\ndcl_2d s0\ntexldp_pp r0, t0, s0\nmov oC0, r0\nmov oDepth, r0.x\ntexkill r0\n",
        {0xffff0200, 0x0200001f, 0x80000000, 0xb0030000, 0x0200001f, 0x80000000, 0x902f0000, 0x0200001f, 0x90000000, 0xa00f0800, 0x03010042, 0x802f0000, 0xb0e40000, 0xa0e40800,
         0x02000001, 0x800f0800, 0x80e40000, 0x02000001, 0x900f0800, 0x80000000, 0x01000041, 0x800f0000, 0xffff});
    codes("vs_2_0", "vs_2_0\ndefi i0, 4, 0x10, -1, 0\ndefb b1, true\nmova a0, v0\nloop aL, i0\nadd r0, r0, c[aL + 2]\nendloop\ncallnz l0, !b1\nmov oPos, c[a0.y]\nret\nlabel l0\nret",
        {0xfffe0200, 0x05000030, 0xf00f0000, 4, 16, 0xffffffff, 0, 0x0200002f, 0xe00f0801, 1, 0x0200002e, 0xb00f0000, 0x90e40000, 0x0200001b, 0xf0e40800, 0xf0e40000,
         0x04000002, 0x800f0000, 0x80e40000, 0xa0e42002, 0xf0e40800, 0x1d, 0x0200001a, 0xa0e41000, 0xede40801, 0x03000001, 0xc00f0000, 0xa0e42000, 0xb0550000, 0x1c, 0x0100001e, 0xa0e41000, 0x1c, 0xffff});
    codes("ps_2_x", "ps_2_x\nsetp_gt p0, r0, c0\n(!p0.x) mov r1, r2\nif_le r0.x, c0.x\nbreak p0.x\nbreak_ne r0.x, r1.x\nendif\nif b0\nelse\nendif",
        {0xffff0201, 0x0301005e, 0xb00f1000, 0x80e40000, 0xa0e40000, 0x13000001, 0x800f0001, 0xbd001000, 0x80e40002, 0x02060029, 0x80000000, 0xa0000000, 0x01000060, 0xb0001000,
         0x0205002d, 0x80000000, 0x80000001, 0x2b, 0x01000028, 0xe0e40800, 0x2a, 0x2b, 0xffff});
    codes("vs_3_0", "vs_3_0\ndcl_position o0\ndcl_color1 o[aL + 3].xyz\n", {0xfffe0300, 0x0200001f, 0x80000000, 0xe00f0000, 0x0300001f, 0x8001000a, 0xe0072003, 0xf0e40800, 0xffff});
    codes("ps_3_0", "ps_3_0\ndcl_texcoord0_centroid v0\ndcl vPos.xy\ndcl vFace\ndcl_volume s3\nmov oC1, -v0_abs.z\ntexldl r0, v0, s3\nsincos r1.xy, vPos.x",
        {0xffff0300, 0x0200001f, 0x80000005, 0x904f0000, 0x0200001f, 0x80000000, 0x90031000, 0x0200001f, 0x80000000, 0x900f1001, 0x0200001f, 0xa0000000, 0xa00f0803,
         0x02000001, 0x800f0801, 0x9caa0000, 0x0300005f, 0x800f0000, 0x90e40000, 0xa0e40803, 0x02000025, 0x80030001, 0x90001000, 0xffff});
    codes("other models", "vs_2_sw\ndef c2049, 0, 0, 0, 0", {0xfffe02ff, 0x05000051, 0xb00f0801, 0, 0, 0, 0, 0xffff});

    codes("names and conditions", "#define MODEL ps_2_0\n#define PLACE c1\n#if 0\nnonsense\n#elif defined(PLACE)\nMODEL // the model\n#else\nmore of it\n#endif\n#ifndef PLACE\nnonsense\n#endif\n/* over\nlines */ mov r0, PLACE.x",
        {0xffff0200, 0x02000001, 0x800f0000, 0xa0000001, 0xffff});
    codes("more than one in a line", "ps_1_1 tex t0 mov r0, t0", {0xffff0101, 0x42, 0xb00f0000, 1, 0x800f0000, 0xb0e40000, 0xffff});
    std::vector<uint32_t> code;
    std::string error;
    say("the zero behind a text", shader_assemble(std::string("vs_1_1\nnop\n\0\0", 13), code, error) && code.size() == 3);

    // Taken apart: names, a page with colours, and what is no shader or does not end.
    shader_assemble("ps_2_0\ndef c0, 0.1, -2, 3e10, 0\ndcl_2d s0\ndcl_pp t0.xy\ntexld_pp r0, t0, s0\nmad_sat r0.xyz, r0, -c0.x, c0.wzyx\nmov oC0, r0", code, error);
    std::string text;
    say("a shader as text", shader_disassemble(code.data(), code.size(), false, nullptr, text) &&
        text == "    ps_2_0\n    def c0, 0.1, -2, 3e+10, 0\n    dcl_2d s0\n    dcl_pp t0.xy\n    texld_pp r0, t0, s0\n    mad_sat r0.xyz, r0, -c0.x, c0.wzyx\n    mov oC0, r0\n\n"
                "// approximately 3 instruction slots used (1 texture, 2 arithmetic)\n");
    say("as a page", shader_disassemble(code.data(), code.size(), true, "a < b", text) && text.find("<pre>") != std::string::npos && text.find("a &lt; b") != std::string::npos);
    for (size_t words = 0; words < code.size(); ++words) say("a shader that does not end", !shader_disassemble(code.data(), words, false, nullptr, text) && text.empty());

    // 1/4 of c1 and 3/4 of c0, then to the power of two: (0.25 * 8 + 0.75 * 4) squared is 25.
    const auto four = value("ps_2_0\ndef c0, 4, 4, 4, 4\ndef c1, 8, 0, 4, 1\ndef c2, 0.25, 2, 0, 0\nlrp r0, c2.x, c1, c0\nmul r0, r0, r0\nmov oC0, r0", 8);
    say("a value", four[0] == 25 && four[1] == 9 && four[2] == 16 && four[3] == 3.25f * 3.25f);
    const auto turns = value("vs_2_x\ndef c0, 1, 2, 0, 0\ndefi i0, 5, 0, 0, 0\nmov r0, c0.z\nrep i0\nadd r0, r0, c0.xyzz\nbreak_ge r0.x, c1.x\nendrep\nmov oPos, r0", 4, {{ShaderValues::place(2, 1), {3, 0, 0, 0}}});
    say("a loop that ends early", turns[0] == 3 && turns[1] == 6);

    refused("#define A 1\n#line 1\nvs_1_1\nmoov r0, r1\n", "(2): error"); // the caller's macros stand before its text
    refused("vs_1_1\n#line 1 \"beside.vsh\"\nmov r0, v0\n#line 3 \"\"\nmoov r0, r1\n", "(3): error");
    refused("vs_1_1\n#if 0\n#line 90\n#endif\nmoov r0, r1\n", "(5): error");
    refused("", "begins with its model");
    refused("mov r0, r1", "begins with one");
    refused("ps_4_0\nmov r0, r1", "ps_4_0");
    refused("ps_1_5\n", "ps_1_5");
    refused("vs_1_1\nmov r0, r1\nmov r0 r1\n", "(3): error: ',' is missing");
    refused("vs_1_1\nmov r0,\n", "too early");
    refused("vs_1_1\nmoov r0, r1", "'moov' is no instruction");
    refused("vs_1_1\ntexld r0, t0, s0", "not an instruction of this shader model");
    refused("ps_1_1\nrcp r0, r1", "not an instruction of this shader model");
    refused("ps_2_0\nmov r0, a0", "'a0' is no register");
    refused("ps_2_0\nmov r0, r1_bx2", "_bx2");
    refused("ps_2_0\nmov_x2 r0, r1", "_x2");
    refused("ps_2_0\nmov c0, r1", "cannot be written");
    refused("ps_2_0\nmov r0, oC0", "cannot be read");
    refused("ps_2_0\nmov r0.yx, r1", "'.yx'");
    refused("ps_2_0\nmov r0, r1.xyzwx", "'.xyzwx'");
    refused("ps_2_0\nmov r, r1", "number of the register is missing");
    refused("ps_2_0\nmov r99999, r1", "no such register");
    refused("ps_2_0\nmov r0, c[a0.x]", "'a0' is no register");
    refused("ps_2_0\ndcl s0", "a sampler is declared with");
    refused("ps_2_0\ndcl_2d t0", "for s registers");
    refused("ps_2_0\ndef c0, 1, 2, 3", "',' is missing");
    refused("vs_2_0\ndefi i0, 1.5, 0, 0, 0", "no whole number");
    refused("vs_1_1\n#if 1\nnop", "without #endif");
    refused("vs_1_1\n#define TWICE(x) x\nnop", "with parameters");
    refused("#define A A\nA", "stands for itself");
    if (failures) fprintf(stderr, "%d failure(s) of the shader assembler\n", failures);
    return failures != 0;
}
