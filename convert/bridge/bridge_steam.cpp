// steam_api.dll for 32-bit programs: there is no Steam client here (shared/steam.h). All of it is __cdecl, so a call takes nothing off the stack.
#include "bridge.h"
#include "steam.h"

static void nothing(Cpu *c) { finish(c, 0, 0); }
static void no_start(Cpu *c) { steam::none(), finish(c, 0, 0); }
static void failed(Cpu *c) { steam::none(), finish(c, 1, 0); }
static void bridge_SteamInternal_ContextInit(Cpu *c) { finish(c, steam::kept(argument(c, 0)), 0); }

#define STEAM_CALL(name) {#name, nothing},
#define STEAM_START(name) {#name, no_start},
#define STEAM_RESULT(name) {#name, failed},
BRIDGE_TABLE(guest_bridge_steam) {
    STEAM_START_CALLS(STEAM_START) STEAM_RESULT_CALLS(STEAM_RESULT) STEAM_CALLS(STEAM_CALL) OWN(SteamInternal_ContextInit), {nullptr, nullptr},
};
