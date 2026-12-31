// The options of IP as winsock.h numbers them, for wsock32.dll, and what they are for ws2_32.dll.
#pragma once
#include <cstdint>

static uint32_t option_of_winsock_1(uint32_t name)
{
    static const uint8_t now[] = {0, 1 /* IP_OPTIONS */, 9 /* IP_MULTICAST_IF */, 10 /* IP_MULTICAST_TTL */, 11 /* IP_MULTICAST_LOOP */,
        12 /* IP_ADD_MEMBERSHIP */, 13 /* IP_DROP_MEMBERSHIP */, 4 /* IP_TTL */, 3 /* IP_TOS */, 14 /* IP_DONTFRAGMENT */};
    return name < sizeof now ? now[name] : name;
}
