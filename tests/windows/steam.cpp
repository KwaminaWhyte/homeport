// A program that asks for Steam where there is none: no start succeeds, nobody is signed in, and what it keeps of the client stays empty.
#include "report.h"

extern "C" {
__declspec(dllimport) bool __cdecl SteamAPI_Init();
__declspec(dllimport) bool __cdecl SteamAPI_RestartAppIfNecessary(u32);
__declspec(dllimport) bool __cdecl SteamAPI_IsSteamRunning();
__declspec(dllimport) void __cdecl SteamAPI_RegisterCallback(void *, int);
__declspec(dllimport) void __cdecl SteamAPI_RunCallbacks();
__declspec(dllimport) void __cdecl SteamAPI_Shutdown();
__declspec(dllimport) int __cdecl SteamInternal_SteamAPI_Init(const char *, char *);
__declspec(dllimport) void *__cdecl SteamInternal_ContextInit(void *);
__declspec(dllimport) void *__cdecl SteamUser();
__declspec(dllimport) bool __cdecl SteamGameServer_Init(u32, unsigned short, unsigned short, unsigned short, int, const char *);
}

static char why[1024];
static void *context[3];

extern "C" void __stdcall start()
{
    say("nobody has to start it again", !SteamAPI_RestartAppIfNecessary(480));
    say("no client runs", !SteamAPI_IsSteamRunning());
    say("the start fails", !SteamAPI_Init());
    say("the newer start fails too, and there 0 would be good", SteamInternal_SteamAPI_Init("SteamUser023", why) != 0);
    say("no server starts", !SteamGameServer_Init(0, 0, 0, 0, 1, "1.0"));
    say("nobody is signed in", !SteamUser());
    void **const kept = static_cast<void **>(SteamInternal_ContextInit(context));
    say("what is kept of the client is empty", kept == context + 2 && !*kept);
    SteamAPI_RegisterCallback(why, 101), SteamAPI_RunCallbacks(), SteamAPI_Shutdown();
    say("the other calls do nothing", true);
    ExitProcess(failures);
}
