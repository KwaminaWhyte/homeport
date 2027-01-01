/* Many pixel shaders, each made while a game would load and first drawn later, a picture at a time. How long each of those pictures
 * takes tells whether its pipeline was there. PIPELINES_SEED makes other shaders, which macOS has never seen;
 * PIPELINES_BUSY keeps every core at work meanwhile, and PIPELINES_WAIT is how long the loading screen stays, in milliseconds. */
#include "check.h"

#include <algorithm>
#include <atomic>
#include <stdlib.h>
#include <string.h>
#include <thread>

static DWORD word(float value)
{
    DWORD out;
    memcpy(&out, &value, sizeof out);
    return out;
}

static void pipelines()
{
    enum { SHADERS = 60, STEPS = 40 };
    Rig rig;
    std::atomic<bool> over = false;
    std::vector<std::thread> busy;
    for (unsigned i = 0; getenv("PIPELINES_BUSY") && i < std::thread::hardware_concurrency(); ++i) busy.emplace_back([&over] { while (!over) {} });
    IDirect3DDevice9 *d = rig.device;
    const char *seed = getenv("PIPELINES_SEED");
    const float odd = seed ? (float)atof(seed) / 65536 : 0;
    static const DWORD vertex[] = {0xfffe0200, 0x0200001f, 0x80000000, 0x900f0000, 0x02000001, 0xc00f0000, 0x90e40000, 0x0000ffff}; // mov oPos, v0
    IDirect3DVertexShader9 *place = nullptr;
    IDirect3DPixelShader9 *shaders[SHADERS] = {};
    IDirect3DQuery9 *drawn = nullptr;
    OK(d->CreateVertexShader(vertex, &place));
    OK(d->CreateQuery(D3DQUERYTYPE_EVENT, &drawn));
    for (int i = 0; i < SHADERS; ++i) {
        std::vector<DWORD> code = {0xffff0200, 0x05000051, 0xa00f0000, word((float)i / 255 + odd), word(0), word(1), word(0.5f), // def c0
            0x05000051, 0xa00f0001, word(0), word(0), word(0), word(0), 0x02000001, 0x800f0000, 0xa0e40000};                   // def c1; mov r0, c0
        for (int step = 0; step < STEPS; ++step) code.insert(code.end(), {0x04000004, 0x800f0000, 0x80e40000, 0xa0e40001, 0xa0e40000}); // mad r0, r0, c1, c0
        code.insert(code.end(), {0x02000001, 0x800f0800, 0x80e40000, 0x0000ffff});
        OK(d->CreatePixelShader(code.data(), &shaders[i]));
    }
    Sleep(getenv("PIPELINES_WAIT") ? (DWORD)atoi(getenv("PIPELINES_WAIT")) : 1500); /* the loading screen */

    static const float corners[][4] = {{-1, 1, 0.5f, 1}, {1, 1, 0.5f, 1}, {-1, -1, 0.5f, 1}, {1, -1, 0.5f, 1}};
    OK(d->SetFVF(D3DFVF_XYZW));
    OK(d->SetVertexShader(place));
    std::vector<double> times;
    LARGE_INTEGER second, before, after;
    QueryPerformanceFrequency(&second);
    int wrong = 0;
    for (int i = 0; i < SHADERS; ++i) {
        QueryPerformanceCounter(&before);
        OK(d->BeginScene());
        OK(d->SetPixelShader(shaders[i]));
        OK(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
        OK(d->EndScene());
        drawn->Issue(D3DISSUE_END);
        while (drawn->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE) {}
        QueryPerformanceCounter(&after);
        times.push_back((double)(after.QuadPart - before.QuadPart) * 1000 / (double)second.QuadPart);
        const DWORD found = rig.read().at(32, 32), wanted = (DWORD)i << 16 | 0xff;
        wrong += (found & 0xff) != 0xff || abs((int)(found >> 16) - (int)(wanted >> 16)) > 1 + (int)(odd * 256);
    }
    CHECK(wrong == 0);
    over = true;
    for (std::thread &thread : busy) thread.join();
    std::sort(times.begin(), times.end());
    double all = 0;
    for (const double time : times) all += time;
    printf("%d pictures, each with a new shader: middle %.2f ms, 95th %.2f, worst %.2f, together %.0f\n", SHADERS, times[SHADERS / 2], times[SHADERS * 95 / 100], times.back(), all);
    for (IDirect3DPixelShader9 *shader : shaders) if (shader) shader->Release();
    if (place) place->Release();
    if (drawn) drawn->Release();
}

const Case pipeline_cases[] = {{"pipelines", pipelines}, {nullptr, nullptr}};
