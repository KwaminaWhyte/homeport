// The network from a 64-bit program, over the loopback: streams, datagrams, waiting for many sockets, receives that end later,
// completion ports, names.
#include "report.h"

typedef u64 Sock;
struct Address { u16 family, port; u32 number; u8 none[8]; };
struct Set { u32 count; Sock sockets[64]; };
struct Span { int seconds, microseconds; };
struct Poll { Sock socket; short wanted, got; };
struct Piece { u32 size; char *data; };
struct Overlapped { u64 status, moved, offset; HANDLE event; };
struct News { int happened, errors[10]; };
struct Entry { u64 key; Overlapped *overlapped; u64 status; u32 bytes, none; };
struct Info { int flags, family, kind, protocol; u64 length; void *name; Address *address; Info *next; };
static_assert(sizeof(Set) == 520 && sizeof(Poll) == 16 && sizeof(Piece) == 16 && sizeof(Overlapped) == 32 && sizeof(Entry) == 32 && sizeof(Info) == 48);
enum { INET = 2, STREAM = 1, DATAGRAM = 2, WOULD_BLOCK = 10035, PENDING = 997, REFUSED = 10061, NOT_SOCKET = 10038 };
enum { POLL_READ = 0x300, POLL_WRITE = 0x10, POLL_HUNG_UP = 2 };
static const u32 NONBLOCKING = 0x8004667e;

API int WSAStartup(u16, void *);
API int WSACleanup();
API int WSAGetLastError();
API Sock socket(int, int, int);
API int bind(Sock, const Address *, int);
API int listen(Sock, int);
API Sock accept(Sock, Address *, int *);
API int connect(Sock, const Address *, int);
API int send(Sock, const char *, int, int);
API int recv(Sock, char *, int, int);
API int sendto(Sock, const char *, int, int, const Address *, int);
API int recvfrom(Sock, char *, int, int, Address *, int *);
API int select(int, Set *, Set *, Set *, const Span *);
API int closesocket(Sock);
API int old_setsockopt(Sock, int, int, const void *, int); // wsock32.dll's, by its number there
API int shutdown(Sock, int);
API int ioctlsocket(Sock, u32, u32 *);
API int getsockname(Sock, Address *, int *);
API u16 htons(u16);
API u32 inet_addr(const char *);
API int WSAPoll(Poll *, u32, int);
API Sock WSASocketW(int, int, int, void *, u32, u32);
API HANDLE WSACreateEvent();
API int WSACloseEvent(HANDLE);
API u32 WSAWaitForMultipleEvents(u32, const HANDLE *, int, u32, int);
API int WSAEventSelect(Sock, HANDLE, int);
API int WSAEnumNetworkEvents(Sock, HANDLE, News *);
typedef void (*Routine)(u32, u32, Overlapped *, u32);
API int WSARecv(Sock, Piece *, u32, u32 *, u32 *, Overlapped *, Routine);
API int WSASend(Sock, Piece *, u32, u32 *, u32, Overlapped *, Routine);
struct Message { const void *address; int size; Piece *pieces; u32 count; Piece control; u32 flags; };
API int WSASendMsg(Sock, const Message *, u32, u32 *, Overlapped *, void *);
API int WSAGetOverlappedResult(Sock, Overlapped *, u32 *, int, u32 *);
API int GetAddrInfoW(const wchar_t *, const wchar_t *, const Info *, Info **);
API void FreeAddrInfoW(Info *);
API int inet_pton(int, const char *, void *);
API const char *inet_ntop(int, const void *, char *, u64);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API u32 WaitForSingleObjectEx(HANDLE, u32, int);
API u32 WaitForMultipleObjectsEx(u32, const HANDLE *, int, u32, int);
API u32 SleepEx(u32, int);
API HANDLE CreateIoCompletionPort(HANDLE, HANDLE, u64, u32);
API int GetQueuedCompletionStatus(HANDLE, u32 *, u64 *, Overlapped **, u32);
API int GetQueuedCompletionStatusEx(HANDLE, Entry *, u32, u32 *, u32, int);
API int PostQueuedCompletionStatus(HANDLE, u32, u64, Overlapped *);
API int CancelIoEx(HANDLE, Overlapped *);
API HANDLE InternetOpenA(const char *, u32, const char *, const char *, u32);
API HANDLE InternetOpenUrlA(HANDLE, const char *, const char *, u32, u32, u64);
API HANDLE InternetConnectA(HANDLE, const char *, u16, const char *, const char *, u32, u32, u64);
API int InternetReadFile(HANDLE, void *, u32, u32 *);
API int InternetGetConnectedState(u32 *, u32);
API int InternetCloseHandle(HANDLE);

static bool same(const char *a, const char *b, int size)
{
    for (int i = 0; i < size; ++i) if (a[i] != b[i]) return false;
    return true;
}
static Address loopback(u16 port = 0) { return {INET, port, inet_addr("127.0.0.1"), {}}; }
static Address bound(Sock s, bool listens)
{
    Address a = loopback();
    int size = sizeof a;
    bind(s, &a, size);
    if (listens) listen(s, 5);
    getsockname(s, &a, &size);
    return a;
}
static void pair(Sock &one, Sock &two)
{
    const Sock door = socket(INET, STREAM, 0);
    Address at = bound(door, true);
    int size = sizeof at;
    one = socket(INET, STREAM, 0);
    const bool connected = connect(one, &at, size) == 0;
    two = accept(door, &at, &size);
    say("a connection", connected && two != ~0ull && size == 16);
    closesocket(door);
}

static u32 echo(void *door) // one visitor: sends back what comes, until it hangs up
{
    const Sock s = accept((Sock)door, nullptr, nullptr);
    char text[64];
    u32 all = 0;
    for (int n; (n = recv(s, text, sizeof text, 0)) > 0; all += (u32)n) send(s, text, n, 0);
    closesocket(s);
    return all;
}
static void threads()
{
    const Sock door = socket(INET, STREAM, 0), s = socket(INET, STREAM, 0);
    const Address at = bound(door, true);
    HANDLE thread = CreateThread(nullptr, 0, echo, (void *)door, 0, nullptr);
    char text[16] = {};
    bool good = connect(s, &at, sizeof at) == 0;
    for (int i = 0; i < 50; ++i) good &= send(s, "back and forth", 14, 0) == 14 && recv(s, text, sizeof text, 0) == 14 && same(text, "back and forth", 14);
    shutdown(s, 1);
    say("a thread that answers", good && recv(s, text, sizeof text, 0) == 0 && WaitForSingleObject(thread, 5000) == 0);
    closesocket(s), closesocket(door), CloseHandle(thread);
}
static void waiting()
{
    Sock one, two;
    pair(one, two);
    char text[16] = {};
    u32 on = 1;
    ioctlsocket(two, NONBLOCKING, &on);
    say("nothing there yet", recv(two, text, sizeof text, 0) == -1 && WSAGetLastError() == WOULD_BLOCK);
    Span none = {0, 0}, long_time = {5, 0};
    Set read = {1, {two}}, write = {1, {one}};
    say("select finds one to write to", select(0, &read, &write, nullptr, &none) == 1 && !read.count && write.count == 1 && write.sockets[0] == one);
    send(one, "x", 1, 0);
    read = {1, {two}};
    say("select waits for one to read", select(0, &read, nullptr, nullptr, &long_time) == 1 && read.count == 1 && read.sockets[0] == two);
    Poll polls[] = {{two, POLL_READ, 0}, {one, POLL_WRITE, 0}, {~0ull, POLL_READ, 0}};
    say("WSAPoll", WSAPoll(polls, 3, 5000) >= 2 && polls[0].got & 0x100 && polls[1].got == POLL_WRITE);
    say("and it is read", recv(two, text, sizeof text, 0) == 1 && text[0] == 'x');
    HANDLE event = WSACreateEvent();
    say("an event for a socket", WSAEventSelect(two, event, 1 | 32) == 0 && WSAWaitForMultipleEvents(1, &event, 0, 0, 0) == 0x102);
    send(one, "y", 1, 0);
    News news = {};
    say("the event comes", WSAWaitForMultipleEvents(1, &event, 0, 5000, 0) == 0 && WSAEnumNetworkEvents(two, event, &news) == 0 && news.happened & 1 && !news.errors[0]);
    recv(two, text, sizeof text, 0);
    closesocket(one);
    say("and once more when the other hangs up", WSAWaitForMultipleEvents(1, &event, 0, 5000, 0) == 0 && WSAEnumNetworkEvents(two, event, &news) == 0 && news.happened & 32);
    closesocket(two), WSACloseEvent(event);
    say("a socket that is none", recv(two, text, 1, 0) == -1 && WSAGetLastError() == NOT_SOCKET);
}
static void later()
{
    Sock one, two;
    pair(one, two);
    char text[16] = {}, more[16] = {};
    Piece pieces[] = {{3, text}, {16, more}}, out = {8, (char *)"in parts"};
    Overlapped o = {};
    o.event = WSACreateEvent();
    u32 moved = 0, flags = 0;
    say("a receive that ends later", WSARecv(two, pieces, 2, &moved, &flags, &o, nullptr) == -1 && WSAGetLastError() == PENDING);
    say("it has not ended", !WSAGetOverlappedResult(two, &o, &moved, 0, &flags) && WSAGetLastError() == 996);
    say("a send", WSASend(one, &out, 1, &moved, 0, nullptr, nullptr) == 0 && moved == 8);
    say("it ends", WSAGetOverlappedResult(two, &o, &moved, 1, &flags) && moved == 8 && same(text, "in ", 3) && same(more, "parts", 5));
    say("its event is set", WaitForSingleObject(o.event, 0) == 0);

    HANDLE port = CreateIoCompletionPort((HANDLE)~0ull, nullptr, 0, 0);
    say("a completion port", port && CreateIoCompletionPort((HANDLE)two, port, 77, 0) == port);
    u64 key = 0;
    Overlapped p = {}, *which = &o;
    say("with nothing in it", !GetQueuedCompletionStatus(port, &moved, &key, &which, 0) && !which && GetLastError() == 0x102);
    WSARecv(two, pieces, 2, nullptr, &flags, &p, nullptr);
    send(one, "for the port", 12, 0);
    say("hears of the receive", GetQueuedCompletionStatus(port, &moved, &key, &which, 5000) && moved == 12 && key == 77 && which == &p && same(text, "for", 3) && same(more, " the port", 9));
    say("and of what the program says", PostQueuedCompletionStatus(port, 5, 6, (Overlapped *)7) && GetQueuedCompletionStatus(port, &moved, &key, &which, 0) && moved == 5 && key == 6 && which == (Overlapped *)7);
    PostQueuedCompletionStatus(port, 1, 10, nullptr), PostQueuedCompletionStatus(port, 2, 20, nullptr);
    Entry entries[4] = {};
    u32 count = 0;
    say("several at once", GetQueuedCompletionStatusEx(port, entries, 4, &count, 0, 0) && count == 2 && entries[0].key == 10 && entries[1].bytes == 2);
    WSARecv(two, pieces, 2, nullptr, &flags, &p, nullptr);
    say("a receive that is given up", CancelIoEx((HANDLE)two, &p) && !GetQueuedCompletionStatus(port, &moved, &key, &which, 5000) && which == &p && GetLastError() == 995);
    closesocket(one), closesocket(two), CloseHandle(port), WSACloseEvent(o.event);
}
typedef Piece Bytes;
#define CALLED
#include "../windows/net_routines.h"
static void datagrams()
{
    const Sock one = WSASocketW(INET, DATAGRAM, 17, nullptr, 0, 1), two = socket(INET, DATAGRAM, 0);
    const Address at = bound(two, false), from = bound(one, false);
    char text[16] = {};
    Address who = {};
    int size = sizeof who;
    sendto(one, "a packet", 8, 0, &at, sizeof at);
    say("a datagram and who sent it", recvfrom(two, text, sizeof text, 0, &who, &size) == 8 && same(text, "a packet", 8) && who.port == from.port && who.number == from.number);
    Piece pieces[] = {{3, (char *)"two"}, {6, (char *)" parts"}};
    const Message message = {&at, sizeof at, pieces, 2, {}, 0};
    u32 sent = 0;
    size = sizeof who, who = {};
    say("one of two parts", WSASendMsg(one, &message, 0, &sent, nullptr, nullptr) == 0 && sent == 9 && recvfrom(two, text, sizeof text, 0, &who, &size) == 9 && same(text, "two parts", 9) && who.port == from.port);

    // wsock32.dll goes by winsock.h, where IP_TTL is 7 and IP_MULTICAST_TTL 3. ws2_32.dll has them at 4 and 10.
    int lives = 33, reaches = 5, now = 0, then = 0, now_size = 4, then_size = 4;
    old_setsockopt(one, 0, 7, &lives, 4), old_setsockopt(one, 0, 3, &reaches, 4);
    typedef int (*Get)(Sock, int, int, void *, int *);
    const Get get = (Get)GetProcAddress(LoadLibraryA("wsock32.dll"), "getsockopt"), get_2 = (Get)GetProcAddress(LoadLibraryA("ws2_32.dll"), "getsockopt");
    get_2(one, 0, 4, &now, &now_size), get_2(one, 0, 10, &then, &then_size);
    say("the options of IP by wsock32's numbers", now == 33 && (then & 255) == 5);
    now = 0, now_size = 4;
    say("and by GetProcAddress", get && get(one, 0, 7, &now, &now_size) == 0 && now == 33);
    closesocket(one), closesocket(two);
}
static void names()
{
    Info hint = {}, *found = nullptr;
    hint.family = INET, hint.kind = STREAM, hint.flags = 4; // AI_NUMERICHOST
    say("an address as text", GetAddrInfoW(L"127.0.0.1", L"8080", &hint, &found) == 0 && found && found->address->number == inet_addr("127.0.0.1") && found->address->port == htons(8080)
        && found->length == 16 && found->kind == STREAM);
    if (found) FreeAddrInfoW(found);
    u32 number = 0;
    char text[32] = {};
    say("and back", inet_pton(INET, "10.1.2.3", &number) == 1 && inet_ntop(INET, &number, text, sizeof text) == text && same(text, "10.1.2.3", 9) && inet_pton(INET, "10.1.2", &number) == 0);
    const Sock s = socket(INET, STREAM, 0), door = socket(INET, STREAM, 0);
    const Address at = bound(door, true);
    closesocket(door); // nobody listens there now
    say("nobody at the door", connect(s, &at, sizeof at) == -1 && WSAGetLastError() == REFUSED);
    closesocket(s);
}

static void web() // which is not here: programs that look for news of themselves must hear that at once
{
    HANDLE session = InternetOpenA("test", 0, nullptr, nullptr, 0);
    u32 got = 1, flags = 0;
    say("no web", session && !InternetOpenUrlA(session, "http://localhost/", nullptr, 0, 0, 0) && GetLastError() == 12163 && !InternetConnectA(session, "localhost", 80, nullptr, nullptr, 3, 0, 0)
        && !InternetGetConnectedState(&flags, 0));
    say("and nothing to read", !InternetReadFile(session, &got, 4, &got) && !got && InternetCloseHandle(session));
}

extern "C" void start()
{
    u8 data[512] = {};
    say("WSAStartup", WSAStartup(0x0202, data) == 0 && data[0] == 2 && data[1] == 2);
    threads();
    waiting();
    later();
    routines();
    datagrams();
    names();
    web();
    say("WSACleanup", WSACleanup() == 0);
    ExitProcess(failures);
}
