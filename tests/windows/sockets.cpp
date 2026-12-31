// A 32-bit Windows program that talks to itself over the loopback network in the ways games do. Its exit code is the number of failures.
#include "report.h"
#include "sockets.h"
API void *__stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(void *, const char *);

static bool same(const char *a, const char *b, int size)
{
    for (int i = 0; i < size; ++i) if (a[i] != b[i]) return false;
    return true;
}
static void expect_error(const char *what, int result, int error)
{
    int got = WSAGetLastError();
    say(what, result == -1 && got == error);
    if (result != -1 || got != error) say_number("        result ", result), say_number("        error  ", got);
}
static Address loopback(u16 port_in_order = 0) { return {INET, port_in_order, inet_addr("127.0.0.1"), {}}; }
static Address bound(Sock s, int kind = STREAM)
{
    Address a = loopback();
    int size = sizeof a;
    bind(s, &a, sizeof a);
    if (kind == STREAM) listen(s, 5);
    getsockname(s, &a, &size);
    return a;
}
static void set_mode(Sock s, u32 nonblocking) { ioctlsocket(s, NONBLOCKING, &nonblocking); }
static u16 closed_port()
{
    Sock s = socket(INET, STREAM, 0);
    Address a = loopback();
    int size = sizeof a;
    bind(s, &a, sizeof a);
    getsockname(s, &a, &size);
    closesocket(s);
    return a.port;
}
static void pair(Sock &one, Sock &two)
{
    Sock door = socket(INET, STREAM, 0);
    Address at = bound(door);
    one = socket(INET, STREAM, 0);
    say("connect", connect(one, &at, sizeof at) == 0);
    int size = sizeof at;
    two = accept(door, &at, &size);
    say("accept", two != NO_SOCKET && size == 16 && at.family == INET && at.number == inet_addr("127.0.0.1"));
    closesocket(door);
}

// Sleeping takes no time on a virtual clock, but the network needs some: waits for a socket that nobody sends to.
static void rest(int milliseconds)
{
    static Sock silent;
    if (!silent) silent = socket(INET, DATAGRAM, 0), bound(silent, DATAGRAM);
    Set set = {1, {silent}};
    Time time = {0, milliseconds * 1000};
    select(0, &set, nullptr, nullptr, &time);
}

static void numbers()
{
    say("htons", htons(0x1234) == 0x3412);
    say("ntohl", ntohl(0x12345678) == 0x78563412);
    say("inet_ntoa", same(inet_ntoa(0x0100007f), "127.0.0.1", 10));
    say("inet_addr of no address", inet_addr("game.example") == 0xffffffffu);
    WSASetLastError(10061);
    say("an error put back is the same", WSAGetLastError() == 10061 && GetLastError() == 10061);
    expect_error("a number that is no socket", closesocket(12345), NOT_SOCKET);
}

static void streams()
{
    Sock one, two;
    pair(one, two);
    char text[64] = {};
    say("send", send(one, "hello there", 11, 0) == 11);
    say("peek", recv(two, text, 5, PEEK) == 5 && same(text, "hello", 5));
    u32 waiting = 0;
    say("how much is waiting", ioctlsocket(two, WAITING, &waiting) == 0 && waiting == 11);
    say("receive", recv(two, text, sizeof text, 0) == 11 && same(text, "hello there", 11));
    Address at;
    int size = 8;
    getpeername(one, &at, &size);
    say("size of an address is told", size == 16);
    expect_error("connect twice", connect(one, &at, sizeof at), IS_CONNECTED);

    set_mode(two, 1);
    expect_error("nothing to read", recv(two, text, sizeof text, 0), WOULD_BLOCK);
    static char big[1 << 20];
    int sent = 0, got;
    set_mode(one, 1);
    Set set;
    Time moment = {0, 50000};
    int free = 1;
    for (int i = 0; i < 100 && free; ++i) { // the network moves some of it on for a while
        while ((got = send(one, big, sizeof big, 0)) > 0) sent += got;
        if (got != -1 || WSAGetLastError() != WOULD_BLOCK) break;
        set = {1, {one}};
        free = select(0, nullptr, &set, nullptr, &moment);
    }
    WSASetLastError(0);
    got = send(one, big, sizeof big, 0);
    expect_error("no room to write", got, WOULD_BLOCK);
    say("select: cannot write", free == 0 && set.count == 0);
    while (sent > 0 && ((got = recv(two, big, sizeof big, 0)) > 0 || WSAGetLastError() == WOULD_BLOCK)) if (got > 0) sent -= got;
    say("all of it arrives", sent == 0);

    shutdown(one, 1);
    set_mode(two, 0);
    say("the other end is done: 0", recv(two, text, sizeof text, 0) == 0);
    closesocket(one);
    int last = 0;
    for (int i = 0; i < 100 && last != -1; ++i) last = send(two, "x", 1, 0), rest(5);
    say("send to someone who left", last == -1 && (WSAGetLastError() == RESET || WSAGetLastError() == 10053));
    closesocket(two);

    Sock alone = socket(INET, STREAM, 0);
    expect_error("send without a connection", send(alone, "x", 1, 0), NOT_CONNECTED);
    expect_error("receive without a connection", recv(alone, text, 1, 0), NOT_CONNECTED);
    closesocket(alone);
}

static void refusals()
{
    Address nobody = loopback(closed_port());
    Sock s = socket(INET, STREAM, 0);
    expect_error("refused", connect(s, &nobody, sizeof nobody), REFUSED);
    closesocket(s);

    s = socket(INET, STREAM, 0);
    set_mode(s, 1);
    expect_error("non-blocking connect", connect(s, &nobody, sizeof nobody), WOULD_BLOCK);
    Set write = {1, {s}}, except = {1, {s}};
    Time limit = {5, 0};
    say("refusal is in the third set", select(0, nullptr, &write, &except, &limit) == 1 && !__WSAFDIsSet(s, &write) && __WSAFDIsSet(s, &except));
    int error = 0, size = sizeof error;
    getsockopt(s, LEVEL, 0x1007, &error, &size);
    say("SO_ERROR", error == REFUSED && size == 4);
    if (error != REFUSED) say_number("        error  ", error);
    closesocket(s);

    Sock door = socket(INET, STREAM, 0);
    Address at = bound(door);
    s = socket(INET, STREAM, 0);
    set_mode(s, 1);
    int now = connect(s, &at, sizeof at);
    say("non-blocking connect begins", now == 0 || WSAGetLastError() == WOULD_BLOCK);
    write = {1, {s}}, except = {1, {s}};
    say("then it can write", select(0, nullptr, &write, &except, &limit) == 1 && __WSAFDIsSet(s, &write) && !__WSAFDIsSet(s, &except));
    closesocket(s);
    s = socket(INET, STREAM, 0);
    expect_error("an address in use", bind(s, &at, sizeof at), IN_USE);
    closesocket(s);
    closesocket(door);
}

static void limits()
{
    Sock one, two;
    pair(one, two);
    int limit = 120, size = 4, back = 0;
    setsockopt(two, LEVEL, 0x1006, &limit, 4);
    getsockopt(two, LEVEL, 0x1006, &back, &size);
    say("SO_RCVTIMEO is kept", back == 120);
    char byte;
    u32 before = GetTickCount();
    expect_error("a receive gives up", recv(two, &byte, 1, 0), TIME_OVER);
    u32 took = GetTickCount() - before;
    say("in its time", took >= 110 && took < 1000);
    Set set = {1, {two}};
    Time wait = {0, 50000}, wrong = {-1, 0};
    before = GetTickCount();
    say("select gives up", select(0, &set, nullptr, nullptr, &wait) == 0 && GetTickCount() - before >= 45);
    set = {1, {two}};
    expect_error("select with a wrong time", select(0, &set, nullptr, nullptr, &wrong), 10022);
    Linger linger = {1, 5}, got = {};
    size = sizeof got;
    say("SO_LINGER", setsockopt(one, LEVEL, 0x80, &linger, sizeof linger) == 0 && getsockopt(one, LEVEL, 0x80, &got, &size) == 0 && got.on && got.seconds == 5 && size == 4);
    int yes = 1;
    say("TCP_NODELAY", setsockopt(one, 6, 1, &yes, 4) == 0);
    int large = 64 << 20;
    say("a very large buffer", setsockopt(one, LEVEL, 0x1002, &large, 4) == 0);
    closesocket(one);
    closesocket(two);
}

static void datagrams()
{
    Sock one = socket(INET, DATAGRAM, 17), two = socket(INET, DATAGRAM, 0);
    Address first = bound(one, DATAGRAM), second = bound(two, DATAGRAM), from = {};
    char text[32] = {};
    int size = sizeof from;
    say("sendto", sendto(one, "a longer message", 16, 0, &second, sizeof second) == 16);
    say("recvfrom", recvfrom(two, text, sizeof text, 0, &from, &size) == 16 && same(text, "a longer message", 16) && from.port == first.port && size == 16);
    sendto(one, "a longer message", 16, 0, &second, sizeof second);
    expect_error("too long for the room", recvfrom(two, text, 4, 0, nullptr, nullptr), MESSAGE_SIZE);
    say("the start of it is there", same(text, "a lo", 4));
    set_mode(two, 1);
    expect_error("and the rest is gone", recvfrom(two, text, 4, 0, nullptr, nullptr), WOULD_BLOCK);
    int yes = 1;
    say("broadcast", setsockopt(one, LEVEL, 0x20, &yes, 4) == 0);

    // wsock32.dll goes by winsock.h, where IP_TTL is 7 and IP_MULTICAST_TTL 3. ws2_32.dll has them at 4 and 10.
    int lives = 33, reaches = 5, now = 0, then = 0;
    int now_size = 4, then_size = 4;
    old_setsockopt(one, 0, 7, &lives, 4), old_setsockopt(one, 0, 3, &reaches, 4);
    getsockopt(one, 0, 4, &now, &now_size), getsockopt(one, 0, 10, &then, &then_size);
    say("the options of IP by wsock32's numbers", now == 33 && (then & 255) == 5);
    typedef int(__stdcall * Get)(Sock, int, int, void *, int *);
    const Get get = (Get)GetProcAddress(LoadLibraryA("wsock32.dll"), "getsockopt"), get_2 = (Get)GetProcAddress(LoadLibraryA("ws2_32.dll"), "getsockopt");
    now = then = 0, now_size = then_size = 4;
    say("and by GetProcAddress", get && get_2 && get(one, 0, 7, &now, &now_size) == 0 && now == 33 && get_2(one, 0, 4, &then, &then_size) == 0 && then == 33);
    closesocket(one);
    closesocket(two);

    Sock six = socket(INET6, DATAGRAM, 0);
    Address6 at = {INET6, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}, 0}, back = {};
    size = sizeof back;
    say("IPv6", bind(six, &at, sizeof at) == 0 && getsockname(six, &back, &size) == 0 && back.family == INET6 && back.port && back.number[15] == 1 && size == 28);
    sendto(six, "six", 3, 0, &back, sizeof back);
    Address6 sender = {};
    size = sizeof sender;
    say("IPv6 to itself", recvfrom(six, text, sizeof text, 0, &sender, &size) == 3 && sender.family == INET6 && sender.port == back.port);
    closesocket(six);
}

// One thread waits for the network while another one works.
static Address server_at;
static u32 __stdcall server(void *door)
{
    Sock s = accept((Sock)door, nullptr, nullptr);
    char part[4];
    u32 echoed = 0;
    for (int got; (got = recv(s, part, sizeof part, WAIT_ALL)) > 0;) echoed += got, send(s, part, got, 0);
    closesocket(s);
    return echoed;
}
static u32 __stdcall closer(void *s)
{
    Sleep(50);
    closesocket((Sock)s);
    return 0;
}
static void threads()
{
    Sock door = socket(INET, STREAM, 0);
    server_at = bound(door);
    HANDLE thread = CreateThread(nullptr, 0, server, (void *)door, 0, nullptr);
    Sock s = socket(INET, STREAM, 0);
    connect(s, &server_at, sizeof server_at);
    int good = 0;
    for (u32 i = 0; i < 200; ++i) {
        u32 back = ~i;
        send(s, &i, 2, 0), send(s, (char *)&i + 2, 2, 0); // MSG_WAITALL puts the halves together
        good += recv(s, &back, 4, WAIT_ALL) == 4 && back == i;
    }
    say("200 answers from another thread", good == 200);
    closesocket(s);
    u32 code = 0;
    WaitForSingleObject(thread, FOREVER);
    GetExitCodeThread(thread, &code);
    say("which saw the end", code == 800);
    CloseHandle(thread);

    thread = CreateThread(nullptr, 0, closer, (void *)door, 0, nullptr);
    say("closing a socket ends a wait on it", accept(door, nullptr, nullptr) == NO_SOCKET);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(thread);
}

static void names()
{
    char own[256];
    say("gethostname", gethostname(own, sizeof own) == 0 && own[0]);
    HostEntry *host = gethostbyname("localhost");
    say("gethostbyname", host && host->family == INET && host->length == 4 && *(u32 *)host->addresses[0] == 0x0100007f && !host->others[0]);
    host = gethostbyname(own);
    say("this computer has an address", host && host->addresses[0]);
    Info hints = {}, *found = nullptr;
    hints.flags = 4, hints.family = INET6, hints.kind = STREAM; // a number only
    int result = getaddrinfo("::1", "80", &hints, &found);
    say("getaddrinfo", result == 0 && found && found->family == INET6 && found->size == 28 && ((Address6 *)found->address)->family == INET6 && ((Address6 *)found->address)->port == htons(80));
    if (found) freeaddrinfo(found);
    say("getaddrinfo of no number", getaddrinfo("not a number", "80", &hints, &found) == 11001 && !found);
}

// News by event, by message, and a receive that finishes later.
static u32 seen, seen_error;
static Sock talking;
static long __stdcall procedure(HANDLE window, u32 message, u32 wparam, long lparam)
{
    if (message != 0x500) return DefWindowProcA(window, message, wparam, lparam);
    u32 what = lparam & 0xffff;
    seen |= what;
    if (lparam >> 16) seen_error = lparam >> 16;
    char text[16];
    if (what == 8) talking = accept(wparam, nullptr, nullptr); // it has the listener's settings
    if (what == 1) recv(wparam, text, sizeof text, 0);
    return 0;
}
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API long __stdcall DispatchMessageA(const Message *);
static bool messages_until(u32 wanted)
{
    seen = 0;
    for (int i = 0; i < 500; ++i) {
        Message m;
        while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
        if ((seen & wanted) == wanted) return true;
        Sleep(5);
    }
    say_number("        only ", seen);
    return false;
}
static void news()
{
    Sock one, two;
    pair(one, two);
    HANDLE event = CreateEventA(nullptr, 1, 0, nullptr);
    Happened happened;
    WSAEventSelect(two, event, 1 | 32);
    say("no news yet", WaitForSingleObject(event, 30) == TIMED_OUT);
    send(one, "news", 4, 0);
    say("an event when something arrives", WaitForSingleObject(event, 2000) == 0);
    say("it says what", WSAEnumNetworkEvents(two, event, &happened) == 0 && happened.events == 1);
    say("told once", WaitForSingleObject(event, 30) == TIMED_OUT);
    char text[16];
    recv(two, text, 2, 0);
    say("and again when some is left", WaitForSingleObject(event, 2000) == 0);
    WSAEnumNetworkEvents(two, event, &happened);
    recv(two, text, 16, 0);
    closesocket(one);
    say("an event when the other end closes", WaitForSingleObject(event, 2000) == 0 && WSAEnumNetworkEvents(two, event, &happened) == 0 && happened.events == 32);
    closesocket(two);

    WindowClass kind = {0, (void *)procedure, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "sockets"};
    RegisterClassA(&kind);
    HANDLE window = CreateWindowExA(0, "sockets", "", 0, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    Sock door = socket(INET, STREAM, 0), s = socket(INET, STREAM, 0);
    Address at = bound(door), nobody = loopback(closed_port());
    WSAAsyncSelect(door, window, 0x500, 1 | 8 | 32);
    WSAAsyncSelect(s, window, 0x500, 2 | 16);
    expect_error("connect tells by message", connect(s, &at, sizeof at), WOULD_BLOCK);
    say("messages: accept, connect, write", messages_until(8 | 16 | 2) && !seen_error);
    send(s, "x", 1, 0);
    say("message: read", messages_until(1));
    closesocket(s);
    say("message: close", messages_until(32));
    closesocket(talking);
    closesocket(door);
    s = socket(INET, STREAM, 0);
    WSAAsyncSelect(s, window, 0x500, 16);
    connect(s, &nobody, sizeof nobody);
    say("message: refused", messages_until(16) && seen_error == REFUSED);
    closesocket(s);

    pair(one, two);
    Overlapped later = {};
    later.event = CreateEventA(nullptr, 1, 0, nullptr);
    char head[2], tail[8];
    Buffer parts[2] = {{2, head}, {8, tail}};
    u32 bytes = 0, flags = 0;
    expect_error("a receive for later", WSARecv(two, parts, 2, &bytes, &flags, &later, nullptr), 997);
    say("not finished", !WSAGetOverlappedResult(two, &later, &bytes, 0, &flags) && WSAGetLastError() == 996);
    Buffer whole = {6, (char *)"abcdef"};
    say("WSASend", WSASend(one, &whole, 1, &bytes, 0, nullptr, nullptr) == 0 && bytes == 6);
    say("finished", WaitForSingleObject(later.event, 2000) == 0 && WSAGetOverlappedResult(two, &later, &bytes, 0, &flags) && bytes == 6);
    say("in both parts", same(head, "ab", 2) && same(tail, "cdef", 4));
    closesocket(one);
    closesocket(two);
}

typedef Buffer Bytes;
#define CALLED __stdcall
#include "net_routines.h"

extern "C" void __stdcall start()
{
    char data[400];
    say("WSAStartup", WSAStartup(0x0101, data) == 0 && *(u16 *)data == 0x0101);
    numbers();
    streams();
    refusals();
    limits();
    datagrams();
    threads();
    names();
    news();
    routines();
    WSACleanup();
    ExitProcess(failures);
}
