// Stand-in for the closed steam_api.lib. The published client will not start without Steam, so this is a Steam
// with nobody signed in: no name, no friends, no clans, no tickets, and no contact with anyone.
#include "steam_api.h"
#include "steam_gameserver.h"
#include <string.h>

namespace {
// Every method of an interface answers 0: not signed in, none, or not available.
intptr_t nothing() { return 0; }
const char *no_name() { return ""; }
void *methods[256], *friend_methods[256];
void **object = methods, **friends = friend_methods;

// The place of a virtual method in the table of methods.
template <class Method> size_t slot(Method method)
{
    ptrdiff_t offset;
    memcpy(&offset, &method, sizeof offset);
    return (size_t)offset / sizeof(void *);
}

// The caller's list of interfaces, in the order of CSteamAPIContext: the third is ISteamFriends.
void **interfaces()
{
    static void *list[64];
    if (list[0]) return list;
    for (void *&method : methods) method = (void *)nothing;
    for (void *&method : friend_methods) method = (void *)nothing;
    friend_methods[slot(&ISteamFriends::GetPersonaName)] = (void *)no_name;
    friend_methods[slot(&ISteamFriends::GetFriendPersonaName)] = (void *)no_name;
    friend_methods[slot(&ISteamFriends::GetClanName)] = (void *)no_name;
    friend_methods[slot(&ISteamFriends::GetClanTag)] = (void *)no_name;
    for (void *&entry : list) entry = &object;
    list[2] = &friends;
    return list;
}
}

S_API bool S_CALLTYPE SteamAPI_Init() { return true; }
S_API void S_CALLTYPE SteamAPI_Shutdown() {}
S_API bool S_CALLTYPE SteamAPI_RestartAppIfNecessary(uint32) { return false; }
S_API void S_CALLTYPE SteamAPI_RunCallbacks() {}
S_API void S_CALLTYPE SteamAPI_SetMiniDumpComment(const char *) {}
S_API void S_CALLTYPE SteamAPI_WriteMiniDump(uint32, void *, uint32) {}
S_API HSteamPipe S_CALLTYPE SteamAPI_GetHSteamPipe() { return 1; }
S_API HSteamUser S_CALLTYPE SteamAPI_GetHSteamUser() { return 1; }
S_API void S_CALLTYPE SteamAPI_RegisterCallback(CCallbackBase *, int) {}
S_API void S_CALLTYPE SteamAPI_UnregisterCallback(CCallbackBase *) {}
S_API void S_CALLTYPE SteamAPI_RegisterCallResult(CCallbackBase *, SteamAPICall_t) {}
S_API void S_CALLTYPE SteamAPI_UnregisterCallResult(CCallbackBase *, SteamAPICall_t) {}
S_API void *S_CALLTYPE SteamInternal_CreateInterface(const char *) { return &object; }
S_API void *S_CALLTYPE SteamInternal_ContextInit(void *) { return interfaces(); }
