// Winsock: being told instead of asking. News of a socket comes as a window message or an event, and a read can be left to
// finish later. A helper thread looks at the sockets that need it, in turn with the program's threads.
#include "bridge_net.h"
#include "bridge_pool.h"

#include <cstring>
#include <memory>
#include <poll.h>

struct News { int fd; uint32_t what, error; };
struct Pending { int fd; std::vector<Piece> pieces; uint32_t flags, overlapped, routine, from, from_length; DWORD thread = GetCurrentThreadId(); };
static std::deque<News> news;
static std::vector<Pending> pending;

// A routine of the program is called when its thread waits and lets itself be interrupted. The event is then the program's own.
static void complete(const Pending &p, Outcome outcome)
{
    M32(p.overlapped + 4) = outcome.bytes < 0 ? 0 : static_cast<uint32_t>(outcome.bytes);
    M32(p.overlapped) = static_cast<uint32_t>(outcome.error);
    if (p.routine) return thread_call_later(p.thread, p.routine, {M32(p.overlapped), M32(p.overlapped + 4), p.overlapped, 0});
    if (M32(p.overlapped + 16) & ~1u) SetEvent(object_of(M32(p.overlapped + 16) & ~1u));
    file_call_ended(static_cast<uint32_t>(p.fd), M32(p.overlapped), M32(p.overlapped + 4), p.overlapped);
}
static Outcome receive_from(const Pending &p, Socket &s)
{
    sockaddr_storage from = {};
    Outcome outcome = net_receive(p.fd, s, p.pieces, p.flags, &from, false);
    if (p.from && p.from_length && from.ss_family)
        M32(p.from_length) = static_cast<uint32_t>(net_write_address(reinterpret_cast<sockaddr *>(&from), p.from, static_cast<int>(M32(p.from_length))));
    return outcome;
}
static bool cancel(int fd, uint32_t only) // the read with this OVERLAPPED, or all of them
{
    bool any = false;
    for (size_t i = pending.size(); i--;) {
        const Pending p = pending[i];
        if (p.fd != fd || (only && p.overlapped != only)) continue;
        pending.erase(pending.begin() + static_cast<ptrdiff_t>(i));
        complete(p, {-1, IO_ABORTED}), any = true;
    }
    return any;
}
void net_forget(int fd) { cancel(fd, 0), file_goes(static_cast<uint32_t>(fd)); }
static void bridge_CancelIoEx(Cpu *c)
{
    const bool any = cancel(static_cast<int>(argument(c, 0)), argument(c, 1));
    if (!any) SetLastError(1168); // ERROR_NOT_FOUND: files have always ended
    finish(c, any, 2);
}
static void bridge_CancelIo(Cpu *c) { cancel(static_cast<int>(argument(c, 0)), 0), finish(c, 1, 1); }

static void look_at(int fd, Socket &s)
{
    uint32_t found = 0, error = 0;
    unsigned state = net_state(fd, s);
    if (s.connect_news) found |= NEWS_CONNECT, error = static_cast<uint32_t>(s.failed);
    if (s.listening && state & CAN_READ) found |= NEWS_ACCEPT;
    if (state & CAN_WRITE) found |= NEWS_WRITE;
    if (s.connected || s.kind != SOCK_STREAM) {
        char byte;
        ssize_t waiting = state & CAN_READ ? ::recv(fd, &byte, 1, MSG_PEEK) : -1;
        if (waiting > 0 || (waiting == 0 && s.kind != SOCK_STREAM)) found |= NEWS_READ;
        else if (state & CAN_READ && (waiting == 0 || errno != EAGAIN)) {
            if (waiting < 0) error = static_cast<uint32_t>(rr95_ws_error(errno));
            found |= NEWS_CLOSE; // only after everything it sent has been read
        }
    }
    found &= s.wanted & ~s.told;
    s.told |= found;
    if (found & NEWS_CONNECT) s.connect_news = false;
    for (uint32_t bit = NEWS_CONNECT; found; bit = bit == NEWS_CONNECT ? NEWS_READ : bit == NEWS_OOB ? NEWS_ACCEPT : bit == NEWS_ACCEPT ? NEWS_CLOSE : bit * 2) {
        if (found & bit) news.push_back({fd, bit, bit & (NEWS_CONNECT | NEWS_CLOSE) ? error : 0});
        found &= ~bit;
    }
}
static bool look()
{
    bool watching = !pending.empty();
    for (auto &[fd, s] : net_sockets) {
        watching |= s.wanted != 0;
        if (s.wanted & ~s.told) look_at(fd, s);
    }
    guest_waits_outside(watching);
    for (size_t i = 0; i < pending.size(); ++i) {
        pollfd entry = {pending[i].fd, POLLIN, 0};
        if (::poll(&entry, 1, 0) > 0) return true;
    }
    return !news.empty();
}
static void tell(const News &n)
{
    Socket *s = net_socket(static_cast<uint32_t>(n.fd));
    if (!s || !(s->wanted & n.what)) return;
    if (s->event) {
        s->happened |= n.what;
        s->errors[__builtin_ctz(n.what)] = n.error;
        SetEvent(s->event);
    } else if (s->window)
        PostMessageA(static_cast<HWND>(object_of(s->window)), s->message, static_cast<WPARAM>(n.fd), static_cast<LPARAM>(n.what | n.error << 16));
}
static void start_helper()
{
    static bool started;
    if (started) return;
    started = true;
    guest_helper([]() -> uint32_t {
        for (;;) {
            if (!guest_wait(look, 1000)) continue;
            while (!news.empty()) tell(news.front()), news.pop_front();
            for (size_t i = 0; i < pending.size();) {
                Pending p = pending[i];
                Socket *s = net_socket(static_cast<uint32_t>(p.fd));
                Outcome outcome = s ? receive_from(p, *s) : Outcome{-1, IO_ABORTED};
                if (outcome.bytes < 0 && outcome.error == WSAEWOULDBLOCK) {
                    ++i;
                    continue;
                }
                pending.erase(pending.begin() + static_cast<ptrdiff_t>(i));
                complete(p, outcome);
            }
        }
    });
}

static void choose(Socket &s, uint32_t window, uint32_t message, HANDLE event, uint32_t wanted)
{
    s.window = window, s.message = message, s.event = event, s.wanted = wanted;
    s.told = s.happened = 0;
    s.blocking = false;
    if (wanted) start_helper();
}
static void bridge_WSAAsyncSelect(Cpu *c)
{
    Socket *s = net_socket(argument(c, 0));
    if (!s) return net_fail(c, WSAENOTSOCK, 4);
    if (!IsWindow(static_cast<HWND>(object_of(argument(c, 1))))) return net_fail(c, WSAEINVAL, 4);
    choose(*s, argument(c, 1), argument(c, 2), nullptr, argument(c, 3));
    finish(c, 0, 4);
}
static void bridge_WSAEventSelect(Cpu *c)
{
    Socket *s = net_socket(argument(c, 0));
    if (!s) return net_fail(c, WSAENOTSOCK, 3);
    if (argument(c, 2) && !argument(c, 1)) return net_fail(c, WSAEINVAL, 3);
    choose(*s, 0, 0, argument(c, 1) ? object_of(argument(c, 1)) : nullptr, argument(c, 2));
    finish(c, 0, 3);
}
static void bridge_WSAEnumNetworkEvents(Cpu *c)
{
    Socket *s = net_socket(argument(c, 0));
    uint32_t out = argument(c, 2);
    if (!s) return net_fail(c, WSAENOTSOCK, 3);
    if (!out) return net_fail(c, WSAEFAULT, 3);
    if (argument(c, 1)) ResetEvent(object_of(argument(c, 1)));
    M32(out) = s->happened;
    for (uint32_t i = 0; i < NEWS_COUNT; ++i) M32(out + 4 + 4 * i) = s->happened >> i & 1 ? s->errors[i] : 0;
    s->happened = 0;
    finish(c, 0, 3);
}

// WSABUF is a size, then an address.
static std::vector<Piece> pieces_at(uint32_t list, uint32_t count)
{
    std::vector<Piece> out;
    for (uint32_t i = 0; i < count; ++i) out.push_back({M32(list + 8 * i + 4), M32(list + 8 * i)});
    return out;
}
template <bool To> static void send_pieces(Cpu *c) // WSASend, WSASendTo
{
    const size_t arguments = To ? 9 : 7;
    uint32_t overlapped = argument(c, To ? 7 : 5), routine = argument(c, To ? 8 : 6), sent_at = argument(c, 3);
    Socket *s = net_socket(argument(c, 0));
    if (!s) return net_fail(c, WSAENOTSOCK, arguments);
    sockaddr_storage to;
    socklen_t length = To ? net_address(argument(c, 5), static_cast<int>(argument(c, 6)), to) : 0;
    Outcome outcome = net_send(static_cast<int>(argument(c, 0)), *s, pieces_at(argument(c, 1), argument(c, 2)), argument(c, 4), length ? &to : nullptr, length);
    if (outcome.bytes < 0) return net_finish(c, outcome, arguments);
    if (sent_at) M32(sent_at) = static_cast<uint32_t>(outcome.bytes);
    if (overlapped) complete({static_cast<int>(argument(c, 0)), {}, 0, overlapped, routine, 0, 0}, outcome);
    finish(c, 0, arguments);
}
template <bool From> static void receive_pieces(Cpu *c) // WSARecv, WSARecvFrom
{
    const size_t arguments = From ? 9 : 7;
    uint32_t overlapped = argument(c, From ? 7 : 5), routine = argument(c, From ? 8 : 6), got_at = argument(c, 3), flags_at = argument(c, 4);
    int fd = static_cast<int>(argument(c, 0));
    Socket *s = net_socket(argument(c, 0));
    if (!s) return net_fail(c, WSAENOTSOCK, arguments);
    Pending p = {fd, pieces_at(argument(c, 1), argument(c, 2)), flags_at ? M32(flags_at) : 0, overlapped, routine, From ? argument(c, 5) : 0, From ? argument(c, 6) : 0};
    Outcome outcome;
    if (overlapped) {
        if (!routine && M32(overlapped + 16)) ResetEvent(object_of(M32(overlapped + 16) & ~1u));
        outcome = receive_from(p, *s);
        if (outcome.bytes < 0 && outcome.error == WSAEWOULDBLOCK) {
            M32(overlapped) = 0x103, M32(overlapped + 4) = 0; // STATUS_PENDING
            pending.push_back(p);
            start_helper();
            return net_fail(c, IO_PENDING, arguments);
        }
        if (outcome.bytes >= 0) complete(p, outcome);
    } else {
        sockaddr_storage from = {};
        outcome = net_receive(fd, *s, p.pieces, p.flags, &from, true);
        if (p.from && p.from_length && from.ss_family)
            M32(p.from_length) = static_cast<uint32_t>(net_write_address(reinterpret_cast<sockaddr *>(&from), p.from, static_cast<int>(M32(p.from_length))));
    }
    if (outcome.bytes < 0) return net_finish(c, outcome, arguments);
    if (got_at) M32(got_at) = static_cast<uint32_t>(outcome.bytes);
    if (flags_at) M32(flags_at) = 0;
    finish(c, 0, arguments);
}
static void bridge_WSAGetOverlappedResult(Cpu *c)
{
    uint32_t overlapped = argument(c, 1), wait = argument(c, 3);
    if (wait) net_wait([overlapped] { return M32(overlapped) != 0x103; }, INFINITE);
    if (M32(overlapped) == 0x103) return net_fail(c, IO_INCOMPLETE, 5, 0);
    if (argument(c, 2)) M32(argument(c, 2)) = M32(overlapped + 4);
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    if (M32(overlapped)) return net_fail(c, static_cast<int>(M32(overlapped)), 5, 0);
    finish(c, 1, 5);
}

static void bridge_WSACreateEvent(Cpu *c) { finish(c, number_of(CreateEventA(nullptr, TRUE, FALSE, nullptr)), 0); }
static void bridge_WSASetEvent(Cpu *c) { finish(c, static_cast<uint32_t>(SetEvent(object_of(argument(c, 0)))), 1); }
static void bridge_WSAResetEvent(Cpu *c) { finish(c, static_cast<uint32_t>(ResetEvent(object_of(argument(c, 0)))), 1); }
static void bridge_WSACloseEvent(Cpu *c) { finish(c, static_cast<uint32_t>(CloseHandle(object_of(argument(c, 0)))), 1); }
static void bridge_WSAWaitForMultipleEvents(Cpu *c)
{
    uint32_t count = argument(c, 0);
    if (!count || count > 64) return net_fail(c, ERROR_INVALID_PARAMETER, 5);
    std::vector<HANDLE> handles;
    for (uint32_t i = 0; i < count; ++i) handles.push_back(object_of(M32(argument(c, 1) + i * 4)));
    const BOOL all = argument(c, 2) != 0, alertable = argument(c, 4) != 0;
    if (alertable && thread_calls_run()) return finish(c, WAIT_IO_COMPLETION, 5);
    DWORD result = WAIT_TIMEOUT;
    guest_wait([&, called = thread_is_called()] {
        if (alertable && called()) return result = WAIT_IO_COMPLETION, true;
        return (result = WaitForMultipleObjects(count, handles.data(), all, 0)) != WAIT_TIMEOUT;
    }, argument(c, 3));
    if (result == WAIT_IO_COMPLETION) thread_calls_run();
    finish(c, result, 5);
}

// The answer comes as a message, with the size it needs and an error in its last number.
static void bridge_WSAAsyncGetHostByName(Cpu *c)
{
    static uint32_t next = 0x100;
    uint32_t window = argument(c, 0), message = argument(c, 1), at = argument(c, 3), room = argument(c, 4), task = ++next;
    std::string name = argument(c, 2) ? pointer<char>(argument(c, 2)) : "";
    guest_helper([=]() -> uint32_t {
        Host host = net_look_up(name);
        uint32_t size = host.error ? 0 : net_write_host(host, at, room), error = host.error ? static_cast<uint32_t>(host.error) : size > room ? WSAENOBUFS : 0;
        PostMessageA(static_cast<HWND>(object_of(window)), message, task, static_cast<LPARAM>(size | error << 16));
        return 0;
    });
    finish(c, task, 5);
}
static void bridge_WSACancelAsyncRequest(Cpu *c) { net_fail(c, WSAEALREADY, 1); } // it is about to be answered

BRIDGE_TABLE(guest_bridge_net_events) {
    OWN(WSAAsyncSelect), OWN(WSAEventSelect), OWN(WSAEnumNetworkEvents), {"WSASend", send_pieces<false>}, {"WSASendTo", send_pieces<true>},
    {"WSARecv", receive_pieces<false>}, {"WSARecvFrom", receive_pieces<true>}, OWN(WSAGetOverlappedResult), OWN(WSACreateEvent), OWN(WSASetEvent),
    OWN(WSAResetEvent), OWN(WSACloseEvent), OWN(WSAWaitForMultipleEvents), OWN(WSAAsyncGetHostByName), OWN(WSACancelAsyncRequest), OWN(CancelIoEx), OWN(CancelIo), {nullptr, nullptr},
};
