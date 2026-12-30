// Winsock for a 64-bit program: names of computers and services, and numbers in text and in the network's order. Asking for a name
// can take many seconds when nobody answers, so it is done beside the program while its other threads go on.
#include "bridge64_net.h"

#include <iphlpapi.h>

#include <arpa/inet.h>
#include <atomic>
#include <ifaddrs.h>
#include <memory>
#include <net/if.h>
#include <netdb.h>
#include <thread>
#include <unistd.h>

static void beside(std::function<void()> work, const char *what)
{
    auto done = std::make_shared<std::atomic<bool>>(false);
    std::thread([done, work = std::move(work)] { work(), *done = true; }).detach();
    net_wait64([done] { return done->load(); }, INFINITE, what);
}

Host64 net_look_up64(const std::string &name)
{
    auto host = std::make_shared<Host64>();
    beside([host, name] {
        char own[256] = "";
        gethostname(own, sizeof own - 1);
        host->name = name.empty() ? own : name;
        if (strcasecmp(host->name.c_str(), own)) {
            addrinfo hints = {}, *found = nullptr;
            hints.ai_family = AF_INET, hints.ai_socktype = SOCK_STREAM;
            const int error = getaddrinfo(host->name.c_str(), nullptr, &hints, &found);
            for (addrinfo *i = found; i; i = i->ai_next) host->addresses.push_back(reinterpret_cast<sockaddr_in *>(i->ai_addr)->sin_addr.s_addr);
            if (found) freeaddrinfo(found);
            if (host->addresses.empty()) host->error = error == EAI_AGAIN ? WSATRY_AGAIN : WSAHOST_NOT_FOUND;
            return;
        }
        // Games ask for their own computer's name to learn the address to tell the others.
        ifaddrs *list = nullptr;
        getifaddrs(&list);
        for (ifaddrs *i = list; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && i->ifa_flags & IFF_UP && !(i->ifa_flags & (IFF_LOOPBACK | IFF_POINTOPOINT)))
                host->addresses.push_back(reinterpret_cast<sockaddr_in *>(i->ifa_addr)->sin_addr.s_addr);
        freeifaddrs(list);
        if (host->addresses.empty()) host->addresses.push_back(htonl(INADDR_LOOPBACK));
    }, "the address of another computer");
    return *host;
}

// A hostent, then its lists, addresses and name. Nothing is written when there is less room than it needs.
struct Hostent { char *name; char **aliases; int16_t family, length; char **addresses; };
uint32_t net_write_host64(const Host64 &host, void *to, uint32_t room)
{
    const size_t count = host.addresses.size(), size = sizeof(Hostent) + (count + 2) * sizeof(char *) + 4 * count + host.name.size() + 1;
    if (size > room) return static_cast<uint32_t>(size);
    auto out = static_cast<Hostent *>(to);
    auto lists = reinterpret_cast<char **>(out + 1);
    auto numbers = reinterpret_cast<char *>(lists + count + 2);
    *out = {numbers + 4 * count, lists, AF_INET, 4, lists + 1};
    lists[0] = lists[count + 1] = nullptr; // no other names
    for (size_t i = 0; i < count; ++i) lists[i + 1] = numbers + 4 * i, std::memcpy(numbers + 4 * i, &host.addresses[i], 4);
    std::memcpy(out->name, host.name.c_str(), host.name.size() + 1);
    return static_cast<uint32_t>(size);
}

alignas(16) static char shared[1024]; // each call's answer lasts until the next, as on Windows
static void *no_name(int error) { return SetLastError(static_cast<DWORD>(error)), nullptr; }
static void *own_gethostbyname(const char *name)
{
    Host64 host = net_look_up64(name ? name : "");
    if (host.addresses.size() > 32) host.addresses.resize(32);
    if (host.error) return no_name(host.error);
    return net_write_host64(host, shared, sizeof shared), shared;
}
static void *own_gethostbyaddr(const uint32_t *address, int size, int family)
{
    if (family != AF_INET || size < 4) return no_name(WSAEAFNOSUPPORT);
    auto host = std::make_shared<Host64>();
    host->addresses.push_back(*address);
    beside([host] {
        char name[NI_MAXHOST] = "";
        sockaddr_in in = {};
        in.sin_len = sizeof in, in.sin_family = AF_INET, in.sin_addr.s_addr = host->addresses[0];
        if (!getnameinfo(reinterpret_cast<sockaddr *>(&in), sizeof in, name, sizeof name, nullptr, 0, NI_NAMEREQD)) host->name = name;
    }, "the name of another computer");
    if (host->name.empty()) return no_name(WSAHOST_NOT_FOUND);
    return net_write_host64(*host, shared, sizeof shared), shared;
}
static int own_gethostname(char *out, int room)
{
    char name[256] = "";
    ::gethostname(name, sizeof name - 1);
    if (!out || room <= static_cast<int>(std::strlen(name))) return net_fails64(WSAEFAULT);
    return std::strcpy(out, name), 0;
}

struct Protocol { char *name; char **aliases; int16_t number; };
struct Service { char *name; char **aliases; char *protocol; int16_t port; }; // 64-bit Windows has these two the other way round
static char *none[1];
static void *protocol(const protoent *found)
{
    if (!found) return no_name(WSANO_DATA);
    auto out = reinterpret_cast<Protocol *>(shared);
    std::snprintf(shared + 64, 64, "%s", found->p_name);
    return *out = {shared + 64, none, static_cast<int16_t>(found->p_proto)}, out;
}
static void *service(const servent *found)
{
    if (!found) return no_name(WSANO_DATA);
    auto out = reinterpret_cast<Service *>(shared);
    std::snprintf(shared + 64, 64, "%s", found->s_name), std::snprintf(shared + 128, 64, "%s", found->s_proto);
    return *out = {shared + 64, none, shared + 128, static_cast<int16_t>(found->s_port)}, out;
}
static void *own_getprotobyname(const char *name) { return protocol(::getprotobyname(name)); }
static void *own_getprotobynumber(int number) { return protocol(::getprotobynumber(number)); }
static void *own_getservbyname(const char *name, const char *kind) { return service(::getservbyname(name, kind)); }
static void *own_getservbyport(int port, const char *kind) { return service(::getservbyport(port & 0xffff, kind)); }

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
struct Answer { int flags, family, kind, protocol; size_t length; void *name; void *address; Answer *next; };
struct AnswerBlock { Answer answer; char address[32]; };
static int look_up(const std::string *name, const std::string *service, const Answer *hints, Answer **out, bool wide)
{
    struct Asked { bool has_name, has_service; std::string name, service; addrinfo hints = {}, *found = nullptr; int error = 0; };
    auto asked = std::make_shared<Asked>();
    asked->has_name = name, asked->has_service = service;
    if (name) asked->name = *name;
    if (service) asked->service = *service;
    if (hints) {
        asked->hints.ai_flags = (hints->flags & 7) | (hints->flags & 8 ? AI_NUMERICSERV : 0);
        asked->hints.ai_family = hints->family == WINDOWS_INET6 ? AF_INET6 : hints->family;
        asked->hints.ai_socktype = hints->kind, asked->hints.ai_protocol = hints->protocol;
    }
    beside([asked] {
        asked->error = getaddrinfo(asked->has_name ? asked->name.c_str() : nullptr, asked->has_service ? asked->service.c_str() : nullptr, &asked->hints, &asked->found);
    }, "the address of another computer");
    *out = nullptr;
    for (addrinfo *i = asked->found; i; i = i->ai_next) {
        const size_t letters = i->ai_canonname ? std::strlen(i->ai_canonname) + 1 : 0;
        auto block = static_cast<AnswerBlock *>(std::calloc(1, sizeof(AnswerBlock) + letters * 2));
        Answer &a = block->answer;
        a.family = i->ai_family == AF_INET6 ? static_cast<int>(WINDOWS_INET6) : i->ai_family, a.kind = i->ai_socktype, a.protocol = i->ai_protocol;
        a.address = block->address, a.length = static_cast<size_t>(net_write_address64(i->ai_addr, block->address, 28));
        if (letters) a.name = block + 1;
        for (size_t n = 0; n < letters; ++n) {
            if (wide) static_cast<WCHAR *>(a.name)[n] = static_cast<uint8_t>(i->ai_canonname[n]);
            else static_cast<char *>(a.name)[n] = i->ai_canonname[n];
        }
        *out = &a, out = &a.next;
    }
    if (asked->found) freeaddrinfo(asked->found);
    const int error = name_error(asked->error);
    SetLastError(static_cast<DWORD>(error));
    return error;
}
static int own_getaddrinfo(const char *name, const char *service, const Answer *hints, Answer **out)
{
    const std::string a = name ? name : "", b = service ? service : "";
    return look_up(name ? &a : nullptr, service ? &b : nullptr, hints, out, false);
}
static int own_GetAddrInfoW(const WCHAR *name, const WCHAR *service, const Answer *hints, Answer **out)
{
    const std::string a = name ? narrow64(name) : "", b = service ? narrow64(service) : "";
    return look_up(name ? &a : nullptr, service ? &b : nullptr, hints, out, true);
}
static void own_freeaddrinfo(Answer *first)
{
    while (first) std::free(std::exchange(first, first->next));
}
static int own_getnameinfo(const void *from, int size, char *name, uint32_t name_room, char *service, uint32_t service_room, int flags)
{
    sockaddr_storage address;
    const socklen_t length = net_address64(from, size, address);
    // NI_NOFQDN, NI_NUMERICHOST, NI_NAMEREQD, NI_NUMERICSERV and NI_DGRAM: 1, 2, 4, 8 and 16 on both
    return name_error(!length ? EAI_FAMILY : getnameinfo(reinterpret_cast<sockaddr *>(&address), length, name, name_room, service, service_room, flags));
}
static int own_GetNameInfoW(const void *from, int size, WCHAR *name, uint32_t name_room, WCHAR *service, uint32_t service_room, int flags)
{
    char a[NI_MAXHOST] = "", b[NI_MAXSERV] = "";
    const int error = own_getnameinfo(from, size, name ? a : nullptr, name ? sizeof a : 0, service ? b : nullptr, service ? sizeof b : 0, flags);
    if (error) return error;
    if (std::strlen(a) >= std::max(name_room, 1u) || std::strlen(b) >= std::max(service_room, 1u)) return 122; // ERROR_INSUFFICIENT_BUFFER
    if (name) std::copy(a, a + std::strlen(a) + 1, name);
    if (service) std::copy(b, b + std::strlen(b) + 1, service);
    return 0;
}

static uint32_t own_inet_addr(const char *text) { return text && *text ? ::inet_addr(text) : INADDR_NONE; }
static const char *own_inet_ntoa(uint32_t number)
{
    static char text[16];
    return ::inet_ntop(AF_INET, &number, text, sizeof text);
}
static int host_family(int family) { return family == WINDOWS_INET6 ? AF_INET6 : family; }
static int own_inet_pton(int family, const char *text, void *out)
{
    const int result = ::inet_pton(host_family(family), text, out);
    return result < 0 ? net_fails64(WSAEAFNOSUPPORT) : result;
}
static const char *own_inet_ntop(int family, const void *from, char *out, size_t room)
{
    return ::inet_ntop(host_family(family), from, out, static_cast<socklen_t>(room)) ? out : (net_fails64(WSAEINVAL), nullptr);
}
static int own_InetPtonW(int family, const WCHAR *text, void *out) { return own_inet_pton(family, narrow64(text).c_str(), out); }
static const WCHAR *own_InetNtopW(int family, const void *from, WCHAR *out, size_t room)
{
    char text[INET6_ADDRSTRLEN];
    if (!own_inet_ntop(family, from, text, sizeof text)) return nullptr;
    if (std::strlen(text) >= room) return net_fails64(ERROR_INVALID_PARAMETER), nullptr;
    return std::copy(text, text + std::strlen(text) + 1, out), out;
}
static int own_WSAStringToAddressA(const char *text, int family, void *, void *out, int *size)
{
    sockaddr_storage address = {};
    address.ss_family = static_cast<sa_family_t>(host_family(family));
    std::string name = text;
    uint16_t port = 0;
    if (const size_t colon = name.rfind(':'); colon != name.npos && (family == AF_INET || (colon && name[colon - 1] == ']')))
        port = htons(static_cast<uint16_t>(std::atoi(name.c_str() + colon + 1))), name.resize(colon);
    if (name.size() > 1 && name[0] == '[') name = name.substr(1, name.find(']') - 1);
    auto four = reinterpret_cast<sockaddr_in *>(&address);
    auto six = reinterpret_cast<sockaddr_in6 *>(&address);
    void *place = family == AF_INET ? static_cast<void *>(&four->sin_addr) : &six->sin6_addr;
    four->sin_port = port; // at the same place in both
    if (::inet_pton(address.ss_family, name.c_str(), place) != 1) return net_fails64(WSAEINVAL);
    if (*size < (family == AF_INET ? 16 : 28)) return net_fails64(WSAEFAULT);
    return net_give_address64(address, {out, size}), 0;
}
static int own_WSAStringToAddressW(const WCHAR *text, int family, void *more, void *out, int *size) { return own_WSAStringToAddressA(narrow64(text).c_str(), family, more, out, size); }
static int address_text(const void *from, int size, std::string &out)
{
    sockaddr_storage address;
    char text[INET6_ADDRSTRLEN];
    if (!net_address64(from, size, address)) return net_fails64(WSAEINVAL);
    const bool six = address.ss_family == AF_INET6;
    auto four = reinterpret_cast<const sockaddr_in *>(&address);
    auto place = six ? static_cast<const void *>(&reinterpret_cast<const sockaddr_in6 *>(&address)->sin6_addr) : &four->sin_addr;
    ::inet_ntop(address.ss_family, place, text, sizeof text);
    out = text;
    if (four->sin_port) out = (six ? "[" + out + "]:" : out + ":") + std::to_string(ntohs(four->sin_port));
    return 0;
}
template <class T> static int own_address_text(const void *from, DWORD size, void *, T *out, DWORD *room)
{
    std::string text;
    if (address_text(from, static_cast<int>(size), text)) return -1;
    const auto needed = static_cast<DWORD>(text.size() + 1);
    if (std::exchange(*room, needed) < needed || !out) return net_fails64(WSAEFAULT);
    return std::copy(text.c_str(), text.c_str() + needed, out), 0;
}
static uint16_t swap_16(uint16_t value) { return __builtin_bswap16(value); }
static uint32_t swap_32(uint32_t value) { return __builtin_bswap32(value); }

// The older list of the network's connections: IP_ADAPTER_INFO, only for addresses of version 4.
struct AddressText { AddressText *next; char address[16], mask[16]; DWORD context; };
struct AdapterInfo {
    AdapterInfo *next;
    DWORD combo;
    char name[260], description[132];
    UINT hardware_size;
    BYTE hardware[8];
    DWORD index;
    UINT kind, dhcp;
    AddressText *current, addresses, gateways, dhcp_server;
    BOOL has_wins;
    AddressText wins, wins_second;
    int64_t obtained, expires;
};
static_assert(sizeof(AdapterInfo) == 704 && offsetof(AdapterInfo, addresses) == 440, "IP_ADAPTER_INFO");
static void address_text(const SOCKET_ADDRESS &from, char out[16])
{
    if (!from.lpSockaddr || from.lpSockaddr->sa_family != AF_INET) return;
    inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in *>(from.lpSockaddr)->sin_addr, out, 16);
}
static ULONG own_GetAdaptersInfo(AdapterInfo *out, ULONG *size)
{
    if (!size) return ERROR_INVALID_PARAMETER;
    ULONG room = 0;
    std::vector<uint64_t> storage;
    ULONG error = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, nullptr, &room);
    if (error == ERROR_BUFFER_OVERFLOW) {
        storage.resize(room / 8 + 1);
        error = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES *>(storage.data()), &room);
    }
    if (error || storage.empty()) return error ? error : ERROR_NO_DATA;
    const auto *first = reinterpret_cast<const IP_ADAPTER_ADDRESSES *>(storage.data());
    ULONG needed = 0;
    for (const auto *a = first; a; a = a->Next) needed += sizeof(AdapterInfo);
    const bool fits = out && *size >= needed;
    *size = needed;
    if (!fits) return ERROR_BUFFER_OVERFLOW;
    for (const auto *a = first; a; a = a->Next, ++out) {
        *out = {};
        out->next = a->Next ? out + 1 : nullptr, out->index = a->IfIndex, out->kind = a->IfType;
        snprintf(out->name, sizeof out->name, "%s", a->AdapterName ? a->AdapterName : "");
        const WCHAR *words = a->Description ? a->Description : a->FriendlyName;
        for (size_t i = 0; words && words[i] && i + 1 < sizeof out->description; ++i) out->description[i] = words[i] < 128 ? static_cast<char>(words[i]) : '?';
        for (char *text : {out->addresses.address, out->addresses.mask, out->gateways.address}) strcpy(text, "0.0.0.0");
        if (const auto *own = a->FirstUnicastAddress) {
            address_text(own->Address, out->addresses.address);
            const uint32_t bits = own->OnLinkPrefixLength ? htonl(~0u << (32 - std::min<uint32_t>(own->OnLinkPrefixLength, 32))) : 0;
            inet_ntop(AF_INET, &bits, out->addresses.mask, 16);
        }
        if (const auto *gateway = a->FirstGatewayAddress) address_text(gateway->Address, out->gateways.address);
    }
    return NO_ERROR;
}

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
#define NUMBERED(number, name) OWN64(name), SAME64("WS2_32#" number, own_##name)
BRIDGE_TABLE64(guest_net_names64) {
    NUMBERED("51", gethostbyaddr), NUMBERED("52", gethostbyname), NUMBERED("53", getprotobyname), NUMBERED("54", getprotobynumber), NUMBERED("55", getservbyname),
    NUMBERED("56", getservbyport), NUMBERED("57", gethostname), OWN64(getaddrinfo), OWN64(GetAddrInfoW), OWN64(freeaddrinfo), SAME64("FreeAddrInfoW", own_freeaddrinfo),
    OWN64(getnameinfo), OWN64(GetNameInfoW), NUMBERED("11", inet_addr), NUMBERED("12", inet_ntoa), OWN64(inet_pton), OWN64(inet_ntop), OWN64(InetPtonW), OWN64(InetNtopW),
    SAME64("InetPtonA", own_inet_pton), SAME64("InetNtopA", own_inet_ntop), OWN64(WSAStringToAddressA), OWN64(WSAStringToAddressW),
    SAME64("WSAAddressToStringA", own_address_text<char>), SAME64("WSAAddressToStringW", own_address_text<WCHAR>), CALL64(GetAdaptersAddresses), OWN64(GetAdaptersInfo),
    SAME64("htons", swap_16), SAME64("ntohs", swap_16), SAME64("htonl", swap_32), SAME64("ntohl", swap_32), SAME64("WS2_32#8", swap_32), SAME64("WS2_32#9", swap_16),
    SAME64("WS2_32#14", swap_32), SAME64("WS2_32#15", swap_16), {nullptr, nullptr, nullptr},
};
