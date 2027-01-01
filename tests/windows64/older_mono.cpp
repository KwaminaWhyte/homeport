// Unity engines before 2021.2 ask Mono for the objects that are in use with one call to begin and one to end, and give it two functions
// to be told when its threads stop and go on (convert/bridge64/bridge64_mono.cpp). older_mono_library.c is such a Mono.
#include "../windows/report.h"

extern "C" __declspec(dllimport) void *__stdcall LoadLibraryA(const char *);
extern "C" __declspec(dllimport) void *__stdcall GetProcAddress(void *, const char *);

static u32 stopped, went_on;
static bool in_turn = true;
static void *found[2], *user;
static void objects(void **list, int count, void *data)
{
    for (int i = 0; i < count && i < 2; ++i) found[i] = list[i];
    user = data, in_turn = in_turn && stopped == went_on + 1;
}
// Another thread may keep the program's lock for a moment when the threads stop: both wait here, as an engine does.
static void stops() { Sleep(1), in_turn = in_turn && stopped == went_on, ++stopped; }
static void starts() { Sleep(1), ++went_on, in_turn = in_turn && stopped == went_on; }

static const char *nothing(const char *) { return nullptr; }

extern "C" void __stdcall start()
{
    void *mono = LoadLibraryA("mono-2.0-bdwgc.dll");
    const auto of = [&](const char *name) { return GetProcAddress(mono, name); };
    const auto begin = (void *(*)(void *, u32, void (*)(void **, int, void *), void *, void (*)(), void (*)()))of("mono_unity_liveness_calculation_begin");
    const auto from_root = (void (*)(void *, void *))of("mono_unity_liveness_calculation_from_root");
    const auto end = (void (*)(void *))of("mono_unity_liveness_calculation_end");
    const auto steps = (const char *(*)(void *))of("mono_class_get_name");
    say("the functions are there", mono && begin && from_root && end && steps);
    say("one that no Mono has is not", !of("mono_no_such_thing"));
    if (!begin || !from_root || !end || !steps) ExitProcess(1);

    int filter = 0, root = 0, data = 0;
    void *state = begin(&filter, 1000, objects, &data, starts, stops);
    say("it is told that the threads stop", state && stopped == 1 && !went_on);
    from_root(&root, state);
    say("the objects come, with the program's own data", found[0] == &root && found[1] == &filter && user == &data);
    say("and it is told of the pause in between", stopped == 2 && went_on == 1);
    end(state);
    say("and that the threads go on", stopped == 2 && went_on == 2 && in_turn);
    ((void (*)(const char *(*)(const char *)))of("mono_set_find_plugin_callback"))(nothing); // this Mono takes no answer for "there is none"
    const char *took = steps(nullptr), *want = "begin 1000 stop start stop calculate end start plugin function ";
    int i = 0;
    while (took[i] && took[i] == want[i]) ++i;
    say("Mono did each step once and in this order", took[i] == want[i]);
    ExitProcess(failures);
}
