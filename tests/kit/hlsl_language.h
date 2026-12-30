// What the small HLSL compiler makes of the language: shaders whose numbers are known. Used by hlsl.cpp.
// Inputs: TEXCOORD0 is (1, 2, 3, 4) and TEXCOORD1 (2, 3, 4, 5); constant n is (n, n + 1/4, n + 1/2, n + 3/4).
#pragma once

static void language()
{
#define SHADER(body) "float4 main(float4 a : TEXCOORD0, float4 b : TEXCOORD1) : COLOR { " body " }"
    // Statements
    does("while", SHADER("float n = 0; while (n * n < 20) n++; return n;"), {5, 5, 5, 5});
    does("do", SHADER("float n = 9; do { n += 1; } while (n < 5); return n;"), {10, 10, 10, 10});
    does("continue and break", SHADER("float s = 0; for (int i = 0; i < 10; ++i) { if (i == 2) continue; if (i == a.w + 1) break; s += i; } return s;"), {8, 8, 8, 8});
    does("continue in a loop that is kept", SHADER("float s = 0, n = 0; while (n < a.w + 2) { n += 1; if (n == 2) continue; s += n; } return s;"), {19, 19, 19, 19});
    does("a loop in a loop, left by a return", SHADER("float n = 0; while (n < 9) { n += 1; float m = 0; while (m < 9) { m += 1; if (n * m == b.w * 3) return float4(n, m, 0, 0); } } return -1;"), {3, 5, 0, 0});
    does("a break leaves one loop", SHADER("float s = 0; for (int i = 0; i < 3; ++i) { for (int j = 0; j < 5; ++j) { if (j > a.y) break; s += 1; } } return s;"), {9, 9, 9, 9});
    does("a counter from outside", SHADER("int i; for (i = 0; i < 7; i += 2) { if (i > a.w - 1) break; } return i;"), {4, 4, 4, 4});
    does("a counter that goes down", SHADER("float s = 0; for (int i = 3; i > 0; --i) s = s * 10 + i; return s;"), {321, 321, 321, 321});
    does("assignments in a row", SHADER("float x, y; float2 z; z = x = y = a.y; y += x *= 3; return float4(x, y, z);"), {6, 8, 2, 2});
    does("two counters", SHADER("float s = 0; int i, j; for (i = 0, j = 9; i < j; i++, j -= 2) s += j; return float4(s, i, j, 0);"), {21, 3, 3, 0});
    does("no turn at all", SHADER("float s = 1; for (int i = 0; i < 0; ++i) s = 5; return s;"), {1, 1, 1, 1});
    does("many turns", SHADER("float s = 0; for (int i = 0; i < 200; ++i) s += a.x; return s;"), {200, 200, 200, 200});
    does("returns on all ways", SHADER("if (a.x > 5) return 1; else if (a.y > 1) { if (a.z > 5) return 2; } else return 3; return 4;"), {4, 4, 4, 4});
    does("hints", SHADER("float s = 0; [unroll] for (int i = 0; i < 2; ++i) s += 1; [branch] if (s > 1) s = 7; return s;"), {7, 7, 7, 7});
    does("names in their blocks", SHADER("float x = 1; { float x = 2; x += 1; } int i = 5; for (int i = 0; i < 2; ++i) x += 1; return float4(x, i, 0, 0);"), {3, 5, 0, 0});

    // Values and types
    does("arrays", SHADER("float2 k[3] = {a.xy, {5, 6}, 7, 8}; k[1].y += 1; return float4(k[0].x, k[1], k[2].y);"), {1, 5, 7, 8});
    does("an index that is found out late", SHADER("float k[4] = {10, 20, 30, 40}; return float4(k[a.y], k[(int)a.x], k[b.x - 2], a[a.z]);"), {30, 20, 10, 4});
    does("writing at such an index", SHADER("float k[4] = {0, 0, 0, 0}; k[a.y] = 5; k[a.x] += 2; float4 v = 0; v[a.z] = 9; return float4(k[0], k[1], k[2], v.w);"), {0, 2, 5, 9});
    does("casts", SHADER("return float4((int)2.75, (int)-2.75, (float2)a.x + (float2)b);"), {2, -2, 3, 4});
    does("whole numbers", SHADER("int i = a.w * 0.7; int j = 7; return float4(i, j / 2, 7 % 4, -7 / 2);"), {2, 3, 3, -3});
    does("truth", SHADER("bool t = a.x; return float4(t, !t, a.x && 0, t || a.y > 9);"), {1, 0, 0, 1});
    does("of two sizes the shorter", SHADER("float2 v = a; float3 w = a.xyz * b; return float4(v, w.yz);"), {1, 2, 6, 12});
    does("a struct in a struct", "struct IN { float4 a : TEXCOORD0; }; struct P { float2 at; float k[2]; }; struct Q { P p; float z; };"
        "Q make(float n) { Q q = (Q)0; q.p.at = n; q.p.k[1] = n * 2; return q; } float4 main(IN i) : COLOR { Q q = make(i.a.z), r = q; r.p.at.y += 1; return float4(r.p.at, r.p.k[1], r.z + q.p.at.y); }", {3, 4, 6, 3});
    does("static const", "static const float2 k[2] = {{1, 2}, {3, 4}}; static const float w = 3 * 2; static float n = 1; void up() { n += w; }"
        "float4 main() : COLOR { up(); up(); float s = 0; for (int i = 0; i < 2; ++i) s += k[i].y; return float4(s, w, n, k[1].x); }", {6, 6, 13, 3});
    does("constants in arrays and structs", "float4 k[3] : register(c4); struct L { float4 at; float3 tint[2]; }; L l[2] : register(c10);"
        "float4 main() : COLOR { return float4(k[2].x, l[1].at.y, l[1].tint[1].x, l[0].tint[0].z); }", {6, 13.25f, 15, 11.5f});
    does("an index that is found out late, of constants", "float4 k[9] : register(c4); float4 main(float4 a : TEXCOORD0) : POSITION { return k[a.y] + k[a.w * 2]; }", {18, 18.5f, 19, 19.5f}, "vs_3_0");
    does("bones", "float4x3 bones[4] : register(c4); float4 main(float4 a : TEXCOORD0) : POSITION { return float4(mul(a, bones[a.y]), a.y); }",
        {4 * 0.f + 105, 4 * 0.f + 115, 125, 2}, "vs_3_0");

    // Matrices: constants 0 to 3 are the columns
    does("the row of a matrix", "float4x4 m : register(c0); float4 main() : COLOR { return m[1]; }", {0.25f, 1.25f, 2.25f, 3.25f});
    does("one number of a matrix", "float4x4 m : register(c0); float4 main() : COLOR { return float4(m._m12, m._12, m[2][3], m._m30_m31.y); }", {2.25f, 1, 3.5f, 1.75f});
    does("a matrix from its numbers", SHADER("float2x3 m = {1, 2, 3, 4, 5, 6}; float3 v = mul(a.xy, m); return float4(v, mul(m, a.xyz).y);"), {9, 12, 15, 32});
    does("matrix by matrix", SHADER("float2x2 m = {1, 2, 3, 4}, n = {0, 1, 1, 1}; float2x2 p = mul(m, n); return float4(p[0], p[1]);"), {2, 3, 4, 7});
    does("numbers of a matrix one by one", SHADER("float2x2 m = {1, 2, 3, 4}; m = m * m + 1; m[1].x = 0; m[a.x][0] += 8; return float4(m[0], m[1]);"), {2, 5, 8, 17});
    does("turned", SHADER("float2x3 m = {1, 2, 3, 4, 5, 6}; m[0] = transpose(m)[0].xyy; float3x2 t = transpose(m); return float4(t[0], t[2]);"), {1, 4, 4, 6});
    does("a part of a matrix", "float4x4 m : register(c0); float4 main(float4 a : TEXCOORD0) : COLOR { return float4(mul(a.xyz, (float3x3)m), determinant(float2x2(1, 2, 3, 4))); }", {2, 8, 14, -2});
    does("a vector shorter than the matrix", "float4x4 m : register(c0); float4 main(float4 a : TEXCOORD0) : COLOR { return mul(a.xyz, m); }", {2, 8, 14, 20});
    // Microsoft documents that a longer vector is cut (warning 3206, WAR_ELT_TRUNCATION), but mul's page asks for equal sizes:
    // that mul cuts too rests on a game, Octodad, whose shaders multiply a float3 by a float4x4.
    does("a vector longer than the matrix", "float3x3 m : register(c0); float4 main(float4 a : TEXCOORD0) : COLOR { return float4(mul(a, m), mul(m, a).x); }", {2, 8, 14, 8});

    // 8 vectors of three and 40 numbers at once: more than 32 registers, unless they share them
    does("many values at once", SHADER("float3 v[8]; float n[40]; int i; for (i = 0; i < 8; i++) v[i] = a.yzx * (a.x + i); for (i = 0; i < 40; i++) n[i] = a.x * i + a.y;"
        "float3 s = 0; float t = 0; for (i = 7; i >= 0; i--) s = s * 0.5 + v[i]; for (i = 39; i >= 0; i--) t = max(t, n[i]) + n[i] * 0.5; return float4(s, t);"), {7.84375f, 11.765625f, 3.921875f, 471});

    // Functions
    does("parameters in and out", "void swap(inout float x, inout float y) { float t = x; x = y; y = t; } float half_of(in float x, out float rest) { rest = x - 1; x *= 0.5; return x; }"
        "float4 main(float4 a : TEXCOORD0) : COLOR { swap(a.x, a.w); float r; float h = half_of(a.w + 5, r); return float4(a.x, a.w, h, r); }", {4, 1, 3, 5});
    does("functions of one name", "float f(float x) { return 1; } float f(float3 x) { return 3; } float f(float x, float y) { return 2; } float f(float4x4 m) { return 4; } float4x4 m;"
        "float4 main(float4 a : TEXCOORD0) : COLOR { int i = 2; return float4(f(i), f(a.xyz), f(a.x, 2), f(a) + f(m)); }", {1, 3, 2, 7});
    does("parameters with a value of their own", "float f(float x, uniform const bool twice = true, float more = 0.5) { return twice ? x * 2 + more : x + more; }"
        "float4 main(float4 a : TEXCOORD0) : COLOR { return float4(f(a.w), f(a.w, false), f(a.w, true, 1), 0); }", {8.5f, 4.5f, 9, 0});
    does("a struct without a name", "uniform extern struct { float2 x; float y; } k : register(c4); struct S { float z; } s; float4 main() : COLOR { struct S t; t.z = 1; return float4(k.x, k.y, t.z); }", {4, 4.25f, 5, 1});
    does("one variable in and out", "float f(float x, out float y) { y = 9; return x; } float4 main(float4 a : TEXCOORD0) : COLOR { float v = a.y; float w = v + f(v, v); return float4(v, w, 0, 0); }", {9, 4, 0, 0});
    does("said before it is written", "float twice(float x); float4 main(float4 a : TEXCOORD0) : COLOR { return twice(a.y); } float twice(float x) { return x * 2; }", {4, 4, 4, 4});
    does("an input that is written to", "float4 main(float4 a : TEXCOORD0) : COLOR { a.xy = sign(a.xy - 1.5); return a; }", {-1, 1, 3, 4});
    does("uniform parameters", "float4 main(float4 a : TEXCOORD0, uniform float4 k : register(c7), uniform const float2 n) : COLOR { return a + float4(k.xy, n); }", {8, 9.25f, 3, 4.25f});
    does("asin, acos, atan, atan2", SHADER("return float4(asin(a.x * 0.5), acos(-0.25 * a.y), atan(-a.z), atan2(-a.x, -a.y));"), {0.5235988f, 2.0943951f, -1.2490458f, -2.6779450f});
    does("atan2 on the axes", SHADER("float z = a.x - 1; return float4(atan2(a.x, z), atan2(-a.x, z), atan2(z, -a.x), atan2(z, a.x));"), {1.5707963f, -1.5707963f, 3.1415927f, 0});
    does("sin, cos, tan, sincos", SHADER("float s, c; sincos(a.x, s, c); return float4(sin(a.y), cos(a.z), tan(a.x), s * c);"), {0.9092974f, -0.9899925f, 1.5574077f, 0.4546487f});
    does("exp, exp2, log, log2", SHADER("return float4(exp(a.x), exp2(a.z), log(a.y), log2(a.w * 2));"), {2.7182818f, 8, 0.6931472f, 3});
    does("log10, sqrt, rsqrt, ldexp", SHADER("return float4(log10(a.x * 1000), sqrt(a.w), rsqrt(a.w), ldexp(a.z, a.y));"), {3, 2, 0.5f, 12});
    does("floor, ceil, round, trunc", SHADER("float4 v = a - 2.75; return float4(floor(v.x), ceil(v.x), round(v.z), trunc(v.x));"), {-2, -1, 0, -1});
    does("fmod, modf, step, sign", SHADER("float n; float r = modf(a.y - 4.25, n); return float4(fmod(-a.w - 1, 3), r * 100 + n, step(2, a.y), sign(-a.x));"), {-2, -27, 1, -1});
    does("cross", SHADER("return float4(cross(a.xyz, b.zxy), distance(a.xy, b.yx));"), {2 * 3 - 3 * 2, 3 * 4 - 1 * 3, 1 * 2 - 2 * 4, 2});
    does("reflect and refract", SHADER("float2 n = {0, 1}; return float4(reflect(a.xy, n), refract(float2(0.6, -0.8), n, a.x * 0.5));"), {1, -2, 0.3f, -0.9539392f});
    does("smoothstep, degrees, radians", SHADER("return float4(smoothstep(0, 4, a.x), smoothstep(a.w, 0, a.x), degrees(a.x), radians(a.x * 180));"), {0.15625f, 0.84375f, 57.295780f, 3.1415927f});
    does("any, all, lit, faceforward", SHADER("return float4(any(a.xy - 1), all(a.xy - 1), lit(0.5, 0.5, a.y).z, faceforward(a.x, a.x, a.x));"), {1, 0, 0.25f, -1});
    does("sinh, cosh, tanh, fwidth", SHADER("return float4(sinh(a.x), cosh(a.x), tanh(a.x), fwidth(a.w));"), {1.1752012f, 1.5430806f, 0.7615942f, 0.08f});
    does("what is known is worked out", SHADER("return float4(sin(0.5) + atan2(1, -1), pow(2, 0.5), max(1, 2) * exp2(-1), 1.0 / 4);"), {0.4794255f + 2.3561945f, 1.4142136f, 1, 0.25f});
    does("a flat texture", "sampler2D s : register(s3); float4 main(float4 a : TEXCOORD0) : COLOR { return tex2D(s, a) - tex2Dproj(s, float4(a.xy * 2, 0, 2)) + tex2Dbias(s, a).w; }", {0.9f, 0.9f, 0.9f, 0.9f});
    // The text before it is a program
    does("conditions in the text", "#define A 3\n#define B(x, y) x ## y\n#if A >= 0x3 && !defined(C)\n#define K 1.5f\n#elif 1\n#error no\n#else\n#error neither\n#endif\n#undef A\n#ifndef A\n"
        "float4 main() : COLOR { float B(v, 1) = K; return v1 \\\n * 2; }\n#endif", {3, 3, 3, 3});
    does("an effect's own parts", "texture t < string UIName = \"a; b\"; >; sampler2D s = sampler_state { Texture = <t>; MinFilter = Linear; }; float g < float UIMin = 0; > = 2;"
        "float4 main(float4 a : TEXCOORD0) : COLOR { return a * 2; } technique T { pass P { PixelShader = compile ps_3_0 main(); } }", {2, 4, 6, 8});

    // Refusals, with a message
    const char *no = "float4 main(float4 a : TEXCOORD0) : COLOR { float k[4]; ";
    const std::pair<const char *, const char *> bad[] = {
        {"an index outside", "k[4] = 1; return 0; }"},
        {"too few values", "float4 v = {1, 2}; return v; }"}, {"a longer vector from a shorter", "float4 v = a.xy; return v; }"},
        {"an unknown field", "return a.q; }"}, {"a function without an end", "return 0;"}};
    for (const auto &[name, rest] : bad) {
        const std::string text = std::string(no) + rest;
        invalid(name, text.c_str(), "main", "ps_3_0");
    }
    invalid("a constant that is written", "float4 c; float4 main() : COLOR { c = 1; return c; }", "main", "ps_3_0");
    invalid("a function twice", "float f(float x) { return x; } float f(float y) { return 1; } float4 main() : COLOR { return f(1); }", "main", "ps_3_0");
    invalid("a function that calls itself", "float f(float x) { return f(x); } float4 main() : COLOR { return f(1); }", "main", "ps_3_0");
    invalid("macros without an end", "#define A B B\n#define B C C\n#define C D D\n#define D A A\nfloat4 main() : COLOR { return A; }", "main", "ps_3_0");
#undef SHADER
}
