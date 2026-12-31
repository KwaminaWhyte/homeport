// Winsock: making, joining, waiting for, reading and writing sockets.
#include "bridge_net.h"
#include "../../kit/src/platform/posix/network.h"

#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

std::unordered_map<int, Socket> net_sockets;

// Windows gives up on a computer that does not answer after three tries, 21 seconds. The Mac takes 75.
static const uint32_t CONNECT_LIMIT = 21000;

Socket *net_socket(uint32_t number)
{
    auto found = net_sockets.find(static_cast<int>(number));
    return found == net_sockets.end() ? nullptr : &found->second;
}
void net_fail(Cpu *c, int error, size_t arguments, uint32_t result)
{
    SetLastError(static_cast<DWORD>(error));
    finish(c, result, arguments);
}
void net_finish(Cpu *c, Outcome outcome, size_t arguments)
{
    if (outcome.bytes < 0) return net_fail(c, outcome.error, arguments);
    finish(c, static_cast<uint32_t>(outcome.bytes), arguments);
}
static void answer(Cpu *c, int result, size_t arguments) { net_finish(c, {result, result < 0 ? rr95_ws_error(errno) : 0}, arguments); }
#define KNOWN(arguments) \
    int fd = static_cast<int>(argument(c, 0)); \
    Socket *s = net_socket(argument(c, 0)); \
    if (!s) return net_fail(c, WSAENOTSOCK, arguments)

bool net_wait(std::function<bool()> ready, uint32_t milliseconds)
{
    guest_waits_outside(true);
    bool done = guest_wait(std::move(ready), milliseconds);
    guest_waits_outside(false);
    return done;
}

unsigned net_state(int fd, Socket &s)
{
    if (s.refused) return HAS_FAILED;
    bool stream = s.kind == SOCK_STREAM;
    if (stream && !s.connecting && !s.connected && !s.listening) return 0;
    pollfd entry = {fd, POLLIN | POLLOUT | POLLPRI, 0};
    if (::poll(&entry, 1, 0) <= 0) return 0;
    if (s.connecting) {
        if (!(entry.revents & (POLLOUT | POLLERR | POLLHUP))) return 0;
        int error = 0;
        socklen_t size = sizeof error;
        sockaddr_storage peer;
        socklen_t length = sizeof peer;
        if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size)) error = errno;
        if (!error && ::getpeername(fd, reinterpret_cast<sockaddr *>(&peer), &length)) error = ECONNREFUSED;
        s.connecting = false, s.connect_news = true;
        s.connected = !error, s.refused = error != 0, s.failed = error ? rr95_ws_error(error) : 0;
        if (s.refused) return HAS_FAILED;
    }
    unsigned state = 0;
    if (entry.revents & (POLLIN | POLLHUP | POLLERR)) state |= CAN_READ;
    if (!s.listening && entry.revents & (POLLOUT | POLLHUP | POLLERR)) state |= CAN_WRITE;
    if (entry.revents & POLLPRI) state |= HAS_FAILED; // urgent data goes to the same list
    return state;
}

socklen_t net_address(uint32_t guest, int length, sockaddr_storage &out)
{
    out = {};
    if (!guest || length < 16) return 0;
    if (M16(guest) == AF_INET) {
        auto in = reinterpret_cast<sockaddr_in *>(&out);
        in->sin_len = sizeof *in, in->sin_family = AF_INET, in->sin_port = M16(guest + 2), in->sin_addr.s_addr = M32(guest + 4);
        return sizeof *in;
    }
    if (M16(guest) != WINDOWS_INET6 || length < 28) return 0;
    auto in = reinterpret_cast<sockaddr_in6 *>(&out);
    in->sin6_len = sizeof *in, in->sin6_family = AF_INET6, in->sin6_port = M16(guest + 2), in->sin6_flowinfo = M32(guest + 4);
    std::memcpy(&in->sin6_addr, &M8(guest + 8), 16);
    in->sin6_scope_id = M32(guest + 24);
    return sizeof *in;
}

int net_write_address(const sockaddr *from, uint32_t guest, int capacity)
{
    uint8_t windows[28] = {};
    int size = from->sa_family == AF_INET6 ? 28 : 16;
    auto put = [&](size_t at, const void *data, size_t bytes) { std::memcpy(windows + at, data, bytes); };
    uint16_t family = from->sa_family == AF_INET6 ? WINDOWS_INET6 : from->sa_family;
    put(0, &family, 2);
    if (from->sa_family == AF_INET) {
        auto in = reinterpret_cast<const sockaddr_in *>(from);
        put(2, &in->sin_port, 2), put(4, &in->sin_addr, 4);
    } else if (from->sa_family == AF_INET6) {
        auto in = reinterpret_cast<const sockaddr_in6 *>(from);
        put(2, &in->sin6_port, 2), put(4, &in->sin6_flowinfo, 4), put(8, &in->sin6_addr, 16), put(24, &in->sin6_scope_id, 4);
    }
    if (guest && capacity > 0) std::memcpy(&M8(guest), windows, static_cast<size_t>(std::min(capacity, size)));
    return size;
}

static int host_flags(uint32_t flags) // MSG_OOB, MSG_PEEK and MSG_DONTROUTE have the same numbers
{
    return static_cast<int>(flags & 7);
}
static std::vector<iovec> host_pieces(const std::vector<Piece> &pieces, size_t skip)
{
    std::vector<iovec> out;
    for (const Piece &p : pieces) {
        size_t drop = std::min<size_t>(skip, p.size);
        skip -= drop;
        if (p.size > drop) out.push_back({&M8(p.address) + drop, p.size - drop});
    }
    if (out.empty()) out.push_back({nullptr, 0});
    return out;
}
static size_t total_size(const std::vector<Piece> &pieces)
{
    size_t size = 0;
    for (const Piece &p : pieces) size += p.size;
    return size;
}

static bool can_talk(int fd, Socket &s)
{
    if (s.connecting) net_state(fd, s);
    return s.connected || s.kind != SOCK_STREAM;
}

Outcome net_receive(int fd, Socket &s, const std::vector<Piece> &pieces, uint32_t flags, sockaddr_storage *from, bool may_wait)
{
    if (!can_talk(fd, s)) return {-1, WSAENOTCONN};
    const bool whole = flags & 8 && s.kind == SOCK_STREAM && s.blocking && may_wait; // MSG_WAITALL
    const size_t wanted = total_size(pieces);
    size_t got = 0;
    for (;;) {
        std::vector<iovec> parts = host_pieces(pieces, got);
        msghdr message = {};
        message.msg_iov = parts.data(), message.msg_iovlen = static_cast<int>(parts.size());
        if (from) message.msg_name = from, message.msg_namelen = sizeof *from;
        ssize_t bytes = ::recvmsg(fd, &message, host_flags(flags));
        if (bytes >= 0) {
            if (!(flags & 2)) s.told &= ~static_cast<uint32_t>(NEWS_READ);
            if (message.msg_flags & MSG_TRUNC && s.kind == SOCK_DGRAM) return {-1, WSAEMSGSIZE};
            got += static_cast<size_t>(bytes);
            if (!whole || !bytes || got >= wanted) return {static_cast<int64_t>(got), 0};
            continue;
        }
        if (errno == EINTR) continue;
        if (errno == ECONNREFUSED && s.kind == SOCK_DGRAM) return {-1, WSAECONNRESET};
        if (errno != EAGAIN) return {-1, rr95_ws_error(errno)};
        s.told &= ~static_cast<uint32_t>(NEWS_READ);
        if (!s.blocking || !may_wait) return {-1, WSAEWOULDBLOCK};
        if (!net_wait([fd] { pollfd e = {fd, POLLIN, 0}; return ::poll(&e, 1, 0) != 0; }, s.receive_limit ? s.receive_limit : INFINITE)) return {-1, WSAETIMEDOUT};
        if (!net_socket(static_cast<uint32_t>(fd))) return {-1, WSAEINTR}; // another thread closed it
    }
}

Outcome net_send(int fd, Socket &s, const std::vector<Piece> &pieces, uint32_t flags, const sockaddr_storage *to, socklen_t to_length)
{
    if (!can_talk(fd, s)) return {-1, WSAENOTCONN};
    const size_t wanted = total_size(pieces);
    size_t sent = 0;
    for (;;) {
        std::vector<iovec> parts = host_pieces(pieces, sent);
        msghdr message = {};
        message.msg_iov = parts.data(), message.msg_iovlen = static_cast<int>(parts.size());
        if (to) message.msg_name = const_cast<sockaddr_storage *>(to), message.msg_namelen = to_length;
        ssize_t bytes = ::sendmsg(fd, &message, host_flags(flags));
        if (bytes >= 0) {
            sent += static_cast<size_t>(bytes);
            if (sent >= wanted || s.kind != SOCK_STREAM) return {static_cast<int64_t>(sent), 0};
            continue; // Windows sends all of it, or as much as there is room for
        }
        if (errno == EINTR) continue;
        if (errno == EPIPE) return {-1, WSAECONNRESET};
        if (errno != EAGAIN && !(errno == ENOBUFS && s.kind == SOCK_DGRAM)) return {-1, rr95_ws_error(errno)};
        if (!s.blocking) {
            if (sent) return {static_cast<int64_t>(sent), 0};
            s.told &= ~static_cast<uint32_t>(NEWS_WRITE);
            return {-1, WSAEWOULDBLOCK};
        }
        if (!net_wait([fd] { pollfd e = {fd, POLLOUT, 0}; return ::poll(&e, 1, 0) != 0; }, s.send_limit ? s.send_limit : INFINITE)) return {-1, WSAETIMEDOUT};
        if (!net_socket(static_cast<uint32_t>(fd))) return {-1, WSAEINTR};
    }
}

static int adopt(int fd, int kind)
{
    int yes = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    net_sockets[fd] = {};
    net_sockets[fd].kind = kind;
    return fd;
}

template <int Arguments> static void make_socket(Cpu *c) // WSASocket has more, for things there are none of here
{
    int family = static_cast<int>(argument(c, 0)), kind = static_cast<int>(argument(c, 1)), protocol = static_cast<int>(argument(c, 2));
    if (family == WINDOWS_INET6) family = AF_INET6;
    else if (family != AF_INET) return net_fail(c, WSAEAFNOSUPPORT, Arguments); // IPX, NetBIOS and others long gone
    int fd = ::socket(family, kind, protocol);
    if (fd >= FD_SETSIZE) ::close(fd), errno = EMFILE, fd = -1;
    if (fd >= 0) adopt(fd, kind);
    answer(c, fd, Arguments);
}

static void bridge_closesocket(Cpu *c)
{
    KNOWN(1);
    (void)s;
    net_forget(fd);
    net_sockets.erase(fd);
    answer(c, ::close(fd), 1);
}

static void bridge_WSAStartup(Cpu *c)
{
    uint32_t out = argument(c, 1);
    if (!out) return finish(c, WSAEFAULT, 2);
    std::memset(&M8(out), 0, 400);
    uint32_t asked = argument(c, 0) & 0xffff;
    M16(out) = static_cast<uint16_t>((asked & 0xff) > 2 || !asked ? 0x0202 : asked);
    M16(out + 2) = 0x0202, M16(out + 390) = 1024, M16(out + 392) = 65467;
    std::strcpy(pointer<char>(out + 4), "Sockets");
    std::strcpy(pointer<char>(out + 4 + 257), "Running");
    finish(c, 0, 2);
}

static uint32_t set_mode(int fd, Socket &s, uint32_t command, uint32_t at, int &error)
{
    if (!at) return error = WSAEFAULT, 0xffffffffu;
    if (command == 0x8004667e) { // FIONBIO. A socket that tells its news by message cannot go back to waiting.
        if (!M32(at) && s.wanted) return error = WSAEINVAL, 0xffffffffu;
        s.blocking = !M32(at);
        return 0;
    }
    if (command == 0x4004667f) { // FIONREAD
        int bytes = 0;
        if (::ioctl(fd, FIONREAD, &bytes)) return error = rr95_ws_error(errno), 0xffffffffu;
        M32(at) = static_cast<uint32_t>(bytes);
        return 0;
    }
    if (command == 0x40047307) return M32(at) = 1, 0; // SIOCATMARK: no urgent data waits
    return error = WSAEOPNOTSUPP, 0xffffffffu;
}
static void bridge_ioctlsocket(Cpu *c)
{
    KNOWN(3);
    int error = 0;
    uint32_t result = set_mode(fd, *s, argument(c, 1), argument(c, 2), error);
    if (error) return net_fail(c, error, 3);
    finish(c, result, 3);
}
static void bridge_WSAIoctl(Cpu *c)
{
    KNOWN(9);
    uint32_t command = argument(c, 1), in = argument(c, 2), out = argument(c, 4);
    if (argument(c, 6)) M32(argument(c, 6)) = 0;
    if (command == 0x98000004) { // SIO_KEEPALIVE_VALS
        int on = in ? M32(in) != 0 : 0;
        return answer(c, ::setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on), 9);
    }
    if (command == 0x9800000c) return finish(c, 0, 9); // SIO_UDP_CONNRESET
    int error = 0;
    uint32_t result = set_mode(fd, *s, command, command == 0x8004667e ? in : out, error);
    if (error) return net_fail(c, error, 9);
    if (argument(c, 6) && command != 0x8004667e) M32(argument(c, 6)) = 4;
    finish(c, result, 9);
}

// Most options have the same numbers on both, as both took them from the first sockets.
enum : uint32_t { LINGER_SECONDS = 0x80, DONT_LINGER = 0xffffff7f, ONLY_ME = 0xfffffffb, SEND_LIMIT = 0x1005, RECEIVE_LIMIT = 0x1006, LARGEST = 0x2003 };
static int host_option(int level, uint32_t name) { return level == IPPROTO_IP && name == 14 ? 28 /* IP_DONTFRAG */ : static_cast<int>(name); }
static void bridge_setsockopt(Cpu *c)
{
    KNOWN(5);
    int level = static_cast<int>(argument(c, 1)), length = static_cast<int>(argument(c, 4));
    uint32_t name = argument(c, 2), at = argument(c, 3);
    if (!at || length <= 0) return net_fail(c, WSAEFAULT, 5);
    uint32_t value = length >= 4 ? M32(at) : length >= 2 ? M16(at) : M8(at);
    if (level == SOL_SOCKET) {
        if (name == RECEIVE_LIMIT || name == SEND_LIMIT) return (name == SEND_LIMIT ? s->send_limit : s->receive_limit) = value, finish(c, 0, 5);
        if (name == ONLY_ME || (name >= 0x7000 && name < 0x7100)) return finish(c, 0, 5); // the Mac does this already; AcceptEx's housekeeping
        if (name == LINGER_SECONDS || name == DONT_LINGER) { // two numbers of 16 bits
            linger wait = {name == LINGER_SECONDS && value & 0xffff, static_cast<int>(value >> 16)};
            return answer(c, ::setsockopt(fd, SOL_SOCKET, SO_LINGER_SEC, &wait, sizeof wait), 5);
        }
        int number = static_cast<int>(value);
        if (name == SO_REUSEADDR && s->kind == SOCK_DGRAM) ::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &number, sizeof number); // several games on one Mac
        if (name == SO_SNDBUF || name == SO_RCVBUF) { // the Mac refuses sizes that Windows takes
            while (::setsockopt(fd, SOL_SOCKET, static_cast<int>(name), &number, sizeof number) && errno == ENOBUFS && number > 4096) number /= 2;
            return finish(c, 0, 5);
        }
        return answer(c, ::setsockopt(fd, SOL_SOCKET, static_cast<int>(name), &number, sizeof number), 5);
    }
    if (length < 4) return answer(c, ::setsockopt(fd, level, host_option(level, name), &value, sizeof value), 5);
    answer(c, ::setsockopt(fd, level, host_option(level, name), pointer(at), static_cast<socklen_t>(length)), 5);
}
static void bridge_getsockopt(Cpu *c)
{
    KNOWN(5);
    int level = static_cast<int>(argument(c, 1));
    uint32_t name = argument(c, 2), at = argument(c, 3), length_at = argument(c, 4);
    if (!at || !length_at || !M32(length_at)) return net_fail(c, WSAEFAULT, 5);
    uint32_t value = 0;
    if (level == SOL_SOCKET && name == SO_ERROR) {
        net_state(fd, *s);
        int error = 0;
        socklen_t size = sizeof error;
        ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size);
        value = s->failed ? static_cast<uint32_t>(s->failed) : error ? static_cast<uint32_t>(rr95_ws_error(error)) : 0;
        s->failed = 0;
    } else if (level == SOL_SOCKET && (name == RECEIVE_LIMIT || name == SEND_LIMIT)) value = name == SEND_LIMIT ? s->send_limit : s->receive_limit;
    else if (level == SOL_SOCKET && name == LARGEST) value = 65507;
    else if (level == SOL_SOCKET && name == ONLY_ME) value = 0;
    else if (level == SOL_SOCKET && (name == LINGER_SECONDS || name == DONT_LINGER)) {
        linger wait = {};
        socklen_t size = sizeof wait;
        ::getsockopt(fd, SOL_SOCKET, SO_LINGER_SEC, &wait, &size);
        value = name == DONT_LINGER ? !wait.l_onoff : (wait.l_onoff ? 1u : 0u) | static_cast<uint32_t>(wait.l_linger) << 16;
    } else {
        auto size = static_cast<socklen_t>(M32(length_at));
        int result = ::getsockopt(fd, level, host_option(level, name), pointer(at), &size);
        if (!result) M32(length_at) = size;
        return answer(c, result, 5);
    }
    uint32_t size = std::min(M32(length_at), 4u);
    std::memcpy(&M8(at), &value, size);
    M32(length_at) = size;
    finish(c, 0, 5);
}

static void bridge_bind(Cpu *c)
{
    KNOWN(3);
    (void)s;
    sockaddr_storage address;
    socklen_t length = net_address(argument(c, 1), static_cast<int>(argument(c, 2)), address);
    if (!length) return net_fail(c, WSAEFAULT, 3);
    kit_network_own_address(&address);
    answer(c, ::bind(fd, reinterpret_cast<sockaddr *>(&address), length), 3);
}
static void bridge_listen(Cpu *c)
{
    KNOWN(2);
    int result = ::listen(fd, static_cast<int>(std::min(argument(c, 1), static_cast<uint32_t>(SOMAXCONN))));
    if (!result) s->listening = true;
    answer(c, result, 2);
}
static void bridge_shutdown(Cpu *c)
{
    KNOWN(2);
    (void)s;
    answer(c, ::shutdown(fd, static_cast<int>(argument(c, 1))), 2);
}

template <int Arguments> static void connect_to(Cpu *c)
{
    KNOWN(Arguments);
    sockaddr_storage address;
    socklen_t length = net_address(argument(c, 1), static_cast<int>(argument(c, 2)), address);
    if (!length) return net_fail(c, argument(c, 1) && argument(c, 2) >= 16 ? WSAEAFNOSUPPORT : WSAEFAULT, Arguments);
    if (s->connecting && net_state(fd, *s) == 0) return net_fail(c, WSAEALREADY, Arguments);
    if (s->connected && s->kind == SOCK_STREAM) return net_fail(c, WSAEISCONN, Arguments);
    int result;
    do result = ::connect(fd, reinterpret_cast<sockaddr *>(&address), length);
    while (result < 0 && errno == EINTR);
    if (s->kind != SOCK_STREAM) return answer(c, result, Arguments);
    s->told &= ~static_cast<uint32_t>(NEWS_CONNECT | NEWS_WRITE | NEWS_READ | NEWS_CLOSE);
    s->refused = false, s->failed = 0;
    if (!result) s->connected = s->connect_news = true;
    else if (errno == EINPROGRESS) s->connecting = true;
    else if (s->blocking) return answer(c, result, Arguments);
    else s->failed = rr95_ws_error(errno), s->refused = s->connect_news = true; // Windows never knows at once
    if (!s->blocking) return s->connected && !s->wanted ? finish(c, 0, Arguments) : net_fail(c, WSAEWOULDBLOCK, Arguments);
    if (s->connecting && !net_wait([fd] {
            Socket *now = net_socket(static_cast<uint32_t>(fd));
            return !now || net_state(fd, *now);
        }, CONNECT_LIMIT)) return net_fail(c, WSAETIMEDOUT, Arguments);
    if (!net_socket(static_cast<uint32_t>(fd))) return net_fail(c, WSAEINTR, Arguments);
    if (!s->refused) return finish(c, 0, Arguments);
    int error = s->failed;
    s->refused = false, s->failed = 0;
    net_fail(c, error, Arguments);
}

template <int Arguments> static void accept_one(Cpu *c)
{
    KNOWN(Arguments);
    if (!s->listening) return net_fail(c, WSAEINVAL, Arguments);
    sockaddr_storage address = {};
    int made;
    for (;;) {
        socklen_t length = sizeof address;
        made = ::accept(fd, reinterpret_cast<sockaddr *>(&address), &length);
        s->told &= ~static_cast<uint32_t>(NEWS_ACCEPT);
        if (made >= 0 || (errno != EAGAIN && errno != EINTR)) break;
        if (errno == EINTR) continue;
        if (!s->blocking) break;
        net_wait([fd] { pollfd e = {fd, POLLIN, 0}; return ::poll(&e, 1, 0) != 0; }, INFINITE);
        if (!net_socket(static_cast<uint32_t>(fd))) return net_fail(c, WSAEINTR, Arguments);
    }
    if (made < 0) return answer(c, made, Arguments);
    Socket parent = *s; // the new one starts with the settings of the one that listens
    adopt(made, parent.kind);
    Socket &child = net_sockets[made];
    child = parent;
    child.listening = false, child.connected = true, child.told = child.happened = 0;
    if (argument(c, 1) && argument(c, 2)) M32(argument(c, 2)) = static_cast<uint32_t>(net_write_address(reinterpret_cast<sockaddr *>(&address), argument(c, 1), static_cast<int>(M32(argument(c, 2)))));
    finish(c, static_cast<uint32_t>(made), Arguments);
}

static void bridge_send(Cpu *c)
{
    KNOWN(4);
    net_finish(c, net_send(fd, *s, {{argument(c, 1), argument(c, 2)}}, argument(c, 3), nullptr, 0), 4);
}
static void bridge_sendto(Cpu *c)
{
    KNOWN(6);
    sockaddr_storage to;
    socklen_t length = net_address(argument(c, 4), static_cast<int>(argument(c, 5)), to);
    if (argument(c, 4) && !length) return net_fail(c, WSAEFAULT, 6);
    net_finish(c, net_send(fd, *s, {{argument(c, 1), argument(c, 2)}}, argument(c, 3), length && s->kind != SOCK_STREAM ? &to : nullptr, length), 6);
}
static void bridge_recv(Cpu *c)
{
    KNOWN(4);
    net_finish(c, net_receive(fd, *s, {{argument(c, 1), argument(c, 2)}}, argument(c, 3), nullptr, true), 4);
}
static void bridge_recvfrom(Cpu *c)
{
    KNOWN(6);
    uint32_t at = argument(c, 4), length_at = argument(c, 5);
    sockaddr_storage from = {};
    Outcome outcome = net_receive(fd, *s, {{argument(c, 1), argument(c, 2)}}, argument(c, 3), &from, true);
    if (at && length_at && from.ss_family) M32(length_at) = static_cast<uint32_t>(net_write_address(reinterpret_cast<sockaddr *>(&from), at, static_cast<int>(M32(length_at))));
    net_finish(c, outcome, 6);
}

template <auto Ask> static void name_of(Cpu *c) // getsockname, getpeername
{
    KNOWN(3);
    (void)s;
    if (!argument(c, 1) || !argument(c, 2)) return net_fail(c, WSAEFAULT, 3);
    sockaddr_storage address = {};
    socklen_t length = sizeof address;
    int result = Ask(fd, reinterpret_cast<sockaddr *>(&address), &length);
    if (!result) M32(argument(c, 2)) = static_cast<uint32_t>(net_write_address(reinterpret_cast<sockaddr *>(&address), argument(c, 1), static_cast<int>(M32(argument(c, 2)))));
    answer(c, result, 3);
}

// A set is a count and up to 64 sockets, not one bit for each.
static void bridge_select(Cpu *c)
{
    const uint32_t lists[3] = {argument(c, 1), argument(c, 2), argument(c, 3)}, limit_at = argument(c, 4);
    const unsigned states[3] = {CAN_READ, CAN_WRITE, HAS_FAILED};
    std::vector<uint32_t> asked[3], ready[3];
    for (int i = 0; i < 3; ++i) {
        for (uint32_t n = 0; lists[i] && n < M32(lists[i]); ++n) {
            asked[i].push_back(M32(lists[i] + 4 + 4 * n));
            if (!net_socket(asked[i].back())) return net_fail(c, WSAENOTSOCK, 5);
        }
    }
    if (asked[0].empty() && asked[1].empty() && asked[2].empty()) return net_fail(c, WSAEINVAL, 5);
    uint32_t limit = INFINITE;
    if (limit_at) {
        auto seconds = static_cast<int32_t>(M32(limit_at)), micros = static_cast<int32_t>(M32(limit_at + 4));
        if (seconds < 0 || micros < 0) return net_fail(c, WSAEINVAL, 5);
        limit = static_cast<uint32_t>(std::min<int64_t>(int64_t{seconds} * 1000 + (micros + 999) / 1000, INT32_MAX));
    }
    uint32_t count = 0;
    net_wait([&] {
        count = 0;
        for (int i = 0; i < 3; ++i) {
            ready[i].clear();
            for (uint32_t number : asked[i]) {
                Socket *s = net_socket(number);
                if (s && net_state(static_cast<int>(number), *s) & states[i]) ready[i].push_back(number), ++count;
            }
        }
        return count != 0;
    }, limit);
    for (int i = 0; i < 3; ++i) {
        if (!lists[i]) continue;
        M32(lists[i]) = static_cast<uint32_t>(ready[i].size());
        for (uint32_t n = 0; n < ready[i].size(); ++n) M32(lists[i] + 4 + 4 * n) = ready[i][n];
    }
    finish(c, count, 5);
}
static void bridge_WSAFDIsSet(Cpu *c)
{
    uint32_t list = argument(c, 1), found = 0;
    for (uint32_t i = 0; list && i < M32(list); ++i) found |= M32(list + 4 + 4 * i) == argument(c, 0);
    finish(c, found, 2);
}

static void bridge_WSAGetLastError(Cpu *c) { finish(c, GetLastError(), 0); }
static void bridge_WSASetLastError(Cpu *c)
{
    SetLastError(argument(c, 0));
    finish(c, 0, 1);
}
static void bridge_WSACleanup(Cpu *c) { finish(c, 0, 0); }
template <uint32_t Result, int Arguments> static void always(Cpu *c) { finish(c, Result, Arguments); }

// winsock.h, which programs for wsock32.dll have, numbers the options of IP otherwise than ws2tcpip.h does for ws2_32.dll. Microsoft's
// page "IPPROTO_IP Socket Options" says so, and that each library goes by its own.
#include "winsock_1.h"
template <void (*Call)(Cpu *)> static void for_winsock_1(Cpu *c)
{
    if (argument(c, 1) == IPPROTO_IP) M32(c->esp + 12) = option_of_winsock_1(argument(c, 2)); // the arguments are the called function's own
    Call(c);
}

BRIDGE_TABLE(guest_bridge_net) {
    {"WSOCK32!setsockopt", for_winsock_1<bridge_setsockopt>}, {"WSOCK32!getsockopt", for_winsock_1<bridge_getsockopt>},
    OWN(WSAStartup), OWN(WSACleanup), OWN(WSAGetLastError), OWN(WSASetLastError), {"socket", make_socket<3>}, {"WSASocketA", make_socket<6>},
    {"WSASocketW", make_socket<6>}, OWN(closesocket), OWN(ioctlsocket), OWN(WSAIoctl), {"setsockopt", bridge_setsockopt}, {"getsockopt", bridge_getsockopt},
    OWN(bind), OWN(listen), OWN(shutdown), {"connect", connect_to<3>}, {"WSAConnect", connect_to<7>}, {"accept", accept_one<3>}, {"WSAAccept", accept_one<5>},
    OWN(send), OWN(sendto), OWN(recv), OWN(recvfrom), {"getsockname", name_of<::getsockname>}, {"getpeername", name_of<::getpeername>},
    OWN(select), {"__WSAFDIsSet", bridge_WSAFDIsSet}, {"WSAIsBlocking", always<0, 0>}, {"WSACancelBlockingCall", always<0, 0>},
    {"WSASetBlockingHook", always<0, 1>}, {"WSAUnhookBlockingHook", always<0, 0>}, {nullptr, nullptr},
};
