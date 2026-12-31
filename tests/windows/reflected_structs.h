// D3DReflect in a 32-bit program: the types in a constant buffer, with the members of a struct. Each call takes off as many
// arguments as it got, also for the first member. For d3d11.cpp.
#pragma once
API u32 __stdcall D3DReflect(const void *, u32, const Guid *, void **);
static bool named(const char *a, const char *b) { while (a && *a && *a == *b) ++a, ++b; return a && *a == *b; }
static __attribute__((always_inline)) u32 stack_now()
{
    u32 at;
    __asm__ volatile("movl %%esp, %0" : "=r"(at));
    return at;
}
template <int Slot, class R, class... A> static __attribute__((noinline)) R level_call(bool &level, void *object, A... arguments)
{
    const u32 before = stack_now();
    const R result = call<Slot, R>(object, arguments...);
    level &= stack_now() == before;
    return result;
}
static void reflected_structs()
{
    static const char text[] = "struct Lamp { float3 way; float power; float4x4 turn; }; cbuffer Room : register(b0) { float4 tint; Lamp lamp; Lamp other; };\n"
                               "float4 main() : SV_Target { return tint * lamp.power + mul(float4(lamp.way, 1), lamp.turn) + other.power; }\n";
    static const Guid IID_REFLECTION = {0x8d536ca1, 0x0cca, 0x4956, {0xa8, 0x37, 0x78, 0x69, 0x63, 0x75, 0x55, 0x84}};
    struct Type { u32 kind, type, rows, columns, elements, members, offset; const char *name; } t = {}, way = {}, power = {}, turn = {};
    void *code = nullptr, *errors = nullptr, *all = nullptr;
    say("a shader with a struct in its constants", D3DCompile(text, sizeof text - 1, nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &code, &errors) == 0 && code);
    if (!code) return;
    say("what is in it", D3DReflect(call<3, void *>(code), call<4>(code), &IID_REFLECTION, &all) == 0 && all);
    release(code);
    if (!all) return;
    bool level = true;
    void *buffer = call<4, void *>(all, 0u), *lamp = call<1, void *>(call<1, void *>(buffer, 1u)), *other = call<1, void *>(call<1, void *>(buffer, 2u)), *tint = call<1, void *>(call<1, void *>(buffer, 0u));
    say("the type of the struct", call<0>(lamp, &t) == 0 && t.kind == 5 && t.members == 3 && !t.offset && named(t.name, "Lamp"));
    void *first = level_call<1, void *>(level, lamp, 0u), *second = level_call<1, void *>(level, lamp, 1u), *third = level_call<2, void *>(level, lamp, "turn");
    say("its members", first && second && third && call<0>(first, &way) == 0 && way.kind == 1 && way.columns == 3 && way.offset == 0 && call<0>(second, &power) == 0 && power.kind == 0 && power.offset == 12
        && call<0>(third, &turn) == 0 && turn.kind == 3 && turn.rows == 4 && turn.columns == 4 && turn.offset == 16);
    say("and their names", named(level_call<3, const char *>(level, lamp, 0u), "way") && named(level_call<3, const char *>(level, lamp, 2u), "turn") && !level_call<3, const char *>(level, lamp, 3u));
    say("types that are the same", level_call<4, u32>(level, lamp, other) == 0 && level_call<4, u32>(level, lamp, tint) == 1 && level_call<9, u32>(level, lamp, lamp) == 0);
    say("no classes and no interfaces", !level_call<5, void *>(level, lamp) && !level_call<6, void *>(level, lamp) && !level_call<7, u32>(level, lamp) && !level_call<8, void *>(level, lamp, 0u) && level_call<10, u32>(level, lamp, other) == 1);
    say("every call leaves the stack level", level);
    release(all);
}
