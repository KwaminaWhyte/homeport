/* The player's switch "no network for this game": the line "network 0" in Application Support/<program>/kit-settings.txt. It is
 * read once, before anything of the game runs, and then nothing can take it back while the program lives: macOS itself refuses,
 * for this program, for every library in it and for the programs it starts. The Mac's own address stays, because games talk to themselves over it.
 * A game sees what it would see on a PC without a cable: the network cannot be reached and no name is found. */
#include "internal.h"
#include "network.h"

#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

extern const char kit_program_name[] __attribute__((weak));
static bool off;

/* The last line counts, as with the other settings. */
static bool switched_off(void)
{
    char path[4096], line[256];
    const char *home = getenv("HOME");
    if (!home || !&kit_program_name[0]) return false;
    const int length = snprintf(path, sizeof path, "%s/Library/Application Support/%s/kit-settings.txt", home, kit_program_name);
    FILE *file = length > 0 && (size_t)length < sizeof path ? fopen(path, "r") : NULL;
    bool found = false;
    while (file && fgets(line, sizeof line, file)) {
        if (!strncmp(line, "network\t", 8)) found = line[8] == '0';
    }
    if (file) fclose(file);
    return found;
}

bool kit_network_begin(void)
{
    if (!off && switched_off()) {
        if (!rr95_host_block_network()) return false;
        off = true;
    }
    return true;
}

bool kit_network_off(void) { return off; }

void kit_network_own_address(void *address)
{
    if (!off) return;
    struct sockaddr *at = address;
    if (at->sa_family == AF_INET) {
        struct sockaddr_in *in = address;
        if (in->sin_addr.s_addr == htonl(INADDR_ANY)) in->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    } else if (at->sa_family == AF_INET6) {
        struct sockaddr_in6 *in = address;
        if (IN6_IS_ADDR_UNSPECIFIED(&in->sin6_addr)) in->sin6_addr = in6addr_loopback;
    }
}
