// What steam_api.dll and steam_api64.dll answer where there is no Steam client: that there is none. No start succeeds, nobody is signed in and
// no interface exists; a game goes on without Steam, or ends by itself. The file beside a game is never converted: in a copy that somebody
// changed it pretends to be Steam, and Valve's own needs its client. Names from the documentation of Steamworks.
#pragma once
#include <cstdint>
#include <cstdio>

namespace steam {
// The program asked for its client. app/reasons.py reads this line.
inline void none()
{
    static bool said;
    if (!said) std::fprintf(stderr, "the kit has no Steam client: the program asked for one\n");
    said = true;
}
// Newer programs keep what they got from the client behind the word given here, and read it at the place that this returns. It stays empty.
template <class Word> Word kept(Word context) { return context + 2 * sizeof(Word); }
}
// These answer 1, for "it failed": 0 would say that all went well.
#define STEAM_RESULT_CALLS(X) X(SteamInternal_SteamAPI_Init) X(SteamAPI_InitFlat) X(SteamInternal_GameServer_Init_V2)
// SteamInternal_ContextInit is kept(). Every other one answers 0: false, no number, no interface, or nothing at all. STEAM_START_CALLS(X) are those that start it, or ask whether it
// runs: some games end right there.
#define STEAM_START_CALLS(X) X(SteamAPI_IsSteamRunning) X(SteamAPI_Init) X(SteamAPI_InitSafe) X(SteamGameServer_Init) X(SteamGameServer_InitSafe) X(SteamInternal_GameServer_Init)
#define STEAM_CALLS(X) X(SteamAPI_RestartAppIfNecessary) X(SteamAPI_Shutdown) X(SteamAPI_RunCallbacks) X(SteamAPI_RegisterCallback) \
    X(SteamAPI_UnregisterCallback) X(SteamAPI_RegisterCallResult) X(SteamAPI_UnregisterCallResult) X(SteamAPI_ReleaseCurrentThreadMemory) X(SteamAPI_GetHSteamPipe) \
    X(SteamAPI_GetHSteamUser) X(GetHSteamPipe) X(GetHSteamUser) X(SteamAPI_GetSteamInstallPath) X(SteamAPI_SetTryCatchCallbacks) X(SteamAPI_SetMiniDumpComment) \
    X(SteamAPI_WriteMiniDump) X(SteamAPI_UseBreakpadCrashHandler) X(SteamAPI_SetBreakpadAppID) X(SteamAPI_ManualDispatch_Init) X(Steam_RunCallbacks) \
    X(Steam_RegisterInterfaceFuncs) X(Steam_GetHSteamUserCurrent) X(SteamInternal_CreateInterface) X(SteamInternal_FindOrCreateUserInterface) \
    X(SteamInternal_FindOrCreateGameServerInterface) X(SteamGameServer_Shutdown) X(SteamGameServer_RunCallbacks) \
    X(SteamGameServer_BSecure) X(SteamGameServer_GetSteamID) X(SteamGameServer_GetHSteamPipe) X(SteamGameServer_GetHSteamUser) X(SteamGameServer_GetIPCCallCount) \
    X(SteamClient) X(SteamUser) X(SteamFriends) X(SteamUtils) X(SteamMatchmaking) X(SteamMatchmakingServers) X(SteamUserStats) X(SteamApps) X(SteamNetworking) \
    X(SteamRemoteStorage) X(SteamScreenshots) X(SteamHTTP) X(SteamUnifiedMessages) X(SteamController) X(SteamUGC) X(SteamAppList) X(SteamMusic) X(SteamMusicRemote) \
    X(SteamHTMLSurface) X(SteamInventory) X(SteamVideo) X(SteamGameServer) X(SteamGameServerUtils) X(SteamGameServerNetworking) X(SteamGameServerStats) \
    X(SteamGameServerHTTP) X(SteamGameServerInventory) X(SteamGameServerUGC) X(SteamGameServerApps) X(SteamMasterServerUpdater)
