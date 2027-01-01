// steam_api64.dll for 64-bit programs: there is no Steam client here (shared/steam.h). A Unity game on Mono gets the same in bridge64_mono.cpp.
#include "bridge64.h"
#include "bridge64_calls.h"
#include "steam.h"

static uint64_t nothing() { return 0; }
static uint64_t no_start() { return steam::none(), 0; }
static uint64_t failed() { return steam::none(), 1; }
static uint64_t own_SteamInternal_ContextInit(uint64_t context) { return steam::kept(context); }

#define STEAM_CALL(name) {#name, automatic64<&nothing>, reinterpret_cast<const void *>(&nothing)},
#define STEAM_START(name) {#name, automatic64<&no_start>, reinterpret_cast<const void *>(&no_start)},
#define STEAM_RESULT(name) {#name, automatic64<&failed>, reinterpret_cast<const void *>(&failed)},
BRIDGE_TABLE64(guest_steam64) {
    STEAM_START_CALLS(STEAM_START) STEAM_RESULT_CALLS(STEAM_RESULT) STEAM_CALLS(STEAM_CALL) OWN64(SteamInternal_ContextInit), {nullptr, nullptr, nullptr},
};
