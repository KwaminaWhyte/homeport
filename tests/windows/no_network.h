// What a game meets when the player switched the network off for it, for programs of both sizes: see tests/python/test_no_network.py. The words
// on its command line say what to expect: "off", or "on" for the same calls without the switch. No call here sends anything to anyone.
#pragma once
typedef unsigned short WORD16;
#ifdef _WIN64
typedef unsigned long long Sock;
#else
typedef u32 Sock;
#endif
struct Address { WORD16 family, port; u32 number; char zero[8]; };
struct HostEntry { char *name, **others; short family, length; char **addresses; };
enum { INET = 2, STREAM = 1, DATAGRAM = 2, NO_WAY_THERE = 10051, WOULD_BLOCK = 10035 };
API int __stdcall WSAStartup(WORD16, void *);
API int __stdcall WSAGetLastError();
API Sock __stdcall socket(int, int, int);
API int __stdcall closesocket(Sock);
API int __stdcall ioctlsocket(Sock, u32, u32 *);
API int __stdcall bind(Sock, const Address *, int);
API int __stdcall listen(Sock, int);
API int __stdcall connect(Sock, const Address *, int);
API Sock __stdcall accept(Sock, Address *, int *);
API int __stdcall send(Sock, const char *, int, int);
API int __stdcall recv(Sock, char *, int, int);
API int __stdcall sendto(Sock, const char *, int, int, const Address *, int);
API int __stdcall setsockopt(Sock, int, int, const char *, int);
API int __stdcall getsockname(Sock, Address *, int *);
API u32 __stdcall inet_addr(const char *);
API HostEntry *__stdcall gethostbyname(const char *);

static Address address_of(const char *number, WORD16 port) { return {INET, (WORD16)(port << 8 | port >> 8), inet_addr(number), {}}; }

static void no_way(const char *what, int result)
{
    const int error = WSAGetLastError();
    say(what, result == -1 && error == NO_WAY_THERE);
    if (result != -1 || error != NO_WAY_THERE) say_number("        error ", error);
}

static void network(bool off)
{
    char data[512];
    WSAStartup(0x202, data);
    Address outside = address_of("192.0.2.1", 9), all = address_of("255.255.255.255", 9); // the first is nobody's: it is kept for documents
    Sock plain = socket(INET, DATAGRAM, 0);
    if (!off) { // a datagram socket that is given an address sends nothing yet
        const int result = connect(plain, &outside, sizeof outside);
        say(result == 0 ? "other computers can be reached" : "SKIPPED: this Mac has no network now", result == 0 || WSAGetLastError() == NO_WAY_THERE);
        return;
    }
    no_way("no datagrams to another computer", sendto(plain, "x", 1, 0, &outside, sizeof outside));
    int yes = 1;
    setsockopt(plain, 0xffff, 0x20, (const char *)&yes, sizeof yes); // SO_BROADCAST
    no_way("none to all computers near", sendto(plain, "x", 1, 0, &all, sizeof all));
    no_way("no address for a datagram socket", connect(plain, &outside, sizeof outside));
    Sock stream = socket(INET, STREAM, 0);
    no_way("no connection to another computer", connect(stream, &outside, sizeof outside));
    say("no name is found", !gethostbyname("example.invalid"));
    closesocket(stream), closesocket(plain);

    // A game that serves itself goes on: it listens on every address, and is there for this Mac alone.
    Address here = address_of("0.0.0.0", 0);
    int size = sizeof here;
    Sock door = socket(INET, STREAM, 0), one = socket(INET, STREAM, 0);
    say("it can still listen", bind(door, &here, sizeof here) == 0 && listen(door, 1) == 0 && getsockname(door, &here, &size) == 0);
    say("but only for this Mac", here.number == inet_addr("127.0.0.1"));
    say("and join itself", connect(one, &here, sizeof here) == 0);
    Sock two = accept(door, nullptr, nullptr);
    char got = 0;
    say("and talk to itself", send(one, "h", 1, 0) == 1 && recv(two, &got, 1, 0) == 1 && got == 'h');
}
