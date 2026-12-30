// Winsock for a 64-bit program: being told instead of asking. News of a socket comes as a window message, an event or through a
// completion port, and a read can be left to finish later. See bridge_net_events.cpp for a 32-bit program's.
#include "bridge64_net.h"

#include <poll.h>

struct News { int fd; uint32_t what, error; };
struct Later { OVERLAPPED *overlapped; uint64_t routine; DWORD thread = GetCurrentThreadId(); }; // where the end of a call is told
struct Pending { int fd; std::vector<Piece64> pieces; uint32_t flags; Later later; AddressOut64 from; };
static std::deque<News> news;
static std::vector<Pending> pending;
static const uint64_t STILL_PENDING = 0x103; // STATUS_PENDING

// The low bit of an event says that no completion port shall hear of it.
static HANDLE event_of(const OVERLAPPED *o) { return reinterpret_cast<HANDLE>(reinterpret_cast<uint64_t>(o->hEvent) & ~1ull); }
// A routine of the program is called when its thread waits and lets itself be interrupted. Then nobody else hears of it, and the event is the program's own.
static void complete(int fd, const Later &later, Outcome64 outcome)
{
    OVERLAPPED *o = later.overlapped;
    o->InternalHigh = outcome.bytes < 0 ? 0 : static_cast<uint32_t>(outcome.bytes);
    o->Internal = static_cast<uint32_t>(outcome.error);
    if (later.routine) return thread_call_later(later.thread, later.routine, {o->Internal, o->InternalHigh, reinterpret_cast<uint64_t>(o), 0});
    if (event_of(o)) SetEvent(event_of(o));
    if (!(reinterpret_cast<uint64_t>(o->hEvent) & 1)) port_tell64(static_cast<uint64_t>(fd), static_cast<uint32_t>(outcome.error), static_cast<uint32_t>(o->InternalHigh), o);
}
static Outcome64 receive_from(const Pending &p, Socket64 &s)
{
    sockaddr_storage from = {};
    Outcome64 outcome = net_receive64(p.fd, s, p.pieces, p.flags, &from, false);
    net_give_address64(from, p.from);
    return outcome;
}
static BOOL forget(int fd, const OVERLAPPED *only)
{
    BOOL any = FALSE;
    for (size_t i = pending.size(); i--;) {
        const Pending p = pending[i];
        if (p.fd != fd || (only && p.later.overlapped != only)) continue;
        pending.erase(pending.begin() + static_cast<ptrdiff_t>(i));
        complete(fd, p.later, {-1, IO_ABORTED}), any = TRUE;
    }
    return any;
}
void net_forget64(int fd) { forget(fd, nullptr); }

static void look_at(int fd, Socket64 &s)
{
    uint32_t found = 0, error = 0;
    const unsigned state = net_state64(fd, s);
    if (s.connect_news) found |= NEWS_CONNECT, error = static_cast<uint32_t>(s.failed);
    if (s.listening && state & CAN_READ) found |= NEWS_ACCEPT;
    if (state & CAN_WRITE) found |= NEWS_WRITE;
    if (s.connected || s.kind != SOCK_STREAM) {
        char byte;
        const ssize_t waiting = state & CAN_READ ? ::recv(fd, &byte, 1, MSG_PEEK) : -1;
        if (waiting > 0 || (waiting == 0 && s.kind != SOCK_STREAM)) found |= NEWS_READ;
        else if (state & CAN_READ && (waiting == 0 || errno != EAGAIN)) {
            if (waiting < 0) error = static_cast<uint32_t>(rr95_ws_error(errno));
            found |= NEWS_CLOSE; // only after everything it sent has been read
        }
    }
    found &= s.wanted & ~s.told;
    s.told |= found;
    if (found & NEWS_CONNECT) s.connect_news = false;
    for (uint32_t bit : {NEWS_CONNECT, NEWS_READ, NEWS_WRITE, NEWS_OOB, NEWS_ACCEPT, NEWS_CLOSE})
        if (found & bit) news.push_back({fd, bit, bit & (NEWS_CONNECT | NEWS_CLOSE) ? error : 0});
}
static bool look()
{
    bool watching = !pending.empty();
    for (auto &[fd, s] : net_sockets64) {
        watching |= s.wanted != 0;
        if (s.wanted & ~s.told) look_at(fd, s);
    }
    guest_waits_outside(watching);
    for (const Pending &p : pending) {
        pollfd entry = {p.fd, POLLIN, 0};
        if (::poll(&entry, 1, 0) > 0) return true;
    }
    return !news.empty();
}
static void tell(const News &n)
{
    auto found = net_sockets64.find(n.fd);
    if (found == net_sockets64.end() || !(found->second.wanted & n.what)) return;
    Socket64 &s = found->second;
    if (s.event) {
        s.happened |= n.what;
        s.errors[__builtin_ctz(n.what)] = n.error;
        SetEvent(s.event);
    } else if (s.window) PostMessageA(s.window, s.message, static_cast<WPARAM>(n.fd), static_cast<LPARAM>(n.what | n.error << 16));
}
static void start_helper()
{
    static bool started;
    if (std::exchange(started, true)) return;
    guest_helper([]() -> uint32_t {
        for (;;) {
            if (!guest_wait(look, 1000, {"news of the program's sockets"})) continue;
            while (!news.empty()) tell(news.front()), news.pop_front();
            for (size_t i = 0; i < pending.size();) {
                const Pending p = pending[i];
                auto s = net_sockets64.find(p.fd);
                const Outcome64 outcome = s != net_sockets64.end() ? receive_from(p, s->second) : Outcome64{-1, IO_ABORTED};
                if (outcome.bytes < 0 && outcome.error == WSAEWOULDBLOCK) {
                    ++i;
                    continue;
                }
                pending.erase(pending.begin() + static_cast<ptrdiff_t>(i));
                complete(p.fd, p.later, outcome);
            }
        }
    });
}

static int choose(Socket64 &s, HWND window, uint32_t message, HANDLE event, uint32_t wanted)
{
    s.window = window, s.message = message, s.event = event, s.wanted = wanted;
    s.told = s.happened = 0;
    s.blocking = false;
    if (wanted) start_helper();
    return 0;
}
static int own_WSAAsyncSelect(uint64_t number, HWND window, UINT message, uint32_t wanted)
{
    Socket64 *s = net_socket64(number);
    if (!s) return -1;
    return IsWindow(window) ? choose(*s, window, message, nullptr, wanted) : net_fails64(WSAEINVAL);
}
static int own_WSAEventSelect(uint64_t number, HANDLE event, uint32_t wanted)
{
    Socket64 *s = net_socket64(number);
    if (!s) return -1;
    return wanted && !event ? net_fails64(WSAEINVAL) : choose(*s, nullptr, 0, event, wanted);
}
struct NetworkEvents { uint32_t happened, errors[NEWS_COUNT]; };
static int own_WSAEnumNetworkEvents(uint64_t number, HANDLE event, NetworkEvents *out)
{
    Socket64 *s = net_socket64(number);
    if (!s) return -1;
    if (!out) return net_fails64(WSAEFAULT);
    if (event) ResetEvent(event);
    out->happened = std::exchange(s->happened, 0);
    for (uint32_t i = 0; i < NEWS_COUNT; ++i) out->errors[i] = out->happened >> i & 1 ? s->errors[i] : 0;
    return 0;
}

static int own_WSASendTo(uint64_t number, const Piece64 *pieces, DWORD count, DWORD *sent, uint32_t flags, const void *address, int size, OVERLAPPED *overlapped, uint64_t routine)
{
    Socket64 *s = net_socket64(number);
    if (!s) return -1;
    const int fd = static_cast<int>(number);
    sockaddr_storage to;
    const socklen_t length = address ? net_address64(address, size, to) : 0;
    const Outcome64 outcome = net_send64(fd, *s, {pieces, pieces + count}, flags, length ? &to : nullptr, length);
    if (outcome.bytes < 0) return net_fails64(outcome.error);
    if (sent) *sent = static_cast<DWORD>(outcome.bytes);
    if (overlapped) complete(fd, {overlapped, routine}, outcome);
    return 0;
}
static int own_WSASend(uint64_t number, const Piece64 *pieces, DWORD count, DWORD *sent, uint32_t flags, OVERLAPPED *overlapped, uint64_t routine)
    { return own_WSASendTo(number, pieces, count, sent, flags, nullptr, 0, overlapped, routine); }
struct Message64 { const void *address; int size; const Piece64 *pieces; DWORD count; Piece64 control; uint32_t flags; }; // WSAMSG
static int own_WSASendMsg(uint64_t number, const Message64 *message, uint32_t flags, DWORD *sent, OVERLAPPED *overlapped, uint64_t routine) // the control part names a network card: the Mac chooses
    { return message ? own_WSASendTo(number, message->pieces, message->count, sent, flags, message->address, message->size, overlapped, routine) : net_fails64(WSAEFAULT); }
static int own_WSARecvFrom(uint64_t number, const Piece64 *pieces, DWORD count, DWORD *got, DWORD *flags, void *address, int *size, OVERLAPPED *overlapped, uint64_t routine)
{
    Socket64 *s = net_socket64(number);
    if (!s) return -1;
    const Pending p = {static_cast<int>(number), {pieces, pieces + count}, flags ? *flags : 0, {overlapped, routine}, {address, size}};
    Outcome64 outcome;
    if (overlapped) {
        if (!routine && event_of(overlapped)) ResetEvent(event_of(overlapped));
        outcome = receive_from(p, *s);
        if (outcome.bytes < 0 && outcome.error == WSAEWOULDBLOCK) {
            overlapped->Internal = STILL_PENDING, overlapped->InternalHigh = 0;
            pending.push_back(p);
            start_helper();
            return net_fails64(IO_PENDING);
        }
        if (outcome.bytes >= 0) complete(p.fd, p.later, outcome);
    } else {
        sockaddr_storage from = {};
        outcome = net_receive64(p.fd, *s, p.pieces, p.flags, &from, true);
        net_give_address64(from, p.from);
    }
    if (outcome.bytes < 0) return net_fails64(outcome.error);
    if (got) *got = static_cast<DWORD>(outcome.bytes);
    if (flags) *flags = 0;
    return 0;
}
static int own_WSARecv(uint64_t number, const Piece64 *pieces, DWORD count, DWORD *got, DWORD *flags, OVERLAPPED *overlapped, uint64_t routine)
    { return own_WSARecvFrom(number, pieces, count, got, flags, nullptr, nullptr, overlapped, routine); }
static BOOL own_WSAGetOverlappedResult(uint64_t, OVERLAPPED *o, DWORD *bytes, BOOL wait, DWORD *flags)
{
    if (wait) net_wait64([o] { return o->Internal != STILL_PENDING; }, INFINITE, "a read from the network");
    if (o->Internal == STILL_PENDING) return SetLastError(IO_INCOMPLETE), FALSE;
    if (bytes) *bytes = static_cast<DWORD>(o->InternalHigh);
    if (flags) *flags = 0;
    if (o->Internal) return SetLastError(static_cast<DWORD>(o->Internal)), FALSE;
    return TRUE;
}
static BOOL own_CancelIoEx(uint64_t file, const OVERLAPPED *only) { return forget(static_cast<int>(file), only) ? TRUE : (SetLastError(1168 /* ERROR_NOT_FOUND */), FALSE); }
static BOOL own_CancelIo(uint64_t file) { return forget(static_cast<int>(file), nullptr), TRUE; }

static HANDLE own_WSACreateEvent() { return CreateEventA(nullptr, TRUE, FALSE, nullptr); }
static DWORD own_WSAWaitForMultipleEvents(DWORD count, const HANDLE *events, BOOL all, DWORD milliseconds, BOOL alertable)
{
    if (!count || count > 64) return SetLastError(ERROR_INVALID_PARAMETER), WAIT_FAILED;
    if (alertable && thread_calls_run()) return WAIT_IO_COMPLETION;
    DWORD result = WAIT_TIMEOUT;
    net_wait64([&, called = thread_is_called()] {
        if (alertable && called()) return result = WAIT_IO_COMPLETION, true;
        return (result = WaitForMultipleObjects(count, events, all, 0)) != WAIT_TIMEOUT;
    }, milliseconds, "an event of the network");
    if (result == WAIT_IO_COMPLETION) thread_calls_run();
    return result;
}

// The answer comes as a message, with the size it needs and an error in its last number.
static HANDLE own_WSAAsyncGetHostByName(HWND window, UINT message, const char *name, char *out, int room)
{
    static uint64_t next = 0x100;
    const uint64_t task = ++next;
    guest_helper([=, asked = std::string(name ? name : "")]() -> uint32_t {
        const Host64 host = net_look_up64(asked);
        const uint32_t size = host.error ? 0 : net_write_host64(host, out, static_cast<uint32_t>(room));
        const uint32_t error = host.error ? static_cast<uint32_t>(host.error) : size > static_cast<uint32_t>(room) ? WSAENOBUFS : 0;
        PostMessageA(window, message, task, static_cast<LPARAM>(size | error << 16));
        return 0;
    });
    return reinterpret_cast<HANDLE>(task);
}
static int own_WSACancelAsyncRequest(HANDLE) { return net_fails64(WSAEALREADY); } // it is about to be answered

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_net_events64) {
    OWN64(WSAAsyncSelect), SAME64("WS2_32#101", own_WSAAsyncSelect), OWN64(WSAEventSelect), OWN64(WSAEnumNetworkEvents), OWN64(WSASend), OWN64(WSASendTo), OWN64(WSASendMsg),
    OWN64(WSARecv), OWN64(WSARecvFrom), OWN64(WSAGetOverlappedResult), OWN64(CancelIoEx), OWN64(CancelIo), OWN64(WSACreateEvent), SAME64("WSASetEvent", SetEvent),
    SAME64("WSAResetEvent", ResetEvent), SAME64("WSACloseEvent", CloseHandle), OWN64(WSAWaitForMultipleEvents), OWN64(WSAAsyncGetHostByName),
    SAME64("WS2_32#103", own_WSAAsyncGetHostByName), OWN64(WSACancelAsyncRequest), {nullptr, nullptr, nullptr},
};
