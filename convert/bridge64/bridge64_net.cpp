// Winsock for a 64-bit program: making, joining, waiting for, reading and writing sockets. See bridge_net.cpp for a 32-bit one.
#include "bridge64_net.h"
#include "../../kit/src/platform/posix/network.h"

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

std::unordered_map<int, Socket64> net_sockets64;

// Windows gives up on a computer that does not answer after three tries, 21 seconds. The Mac takes 75.
static const uint32_t CONNECT_LIMIT = 21000;

int net_fails64(int error) { return SetLastError(static_cast<DWORD>(error)), -1; }
int net_answer64(int result) { return result < 0 ? net_fails64(rr95_ws_error(errno)) : result; }
Socket64 *net_socket64(uint64_t number)
{
    auto found = number > INT32_MAX ? net_sockets64.end() : net_sockets64.find(static_cast<int>(number));
    return found == net_sockets64.end() ? net_fails64(WSAENOTSOCK), nullptr : &found->second;
}
static int finished(Outcome64 outcome) { return outcome.bytes < 0 ? net_fails64(outcome.error) : static_cast<int>(outcome.bytes); }
#define KNOWN(number) \
    const int fd = static_cast<int>(number); \
    Socket64 *s = net_socket64(number); \
    if (!s) return -1

bool net_wait64(std::function<bool()> ready, uint32_t milliseconds, const char *what)
{
    guest_waits_outside(true);
    const bool done = guest_wait(std::move(ready), milliseconds, {what});
    guest_waits_outside(false);
    return done;
}

unsigned net_state64(int fd, Socket64 &s)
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

socklen_t net_address64(const void *from, int length, sockaddr_storage &out)
{
    out = {};
    auto bytes = static_cast<const uint8_t *>(from);
    uint16_t family = 0;
    if (!from || length < 16) return 0;
    std::memcpy(&family, bytes, 2);
    if (family == AF_INET) {
        auto in = reinterpret_cast<sockaddr_in *>(&out);
        in->sin_len = sizeof *in, in->sin_family = AF_INET;
        std::memcpy(&in->sin_port, bytes + 2, 6);
        return sizeof *in;
    }
    if (family != WINDOWS_INET6 || length < 28) return 0;
    auto in = reinterpret_cast<sockaddr_in6 *>(&out);
    in->sin6_len = sizeof *in, in->sin6_family = AF_INET6;
    std::memcpy(&in->sin6_port, bytes + 2, 26);
    return sizeof *in;
}
int net_write_address64(const sockaddr *from, void *to, int capacity) // but for the family, both systems have the same bytes
{
    uint8_t windows[28] = {};
    const bool six = from->sa_family == AF_INET6;
    const int size = six ? 28 : 16;
    const uint16_t family = six ? WINDOWS_INET6 : from->sa_family;
    std::memcpy(windows, &family, 2);
    if (six || from->sa_family == AF_INET) std::memcpy(windows + 2, reinterpret_cast<const uint8_t *>(from) + 2, six ? 26 : 6);
    if (to && capacity > 0) std::memcpy(to, windows, static_cast<size_t>(std::min(capacity, size)));
    return size;
}
void net_give_address64(const sockaddr_storage &from, const AddressOut64 &to)
{
    if (to.address && to.size && from.ss_family) *to.size = net_write_address64(reinterpret_cast<const sockaddr *>(&from), to.address, *to.size);
}

static int host_flags(uint32_t flags) { return static_cast<int>(flags & 7); } // MSG_OOB, MSG_PEEK and MSG_DONTROUTE have the same numbers
static std::vector<iovec> host_pieces(const std::vector<Piece64> &pieces, size_t skip)
{
    std::vector<iovec> out;
    for (const Piece64 &p : pieces) {
        const size_t drop = std::min<size_t>(skip, p.size);
        skip -= drop;
        if (p.size > drop) out.push_back({p.data + drop, p.size - drop});
    }
    if (out.empty()) out.push_back({nullptr, 0});
    return out;
}
static size_t total_size(const std::vector<Piece64> &pieces)
{
    size_t size = 0;
    for (const Piece64 &p : pieces) size += p.size;
    return size;
}

static bool can_talk(int fd, Socket64 &s)
{
    if (s.connecting) net_state64(fd, s);
    return s.connected || s.kind != SOCK_STREAM;
}

Outcome64 net_receive64(int fd, Socket64 &s, const std::vector<Piece64> &pieces, uint32_t flags, sockaddr_storage *from, bool may_wait)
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
        if (!net_wait64([fd] { pollfd e = {fd, POLLIN, 0}; return ::poll(&e, 1, 0) != 0; }, s.receive_limit ? s.receive_limit : INFINITE, "something from the network")) return {-1, WSAETIMEDOUT};
        if (!net_sockets64.count(fd)) return {-1, WSAEINTR}; // another thread closed it
    }
}

Outcome64 net_send64(int fd, Socket64 &s, const std::vector<Piece64> &pieces, uint32_t flags, const sockaddr_storage *to, socklen_t to_length)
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
        if (!net_wait64([fd] { pollfd e = {fd, POLLOUT, 0}; return ::poll(&e, 1, 0) != 0; }, s.send_limit ? s.send_limit : INFINITE, "room to send")) return {-1, WSAETIMEDOUT};
        if (!net_sockets64.count(fd)) return {-1, WSAEINTR};
    }
}

static int adopt(int fd, int kind)
{
    int yes = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    net_sockets64[fd] = {};
    net_sockets64[fd].kind = kind;
    return fd;
}

// The number of no socket fills all eight bytes, as -1 does.
static int64_t own_socket(int family, int kind, int protocol)
{
    if (family == WINDOWS_INET6) family = AF_INET6;
    else if (family != AF_INET) return net_fails64(WSAEAFNOSUPPORT); // IPX, Bluetooth and others that games do without
    int fd = ::socket(family, kind, protocol);
    if (fd >= FD_SETSIZE) ::close(fd), errno = EMFILE, fd = -1;
    return fd < 0 ? net_answer64(fd) : adopt(fd, kind);
}
static int64_t own_WSASocketW(int family, int kind, int protocol, void *, unsigned, DWORD) { return own_socket(family, kind, protocol); }
static int own_closesocket(uint64_t number)
{
    KNOWN(number);
    (void)s;
    net_forget64(fd);
    net_sockets64.erase(fd);
    return net_answer64(::close(fd));
}

static int own_WSAStartup(WORD asked, WSADATA *out)
{
    if (!out) return WSAEFAULT;
    *out = {};
    out->wVersion = (asked & 0xff) > 2 || !asked ? 0x0202 : asked, out->wHighVersion = 0x0202;
    std::strcpy(out->szDescription, "WinSock 2.0"), std::strcpy(out->szSystemStatus, "Running");
    return 0;
}

static int set_mode(int fd, Socket64 &s, uint32_t command, u_int *at)
{
    if (!at) return net_fails64(WSAEFAULT);
    if (command == 0x8004667e) { // FIONBIO. A socket that tells its news by message cannot go back to waiting.
        if (!*at && s.wanted) return net_fails64(WSAEINVAL);
        s.blocking = !*at;
        return 0;
    }
    if (command == 0x4004667f) { // FIONREAD
        int bytes = 0;
        if (::ioctl(fd, FIONREAD, &bytes)) return net_answer64(-1);
        return *at = static_cast<u_int>(bytes), 0;
    }
    if (command == 0x40047307) return *at = 1, 0; // SIOCATMARK: no urgent data waits
    return net_fails64(WSAEOPNOTSUPP);
}
static int own_ioctlsocket(uint64_t number, uint32_t command, u_int *at)
{
    KNOWN(number);
    return set_mode(fd, *s, command, at);
}
static int own_WSAIoctl(uint64_t number, DWORD command, void *in, DWORD, void *out, DWORD, DWORD *given, OVERLAPPED *, void *)
{
    KNOWN(number);
    if (given) *given = 0;
    if (command == 0x98000004) { // SIO_KEEPALIVE_VALS
        const int on = in && *static_cast<u_int *>(in);
        return net_answer64(::setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on));
    }
    if (command == 0x9800000c) return 0; // SIO_UDP_CONNRESET
    const bool setting = command == 0x8004667e;
    const int result = set_mode(fd, *s, command, static_cast<u_int *>(setting ? in : out));
    if (!result && given && !setting) *given = 4;
    return result;
}

// Most options have the same numbers on both, as both took them from the first sockets.
enum : uint32_t { LINGER_SECONDS = 0x80, DONT_LINGER = 0xffffff7f, ONLY_ME = 0xfffffffb, SEND_LIMIT = 0x1005, RECEIVE_LIMIT = 0x1006, LARGEST = 0x2003 };
static int host_option(int level, uint32_t name) { return level == IPPROTO_IP && name == 14 ? 28 /* IP_DONTFRAG */ : static_cast<int>(name); }
static int own_setsockopt(uint64_t number, int level, uint32_t name, const void *from, int length)
{
    KNOWN(number);
    if (!from || length <= 0) return net_fails64(WSAEFAULT);
    uint32_t value = 0;
    std::memcpy(&value, from, static_cast<size_t>(std::min(length, 4)));
    int plain = static_cast<int>(value);
    if (level != SOL_SOCKET) return net_answer64(::setsockopt(fd, level, host_option(level, name), length < 4 ? &plain : from, static_cast<socklen_t>(std::max(length, 4))));
    if (name == RECEIVE_LIMIT || name == SEND_LIMIT) return (name == SEND_LIMIT ? s->send_limit : s->receive_limit) = value, 0;
    if (name == ONLY_ME || (name >= 0x7000 && name < 0x7100)) return 0; // the Mac does this already; AcceptEx's housekeeping
    if (name == LINGER_SECONDS || name == DONT_LINGER) { // two numbers of 16 bits
        const linger wait = {name == LINGER_SECONDS && value & 0xffff, static_cast<int>(value >> 16)};
        return net_answer64(::setsockopt(fd, SOL_SOCKET, SO_LINGER_SEC, &wait, sizeof wait));
    }
    if (name == SO_REUSEADDR && s->kind == SOCK_DGRAM) ::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &plain, sizeof plain); // several games on one Mac
    if (name == SO_SNDBUF || name == SO_RCVBUF) { // the Mac refuses sizes that Windows takes
        while (::setsockopt(fd, SOL_SOCKET, static_cast<int>(name), &plain, sizeof plain) && errno == ENOBUFS && plain > 4096) plain /= 2;
        return 0;
    }
    return net_answer64(::setsockopt(fd, SOL_SOCKET, static_cast<int>(name), &plain, sizeof plain));
}
static int own_getsockopt(uint64_t number, int level, uint32_t name, void *to, int *length)
{
    KNOWN(number);
    if (!to || !length || *length <= 0) return net_fails64(WSAEFAULT);
    uint32_t value = 0;
    if (level != SOL_SOCKET || (name != SO_ERROR && name != RECEIVE_LIMIT && name != SEND_LIMIT && name != LARGEST && name != ONLY_ME && name != LINGER_SECONDS && name != DONT_LINGER)) {
        auto size = static_cast<socklen_t>(*length);
        const int result = ::getsockopt(fd, level, host_option(level, name), to, &size);
        if (!result) *length = static_cast<int>(size);
        return net_answer64(result);
    }
    if (name == SO_ERROR) {
        net_state64(fd, *s);
        int error = 0;
        socklen_t size = sizeof error;
        ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size);
        value = static_cast<uint32_t>(s->failed ? s->failed : rr95_ws_error(error));
        s->failed = 0;
    } else if (name == RECEIVE_LIMIT || name == SEND_LIMIT) value = name == SEND_LIMIT ? s->send_limit : s->receive_limit;
    else if (name == LARGEST) value = 65507;
    else if (name != ONLY_ME) {
        linger wait = {};
        socklen_t size = sizeof wait;
        ::getsockopt(fd, SOL_SOCKET, SO_LINGER_SEC, &wait, &size);
        value = name == DONT_LINGER ? !wait.l_onoff : (wait.l_onoff ? 1u : 0u) | static_cast<uint32_t>(wait.l_linger) << 16;
    }
    *length = std::min(*length, 4);
    std::memcpy(to, &value, static_cast<size_t>(*length));
    return 0;
}

// winsock.h, which programs for wsock32.dll have, numbers the options of IP otherwise than ws2tcpip.h does for ws2_32.dll. Microsoft's
// page "IPPROTO_IP Socket Options" says so, and that each library goes by its own.
#include "winsock_1.h"
static int own_setsockopt_1(uint64_t number, int level, uint32_t name, const void *from, int length)
{
    return own_setsockopt(number, level, level == IPPROTO_IP ? option_of_winsock_1(name) : name, from, length);
}
static int own_getsockopt_1(uint64_t number, int level, uint32_t name, void *to, int *length)
{
    return own_getsockopt(number, level, level == IPPROTO_IP ? option_of_winsock_1(name) : name, to, length);
}

static int own_bind(uint64_t number, const void *address, int size)
{
    KNOWN(number);
    (void)s;
    sockaddr_storage mine;
    const socklen_t length = net_address64(address, size, mine);
    if (!length) return net_fails64(WSAEFAULT);
    kit_network_own_address(&mine);
    return net_answer64(::bind(fd, reinterpret_cast<sockaddr *>(&mine), length));
}
static int own_listen(uint64_t number, int waiting)
{
    KNOWN(number);
    const int result = ::listen(fd, waiting < 0 || waiting > SOMAXCONN ? SOMAXCONN : waiting);
    s->listening |= !result;
    return net_answer64(result);
}
static int own_shutdown(uint64_t number, int how)
{
    KNOWN(number);
    (void)s;
    return net_answer64(::shutdown(fd, how));
}

static int own_connect(uint64_t number, const void *to, int size)
{
    KNOWN(number);
    sockaddr_storage address;
    const socklen_t length = net_address64(to, size, address);
    if (!length) return net_fails64(to && size >= 16 ? WSAEAFNOSUPPORT : WSAEFAULT);
    if (s->connecting && net_state64(fd, *s) == 0) return net_fails64(WSAEALREADY);
    if (s->connected && s->kind == SOCK_STREAM) return net_fails64(WSAEISCONN);
    int result;
    do result = ::connect(fd, reinterpret_cast<sockaddr *>(&address), length);
    while (result < 0 && errno == EINTR);
    if (s->kind != SOCK_STREAM) return net_answer64(result);
    s->told &= ~static_cast<uint32_t>(NEWS_CONNECT | NEWS_WRITE | NEWS_READ | NEWS_CLOSE);
    s->refused = false, s->failed = 0;
    if (!result) s->connected = s->connect_news = true;
    else if (errno == EINPROGRESS) s->connecting = true;
    else if (s->blocking) return net_answer64(result);
    else s->failed = rr95_ws_error(errno), s->refused = s->connect_news = true; // Windows never knows at once
    if (!s->blocking) return s->connected && !s->wanted ? 0 : net_fails64(WSAEWOULDBLOCK);
    auto settled = [fd] {
        auto now = net_sockets64.find(fd);
        return now == net_sockets64.end() || net_state64(fd, now->second);
    };
    if (s->connecting && !net_wait64(settled, CONNECT_LIMIT, "another computer to answer")) return net_fails64(WSAETIMEDOUT);
    if (!net_sockets64.count(fd)) return net_fails64(WSAEINTR);
    if (!s->refused) return 0;
    s->refused = false;
    return net_fails64(std::exchange(s->failed, 0));
}
static int own_WSAConnect(uint64_t number, const void *to, int size, void *, void *, void *, void *) { return own_connect(number, to, size); }

static int64_t own_accept(uint64_t number, void *to, int *size)
{
    KNOWN(number);
    if (!s->listening) return net_fails64(WSAEINVAL);
    sockaddr_storage address = {};
    int made;
    for (;;) {
        socklen_t length = sizeof address;
        made = ::accept(fd, reinterpret_cast<sockaddr *>(&address), &length);
        s->told &= ~static_cast<uint32_t>(NEWS_ACCEPT);
        if (made >= 0 || (errno != EAGAIN && errno != EINTR)) break;
        if (errno == EINTR) continue;
        if (!s->blocking) break;
        net_wait64([fd] { pollfd e = {fd, POLLIN, 0}; return ::poll(&e, 1, 0) != 0; }, INFINITE, "another computer to call");
        if (!net_sockets64.count(fd)) return net_fails64(WSAEINTR);
    }
    if (made < 0) return net_answer64(made);
    const Socket64 parent = *s; // the new one starts with the settings of the one that listens
    adopt(made, parent.kind);
    Socket64 &child = net_sockets64[made];
    child = parent;
    child.listening = false, child.connected = true, child.told = child.happened = 0;
    net_give_address64(address, {to, size});
    return made;
}
static int64_t own_WSAAccept(uint64_t number, void *to, int *size, void *, uint64_t) { return own_accept(number, to, size); }

static int own_send(uint64_t number, char *data, uint32_t size, uint32_t flags)
{
    KNOWN(number);
    return finished(net_send64(fd, *s, {{size, data}}, flags, nullptr, 0));
}
static int own_sendto(uint64_t number, char *data, uint32_t size, uint32_t flags, const void *address, int address_size)
{
    KNOWN(number);
    sockaddr_storage to;
    const socklen_t length = net_address64(address, address_size, to);
    if (address && !length) return net_fails64(WSAEFAULT);
    return finished(net_send64(fd, *s, {{size, data}}, flags, length && s->kind != SOCK_STREAM ? &to : nullptr, length));
}
static int own_recv(uint64_t number, char *data, uint32_t size, uint32_t flags)
{
    KNOWN(number);
    return finished(net_receive64(fd, *s, {{size, data}}, flags, nullptr, true));
}
static int own_recvfrom(uint64_t number, char *data, uint32_t size, uint32_t flags, void *address, int *address_size)
{
    KNOWN(number);
    sockaddr_storage from = {};
    const Outcome64 outcome = net_receive64(fd, *s, {{size, data}}, flags, &from, true);
    net_give_address64(from, {address, address_size});
    return finished(outcome);
}
template <auto Ask> static int name_of(uint64_t number, void *to, int *size)
{
    KNOWN(number);
    (void)s;
    if (!to || !size) return net_fails64(WSAEFAULT);
    sockaddr_storage address = {};
    socklen_t length = sizeof address;
    const int result = Ask(fd, reinterpret_cast<sockaddr *>(&address), &length);
    if (!result) net_give_address64(address, {to, size});
    return net_answer64(result);
}

// A set is a count and up to 64 sockets, not one bit for each.
struct SocketSet { uint32_t count; uint64_t all[64]; };
static int own_select(int, SocketSet *read, SocketSet *write, SocketSet *except, const int32_t *limit_at)
{
    SocketSet *const sets[3] = {read, write, except};
    const unsigned states[3] = {CAN_READ, CAN_WRITE, HAS_FAILED};
    std::vector<uint64_t> asked[3], ready[3];
    for (int i = 0; i < 3; ++i) {
        for (uint32_t n = 0; sets[i] && n < sets[i]->count; ++n) {
            asked[i].push_back(sets[i]->all[n]);
            if (!net_socket64(asked[i].back())) return -1;
        }
    }
    if (asked[0].empty() && asked[1].empty() && asked[2].empty()) return net_fails64(WSAEINVAL);
    uint32_t limit = INFINITE;
    if (limit_at) {
        if (limit_at[0] < 0 || limit_at[1] < 0) return net_fails64(WSAEINVAL);
        limit = static_cast<uint32_t>(std::min<int64_t>(int64_t{limit_at[0]} * 1000 + (limit_at[1] + 999) / 1000, INT32_MAX));
    }
    int count = 0;
    auto look = [&] {
        count = 0;
        for (int i = 0; i < 3; ++i) {
            ready[i].clear();
            for (uint64_t number : asked[i]) {
                auto s = net_sockets64.find(static_cast<int>(number));
                if (s != net_sockets64.end() && net_state64(s->first, s->second) & states[i]) ready[i].push_back(number), ++count;
            }
        }
        return count != 0;
    };
    if (!look() && limit) net_wait64(look, limit, "news of a socket");
    for (int i = 0; i < 3; ++i) {
        if (!sets[i]) continue;
        sets[i]->count = static_cast<uint32_t>(ready[i].size());
        std::copy(ready[i].begin(), ready[i].end(), sets[i]->all);
    }
    return count;
}
static int own___WSAFDIsSet(uint64_t number, const SocketSet *set) { return set && std::find(set->all, set->all + set->count, number) != set->all + set->count; }

// POLLRDNORM and the others have their own numbers. A place with no socket is left out.
struct PollEntry { uint64_t number; int16_t events, happened; };
enum : int { SEES_READ = 0x100, SEES_WRITE = 0x10, SEES_ERROR = 1, SEES_END = 2, SEES_NOTHING = 4 };
static int own_WSAPoll(PollEntry *entries, ULONG count, int milliseconds)
{
    if (!entries || !count) return net_fails64(WSAEINVAL);
    int found = 0;
    auto look = [&] {
        found = 0;
        for (ULONG i = 0; i < count; ++i) {
            PollEntry &entry = entries[i];
            entry.happened = 0;
            if (static_cast<int64_t>(entry.number) < 0) continue;
            auto s = net_sockets64.find(static_cast<int>(entry.number));
            int what = 0;
            if (s == net_sockets64.end()) what = SEES_NOTHING;
            else {
                const unsigned state = net_state64(s->first, s->second);
                if (state & HAS_FAILED && s->second.refused) what = SEES_ERROR | SEES_END | (entry.events & SEES_WRITE);
                else what = (state & CAN_READ ? entry.events & SEES_READ : 0) | (state & CAN_WRITE ? entry.events & SEES_WRITE : 0);
                pollfd now = {s->first, POLLIN, 0};
                char byte;
                if (s->second.connected && state & CAN_READ && ::poll(&now, 1, 0) > 0 && now.revents & POLLHUP && ::recv(s->first, &byte, 1, MSG_PEEK) <= 0) what |= SEES_END;
            }
            entry.happened = static_cast<int16_t>(what), found += what != 0;
        }
        return found != 0;
    };
    if (!look() && milliseconds) net_wait64(look, milliseconds < 0 ? INFINITE : static_cast<uint32_t>(milliseconds), "news of a socket");
    return found;
}

static int own_WSAGetLastError() { return static_cast<int>(GetLastError()); }
static void own_WSASetLastError(int error) { SetLastError(static_cast<DWORD>(error)); }
static int own_WSACleanup() { return 0; }
static BOOL own_WSAIsBlocking() { return FALSE; }

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
// Old programs import by number.
#define NUMBERED(number, name) OWN64(name), SAME64("WS2_32#" number, own_##name)
BRIDGE_TABLE64(guest_net64) {
    SAME64("WSOCK32!setsockopt", own_setsockopt_1), SAME64("WSOCK32!getsockopt", own_getsockopt_1),
    NUMBERED("1", accept), NUMBERED("2", bind), NUMBERED("3", closesocket), NUMBERED("4", connect), SAME64("getpeername", name_of<::getpeername>),
    SAME64("WS2_32#5", name_of<::getpeername>), SAME64("getsockname", name_of<::getsockname>), SAME64("WS2_32#6", name_of<::getsockname>), NUMBERED("7", getsockopt),
    NUMBERED("10", ioctlsocket), NUMBERED("13", listen), NUMBERED("16", recv), NUMBERED("17", recvfrom), NUMBERED("18", select), NUMBERED("19", send),
    NUMBERED("20", sendto), NUMBERED("21", setsockopt), NUMBERED("22", shutdown), NUMBERED("23", socket), NUMBERED("111", WSAGetLastError),
    NUMBERED("112", WSASetLastError), NUMBERED("115", WSAStartup), NUMBERED("116", WSACleanup), NUMBERED("151", __WSAFDIsSet), OWN64(WSASocketW),
    SAME64("WSASocketA", own_WSASocketW), OWN64(WSAIoctl), OWN64(WSAConnect), OWN64(WSAAccept), OWN64(WSAPoll), OWN64(WSAIsBlocking), {nullptr, nullptr, nullptr},
};
