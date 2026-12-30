// A compute shader of model 5 that D3DCompile makes from its text. Its threads write to memory that they share, and read what the
// others wrote.
#pragma once
API int __stdcall D3DCompile(const char *, uptr, const char *, const void *, void *, const char *, const char *, u32, u32, void **, void **);

static void sharing()
{
    static const char text[] = "groupshared uint all[8]; groupshared uint total; RWStructuredBuffer<uint> o;\n"
        "[numthreads(8, 1, 1)] void main(uint i : SV_GroupIndex, uint3 id : SV_DispatchThreadID)\n{\n"
        "if (i == 0) total = 0; all[i] = id.x * id.x; GroupMemoryBarrierWithGroupSync();\n"
        "InterlockedAdd(total, all[i]); GroupMemoryBarrierWithGroupSync(); o[id.x] = all[7 - i] * 1000 + total; }";
    const Parameter parameter = {4, {}, 0}; // the address of a buffer to write to
    const RootDesc desc = {1, &parameter, 0, nullptr, 0};
    void *code = nullptr, *errors = nullptr, *blob = nullptr, *root = nullptr, *state = nullptr;
    say("a shader from text", D3DCompile(text, sizeof text - 1, (const char *)1 /* a name nobody reads */, nullptr, nullptr, "main", "cs_5_0", 0, 0, &code, &errors) == 0 && code && !errors);
    if (!code) return;
    say("a root signature with an address", D3D12SerializeRootSignature(&desc, 1, &blob, nullptr) == 0 && root_of(blob, &root) == 0);
    const ComputeDesc pipeline = {root, {call<3, const void *>(code), call<4, uptr>(code)}, 0, {nullptr, 0}, 0};
    say("a pipeline with shared memory", call<11>(device, &pipeline, &IID_State, &state) == 0 && state);
    void *out = make_buffer(1, 64, nullptr, 4), *down = make_buffer(READBACK, 64);
    call<29, void>(list, root);
    call<25, void>(list, state);
    call<41, void>(list, 0u, call<11, u64>(out));
    // the number of groups lies in a buffer
    struct Indirect { u32 type, more[3]; } const dispatch = {2, {}};
    struct { u32 stride, count; const Indirect *arguments; u32 node; } const shape = {12, 1, &dispatch, 0};
    void *signature = nullptr, *numbers = make_buffer(UPLOAD, 64);
    u32 *groups = nullptr;
    ID(IID_Signature, 0xc36a797c, 0xec80, 0x4f0a, 0x89, 0x85, 0xa7, 0xb2, 0x47, 0x50, 0x82, 0xd1);
    say("the shape of numbers in a buffer", call<41>(device, &shape, (void *)nullptr, &IID_Signature, &signature) == 0 && signature && call<8>(numbers, 0u, (void *)nullptr, &groups) == 0);
    groups[4] = 2, groups[5] = groups[6] = 1;
    call<59, void>(list, signature, 1u, numbers, 16ull, (void *)nullptr, 0ull);
    change(out, UNORDERED, COPY_FROM);
    call<15, void>(list, down, 0ull, out, 0ull, 64ull);
    run();
    u32 *got = nullptr;
    call<8>(down, 0u, (void *)nullptr, &got);
    bool right = got != nullptr;
    for (u32 i = 0; right && i < 16; ++i) { // two groups: the squares of 0 to 7 make 140, those of 8 to 15 make 1100
        const u32 other = i < 8 ? 7 - i : 23 - i;
        right = got[i] == other * other * 1000 + (i < 8 ? 140 : 1100);
    }
    say("each thread read what another wrote", right);
    say("let go", !release(signature) && !release(numbers) && !release(out) && !release(down) && !release(state) && !release(root) && !release(code));
}
