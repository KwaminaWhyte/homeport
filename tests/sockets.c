/* Winsock's own ways, for games built from source: its error numbers, and options that the Mac reads differently. */
#include <winsock2.h>
#include <windows.h>

#include <signal.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s (error %d)\n", __LINE__, #x, WSAGetLastError()); return 1; } } while (0)

int main(void)
{
    WSADATA data;
    signal(SIGPIPE, SIG_IGN); /* the kit's own WinMain does this */
    CHECK(WSAStartup(MAKEWORD(1, 1), &data) == 0);
    WSASetLastError(WSAECONNREFUSED);
    CHECK(WSAGetLastError() == WSAECONNREFUSED);
    CHECK(closesocket(12345) == SOCKET_ERROR && WSAGetLastError() == WSAENOTSOCK);

    struct sockaddr_in at = {0};
    int size = sizeof at;
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET door = socket(AF_INET, SOCK_STREAM, 0), one = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(bind(door, (struct sockaddr *)&at, sizeof at) == 0 && getsockname(door, (struct sockaddr *)&at, &size) == 0);
    CHECK(listen(door, 1) == 0 && connect(one, (struct sockaddr *)&at, sizeof at) == 0);
    SOCKET two = accept(door, NULL, NULL);
    CHECK(two != INVALID_SOCKET);

    struct linger wait = {1, 5}, got = {0, 0};
    size = sizeof got;
    CHECK(setsockopt(one, SOL_SOCKET, SO_LINGER, (char *)&wait, sizeof wait) == 0);
    CHECK(getsockopt(one, SOL_SOCKET, SO_LINGER, (char *)&got, &size) == 0 && got.l_onoff && got.l_linger == 5);

    closesocket(two);
    int last = 0;
    for (int i = 0; i < 200 && last != SOCKET_ERROR; ++i) last = send(one, "x", 1, 0), Sleep(5);
    CHECK(last == SOCKET_ERROR && WSAGetLastError() == WSAECONNRESET);
    closesocket(one);
    closesocket(door);

    /* Nobody listens there any more. */
    one = socket(AF_INET, SOCK_STREAM, 0);
    u_long yes = 1;
    CHECK(ioctlsocket(one, FIONBIO, &yes) == 0);
    if (connect(one, (struct sockaddr *)&at, sizeof at) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
        int error = 0;
        fd_set write, except;
        struct timeval limit = {5, 0};
        FD_ZERO(&write), FD_ZERO(&except);
        FD_SET(one, &write), FD_SET(one, &except);
        CHECK(select(0, NULL, &write, &except, &limit) == 1 && !FD_ISSET(one, &write) && FD_ISSET(one, &except));
        size = sizeof error;
        CHECK(getsockopt(one, SOL_SOCKET, SO_ERROR, (char *)&error, &size) == 0 && error == WSAECONNREFUSED);
    } else CHECK(WSAGetLastError() == WSAECONNREFUSED);
    closesocket(one);
    return 0;
}
