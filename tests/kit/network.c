/* The player's switch "no network for this game": it holds for calls that go past the kit, as those of a library that a game brings along, and for
 * the programs that a game starts. Nothing here sends anything: a datagram socket that is given an address sends nothing yet. */
#include <errno.h>
#include <netinet/in.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../kit/src/platform/posix/network.h"

/* The same file once more, on a Mac that does not do what it is asked. */
static bool cannot(void) { return false; }
#define rr95_host_block_network cannot
#define kit_network_begin begin_where_it_fails
#define kit_network_off off_where_it_fails
#define kit_network_own_address own_address_where_it_fails
#include "../../kit/src/platform/posix/network.c"
#undef kit_network_begin
#undef kit_network_off
#undef kit_network_own_address

const char kit_program_name[] = "network_test";
extern char **environ;

#define CHECK(x) do { if (!(x)) { printf("line %d: %s (%s)\n", __LINE__, #x, strerror(errno)); return 1; } } while (0)

static bool put(const char *text)
{
    char path[4096];
    snprintf(path, sizeof path, "%s/Library/Application Support/network_test", getenv("HOME"));
    mkdir(path, 0755);
    strcat(path, "/kit-settings.txt");
    FILE *file = fopen(path, "w");
    return file && fputs(text, file) >= 0 && !fclose(file);
}

/* 0, or why the Mac refused. */
static int reach(void)
{
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(9), .sin_addr = {htonl(0xc0000201)}}; /* nobody's */
    int one = socket(AF_INET, SOCK_DGRAM, 0), why = connect(one, (struct sockaddr *)&at, sizeof at) ? errno : 0;
    close(one);
    return why;
}

static int ask_for_names(void)
{
    struct sockaddr_un at = {.sun_family = AF_UNIX, .sun_path = "/var/run/mDNSResponder"};
    int one = socket(AF_UNIX, SOCK_STREAM, 0), why = connect(one, (struct sockaddr *)&at, sizeof at) ? errno : 0;
    close(one);
    return why;
}

int main(int argc, char **argv)
{
    if (argc > 1) return reach() == EPERM ? 7 : 8; /* started by the program below */
    CHECK(put("volume\t50\nnetwork\t1\n") && kit_network_begin() && !kit_network_off());
    CHECK(reach() != EPERM && !ask_for_names());
    struct sockaddr_in any = {.sin_family = AF_INET};
    kit_network_own_address(&any);
    CHECK(any.sin_addr.s_addr == htonl(INADDR_ANY));

    CHECK(put("network\t0\n") && !begin_where_it_fails() && !off_where_it_fails()); /* then the game is not started */
    CHECK(kit_network_begin() && kit_network_off() && kit_network_begin());
    CHECK(reach() == EPERM && ask_for_names() == EPERM);
    kit_network_own_address(&any);
    CHECK(any.sin_addr.s_addr == htonl(INADDR_LOOPBACK));

    pid_t child;
    int end = 0;
    char *arguments[] = {argv[0], "started", NULL};
    CHECK(!posix_spawn(&child, argv[0], NULL, NULL, arguments, environ) && waitpid(child, &end, 0) == child);
    CHECK(WIFEXITED(end) && WEXITSTATUS(end) == 7);
    CHECK(put("network\t1\n") && kit_network_off() && reach() == EPERM); /* not before the next start */
    return 0;
}
