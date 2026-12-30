// Winsock: names of computers and services, and numbers in text and in the network's order. Asking for a name can take many
// seconds when nobody answers, so it is done beside the program while its other threads go on.
#include "bridge_net.h"

#include <arpa/inet.h>
#include <atomic>
#include <cstring>
#include <ifaddrs.h>
#include <iphlpapi.h>
#include <memory>
#include <net/if.h>
#include <netdb.h>
#include <thread>
#include <unistd.h>

Host net_look_up(const std::string &name)
{
    struct Asked { std::atomic<bool> done{false}; Host host; };
    auto asked = std::make_shared<Asked>();
    std::thread([asked, name] {
        char own[256] = "";
        gethostname(own, sizeof own - 1);
        Host &host = asked->host;
        host.name = name.empty() ? own : name;
        // Games ask for their own computer's name to learn the address to tell the others.
        if (!strcasecmp(host.name.c_str(), own)) {
            ifaddrs *list = nullptr;
            getifaddrs(&list);
            for (ifaddrs *i = list; i; i = i->ifa_next) {
                if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && i->ifa_flags & IFF_UP && !(i->ifa_flags & (IFF_LOOPBACK | IFF_POINTOPOINT)))
                    host.addresses.push_back(reinterpret_cast<sockaddr_in *>(i->ifa_addr)->sin_addr.s_addr);
            }
            freeifaddrs(list);
            if (host.addresses.empty()) host.addresses.push_back(htonl(INADDR_LOOPBACK));
        } else {
            addrinfo hints = {}, *found = nullptr;
            hints.ai_family = AF_INET, hints.ai_socktype = SOCK_STREAM;
            int error = getaddrinfo(host.name.c_str(), nullptr, &hints, &found);
            for (addrinfo *i = found; i; i = i->ai_next) host.addresses.push_back(reinterpret_cast<sockaddr_in *>(i->ai_addr)->sin_addr.s_addr);
            if (found) freeaddrinfo(found);
            if (host.addresses.empty()) host.error = error == EAI_AGAIN ? WSATRY_AGAIN : WSAHOST_NOT_FOUND;
        }
        asked->done = true;
    }).detach();
    net_wait([asked] { return asked->done.load(); }, INFINITE);
    return asked->host;
}

// A hostent of 16 bytes, then its lists, name and addresses. Returns the size it needs, and writes nothing if there is less.
uint32_t net_write_host(const Host &host, uint32_t at, uint32_t room)
{
    auto count = static_cast<uint32_t>(host.addresses.size());
    uint32_t lists = at + 16, numbers = lists + 4 + 4 * (count + 1), name = numbers + 4 * count;
    uint32_t size = name + static_cast<uint32_t>(host.name.size()) + 1 - at;
    if (size > room) return size;
    M32(at) = name, M32(at + 4) = lists, M16(at + 8) = AF_INET, M16(at + 10) = 4, M32(at + 12) = lists + 4;
    M32(lists) = 0; // no other names
    for (uint32_t i = 0; i < count; ++i) M32(lists + 4 + 4 * i) = numbers + 4 * i, M32(numbers + 4 * i) = host.addresses[i];
    M32(lists + 4 + 4 * count) = 0;
    std::memcpy(&M8(name), host.name.c_str(), host.name.size() + 1);
    return size;
}

static uint32_t shared_block() // each call's answer lasts until the next, as on Windows
{
    static uint32_t block;
    return block ? block : block = guest_alloc(1024);
}
static void bridge_gethostbyname(Cpu *c)
{
    Host host = net_look_up(argument(c, 0) ? pointer<char>(argument(c, 0)) : "");
    if (host.addresses.size() > 32) host.addresses.resize(32);
    if (host.error) return net_fail(c, host.error, 1, 0);
    net_write_host(host, shared_block(), 1024);
    finish(c, shared_block(), 1);
}
static void bridge_gethostbyaddr(Cpu *c)
{
    if (argument(c, 2) != AF_INET || argument(c, 1) < 4) return net_fail(c, WSAEAFNOSUPPORT, 3, 0);
    Host host;
    host.addresses.push_back(M32(argument(c, 0)));
    struct Asked { std::atomic<bool> done{false}; char name[NI_MAXHOST] = ""; };
    auto asked = std::make_shared<Asked>();
    std::thread([asked, number = host.addresses[0]] {
        sockaddr_in address = {};
        address.sin_len = sizeof address, address.sin_family = AF_INET, address.sin_addr.s_addr = number;
        if (getnameinfo(reinterpret_cast<sockaddr *>(&address), sizeof address, asked->name, sizeof asked->name, nullptr, 0, NI_NAMEREQD)) *asked->name = 0;
        asked->done = true;
    }).detach();
    net_wait([asked] { return asked->done.load(); }, INFINITE);
    host.name = asked->name;
    if (host.name.empty()) return net_fail(c, WSAHOST_NOT_FOUND, 3, 0);
    net_write_host(host, shared_block(), 1024);
    finish(c, shared_block(), 3);
}

static void bridge_gethostname(Cpu *c)
{
    char name[256] = "";
    ::gethostname(name, sizeof name - 1);
    if (argument(c, 1) <= std::strlen(name) || !argument(c, 0)) return net_fail(c, WSAEFAULT, 2);
    std::strcpy(pointer<char>(argument(c, 0)), name);
    finish(c, 0, 2);
}

// A name, a list of other names (empty), a number, and for a service its protocol.
static uint32_t named_number(const char *name, uint16_t number, const char *protocol)
{
    if (!name) return SetLastError(WSANO_DATA), 0;
    uint32_t at = shared_block();
    M32(at) = at + 32, M32(at + 4) = at + 16, M32(at + 16) = 0, M16(at + 8) = number;
    std::snprintf(pointer<char>(at + 32), 64, "%s", name);
    if (protocol) M32(at + 12) = at + 128, std::snprintf(pointer<char>(at + 128), 64, "%s", protocol);
    return at;
}
static void bridge_getprotobyname(Cpu *c)
{
    protoent *found = ::getprotobyname(pointer<char>(argument(c, 0)));
    finish(c, named_number(found ? found->p_name : nullptr, found ? static_cast<uint16_t>(found->p_proto) : 0, nullptr), 1);
}
static void bridge_getprotobynumber(Cpu *c)
{
    protoent *found = ::getprotobynumber(static_cast<int>(argument(c, 0)));
    finish(c, named_number(found ? found->p_name : nullptr, found ? static_cast<uint16_t>(found->p_proto) : 0, nullptr), 1);
}
static const char *optional_text(uint32_t address) { return address ? pointer<char>(address) : nullptr; }
static void bridge_getservbyname(Cpu *c)
{
    servent *found = ::getservbyname(pointer<char>(argument(c, 0)), optional_text(argument(c, 1)));
    finish(c, named_number(found ? found->s_name : nullptr, found ? static_cast<uint16_t>(found->s_port) : 0, found ? found->s_proto : nullptr), 2);
}
static void bridge_getservbyport(Cpu *c)
{
    servent *found = ::getservbyport(static_cast<int>(argument(c, 0) & 0xffff), optional_text(argument(c, 1)));
    finish(c, named_number(found ? found->s_name : nullptr, found ? static_cast<uint16_t>(found->s_port) : 0, found ? found->s_proto : nullptr), 2);
}

// getaddrinfo. An answer is 32 bytes: flags, family, kind, protocol, size, name, address, next.
static int name_error(int error)
{
    switch (error) {
    case 0: return 0;
    case EAI_AGAIN: return WSATRY_AGAIN;
    case EAI_BADFLAGS: return WSAEINVAL;
    case EAI_FAMILY: return WSAEAFNOSUPPORT;
    case EAI_FAIL: return WSANO_RECOVERY;
    case EAI_MEMORY: return 8;
    case EAI_SERVICE: return 10109; // WSATYPE_NOT_FOUND
    case EAI_SOCKTYPE: return WSAESOCKTNOSUPPORT;
    default: return WSAHOST_NOT_FOUND;
    }
}
static void bridge_getaddrinfo(Cpu *c)
{
    struct Asked { std::atomic<bool> done{false}; std::string name, service; bool has_name, has_service; addrinfo hints = {}, *found = nullptr; int error = 0; };
    auto asked = std::make_shared<Asked>();
    uint32_t hints = argument(c, 2), out = argument(c, 3);
    if ((asked->has_name = argument(c, 0))) asked->name = pointer<char>(argument(c, 0));
    if ((asked->has_service = argument(c, 1))) asked->service = pointer<char>(argument(c, 1));
    if (hints) {
        uint32_t flags = M32(hints), family = M32(hints + 4);
        asked->hints.ai_flags = static_cast<int>(flags & 7) | (flags & 8 ? AI_NUMERICSERV : 0);
        asked->hints.ai_family = family == WINDOWS_INET6 ? AF_INET6 : static_cast<int>(family);
        asked->hints.ai_socktype = static_cast<int>(M32(hints + 8)), asked->hints.ai_protocol = static_cast<int>(M32(hints + 12));
    }
    std::thread([asked] {
        asked->error = getaddrinfo(asked->has_name ? asked->name.c_str() : nullptr, asked->has_service ? asked->service.c_str() : nullptr, &asked->hints, &asked->found);
        asked->done = true;
    }).detach();
    net_wait([asked] { return asked->done.load(); }, INFINITE);
    uint32_t place = out;
    M32(place) = 0;
    for (addrinfo *i = asked->found; i; i = i->ai_next) {
        size_t name = i->ai_canonname ? std::strlen(i->ai_canonname) + 1 : 0;
        uint32_t at = guest_alloc(static_cast<uint32_t>(64 + name));
        std::memset(&M8(at), 0, 64);
        M32(at + 4) = i->ai_family == AF_INET6 ? static_cast<uint32_t>(WINDOWS_INET6) : static_cast<uint32_t>(i->ai_family);
        M32(at + 8) = static_cast<uint32_t>(i->ai_socktype), M32(at + 12) = static_cast<uint32_t>(i->ai_protocol);
        M32(at + 16) = static_cast<uint32_t>(net_write_address(i->ai_addr, at + 32, 28)), M32(at + 24) = at + 32;
        if (name) M32(at + 20) = at + 64, std::memcpy(&M8(at + 64), i->ai_canonname, name);
        M32(place) = at, place = at + 28;
    }
    if (asked->found) freeaddrinfo(asked->found);
    int error = name_error(asked->error);
    SetLastError(static_cast<DWORD>(error));
    finish(c, static_cast<uint32_t>(error), 4);
}
static void bridge_freeaddrinfo(Cpu *c)
{
    for (uint32_t at = argument(c, 0), next; at; at = next) next = M32(at + 28), guest_free(at);
    finish(c, 0, 1);
}
static void bridge_getnameinfo(Cpu *c)
{
    sockaddr_storage address;
    socklen_t length = net_address(argument(c, 0), static_cast<int>(argument(c, 1)), address);
    int error = !length ? EAI_FAMILY : getnameinfo(reinterpret_cast<sockaddr *>(&address), length, argument(c, 2) ? pointer<char>(argument(c, 2)) : nullptr, argument(c, 3),
        argument(c, 4) ? pointer<char>(argument(c, 4)) : nullptr, argument(c, 5), static_cast<int>(argument(c, 6)));
    finish(c, static_cast<uint32_t>(name_error(error)), 7);
}

// The computer's network adapters. The kit has them in its own layout; a 32-bit program's is 376 bytes, with an address of 48
// and a gateway of 24, and here the name, the address and the rest follow it.
static void bridge_GetAdaptersAddresses(Cpu *c)
{
    uint32_t to = argument(c, 3), size_at = argument(c, 4);
    ULONG size = 0;
    if (!size_at) return finish(c, ERROR_INVALID_PARAMETER, 5);
    GetAdaptersAddresses(argument(c, 0), argument(c, 1), nullptr, nullptr, &size);
    std::vector<uint64_t> room(size / 8 + 1);
    auto first = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(room.data());
    ULONG result = GetAdaptersAddresses(argument(c, 0), argument(c, 1), nullptr, first, &size);
    if (result) return finish(c, result, 5);
    enum : uint32_t { ADAPTER = 376, ADDRESS = 48, GATEWAY = 24, NAME = 64, EACH = ADAPTER + ADDRESS + GATEWAY + 2 * 32 + 3 * NAME };
    uint32_t count = 0;
    for (auto *i = first; i; i = i->Next) ++count;
    uint32_t given = M32(size_at);
    M32(size_at) = count * EACH;
    if (!to || given < count * EACH) return finish(c, ERROR_BUFFER_OVERFLOW, 5);
    std::memset(&M8(to), 0, count * EACH);
    uint32_t at = to;
    for (auto *i = first; i; i = i->Next, at += EACH) {
        uint32_t address = at + ADAPTER, gateway = address + ADDRESS, numbers = gateway + GATEWAY, name = numbers + 64, wide = name + NAME;
        M32(at) = ADAPTER, M32(at + 4) = i->IfIndex, M32(at + 8) = i->Next ? at + EACH : 0, M32(at + 12) = name;
        std::snprintf(pointer<char>(name), NAME, "%s", i->AdapterName);
        for (uint32_t n = 0; i->FriendlyName && i->FriendlyName[n] && n < NAME - 1; ++n) M16(wide + 2 * n) = i->FriendlyName[n];
        M32(at + 32) = wide + 2 * NAME - 2, M32(at + 36) = M32(at + 40) = wide; // no suffix, the name as its description too
        std::memcpy(&M8(at + 44), i->PhysicalAddress, 8);
        M32(at + 52) = i->PhysicalAddressLength, M32(at + 56) = i->Flags, M32(at + 60) = i->Mtu, M32(at + 64) = i->IfType, M32(at + 68) = static_cast<uint32_t>(i->OperStatus);
        if (auto *u = i->FirstUnicastAddress) {
            M32(at + 16) = address, M32(address) = ADDRESS, M32(address + 12) = numbers;
            M32(address + 16) = static_cast<uint32_t>(net_write_address(u->Address.lpSockaddr, numbers, 28)), M8(address + 44) = u->OnLinkPrefixLength;
        }
        if (auto *g = i->FirstGatewayAddress) {
            M32(at + 164) = gateway, M32(gateway) = GATEWAY, M32(gateway + 12) = numbers + 32;
            M32(gateway + 16) = static_cast<uint32_t>(net_write_address(g->Address.lpSockaddr, numbers + 32, 28));
        }
    }
    finish(c, 0, 5);
}

static void bridge_inet_addr(Cpu *c)
{
    const char *text = argument(c, 0) ? pointer<char>(argument(c, 0)) : "";
    finish(c, *text ? ::inet_addr(text) : INADDR_NONE, 1);
}
static void bridge_inet_ntoa(Cpu *c)
{
    static uint32_t text;
    if (!text) text = guest_alloc(16);
    in_addr number = {argument(c, 0)};
    ::inet_ntop(AF_INET, &number, pointer<char>(text), 16);
    finish(c, text, 1);
}
static void bridge_inet_pton(Cpu *c)
{
    int family = argument(c, 0) == WINDOWS_INET6 ? AF_INET6 : static_cast<int>(argument(c, 0));
    int result = ::inet_pton(family, pointer<char>(argument(c, 1)), pointer(argument(c, 2)));
    if (result < 0) return net_fail(c, WSAEAFNOSUPPORT, 3);
    finish(c, static_cast<uint32_t>(result), 3);
}
static void bridge_inet_ntop(Cpu *c)
{
    int family = argument(c, 0) == WINDOWS_INET6 ? AF_INET6 : static_cast<int>(argument(c, 0));
    if (!::inet_ntop(family, pointer(argument(c, 1)), pointer<char>(argument(c, 2)), argument(c, 3))) return net_fail(c, WSAEINVAL, 4, 0);
    finish(c, argument(c, 2), 4);
}
static void swap_16(Cpu *c) { finish(c, __builtin_bswap16(static_cast<uint16_t>(argument(c, 0))), 1); }
static void swap_32(Cpu *c) { finish(c, __builtin_bswap32(argument(c, 0)), 1); }

BRIDGE_TABLE(guest_bridge_net_names) {
    OWN(gethostbyname), OWN(gethostbyaddr), OWN(gethostname), OWN(getprotobyname), OWN(getprotobynumber), OWN(getservbyname), OWN(getservbyport),
    {"getaddrinfo", bridge_getaddrinfo}, {"freeaddrinfo", bridge_freeaddrinfo}, OWN(getnameinfo), OWN(inet_addr), OWN(inet_ntoa), OWN(inet_pton), OWN(inet_ntop),
    OWN(GetAdaptersAddresses), {"htons", swap_16}, {"ntohs", swap_16}, {"htonl", swap_32}, {"ntohl", swap_32}, {nullptr, nullptr},
};
