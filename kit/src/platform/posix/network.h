/* The player's switch "no network for this game": see network.c. */
#ifndef KIT_NETWORK_H
#define KIT_NETWORK_H

#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

bool kit_network_begin(void); /* first of all. False: the player wants no network, and it could not be switched off, so the game must not start */
bool kit_network_off(void);
/* A host's sockaddr, before a socket is bound to it. Without a network "every address of this Mac" is the one that only this Mac reaches. */
void kit_network_own_address(void *address);

#ifdef __cplusplus
}
#endif
#endif
