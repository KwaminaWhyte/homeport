// Completion ports: threads of a program wait at one place for what its files, sockets and other threads have finished.
#include "bridge64_net.h"

#include <map>
#include <memory>

struct Finished { uint64_t key; OVERLAPPED *overlapped; uint64_t status; uint32_t bytes, error; }; // OVERLAPPED_ENTRY, whose last four bytes nobody uses
static_assert(sizeof(Finished) == 32, "OVERLAPPED_ENTRY");
struct Port { std::deque<Finished> done; bool closed = false; };
struct Joined { std::shared_ptr<Port> port; uint64_t key; uint8_t modes; };
static std::map<HANDLE, std::shared_ptr<Port>> ports;
static std::map<uint64_t, Joined> joined; // files and sockets

static std::shared_ptr<Port> port_of(HANDLE handle)
{
    auto found = ports.find(handle);
    return found == ports.end() ? SetLastError(ERROR_INVALID_HANDLE), nullptr : found->second;
}
static HANDLE own_CreateIoCompletionPort(HANDLE file, HANDLE port, uint64_t key, DWORD)
{
    if (!port) port = CreateEventA(nullptr, TRUE, FALSE, nullptr), ports[port] = std::make_shared<Port>(); // the kit's object lends its handle
    auto found = port_of(port);
    if (!found) return nullptr;
    if (file != INVALID_HANDLE_VALUE) joined[reinterpret_cast<uint64_t>(file)] = {found, key, 0};
    return port;
}
bool port_tell64(uint64_t handle, uint32_t error, uint32_t bytes, OVERLAPPED *overlapped)
{
    auto found = joined.find(handle);
    if (found == joined.end()) return false;
    found->second.port->done.push_back({found->second.key, overlapped, 0, bytes, error});
    return true;
}
static BOOL own_PostQueuedCompletionStatus(HANDLE handle, DWORD bytes, uint64_t key, OVERLAPPED *overlapped)
{
    auto port = port_of(handle);
    if (port) port->done.push_back({key, overlapped, 0, bytes, 0});
    return port != nullptr;
}
static bool wait_at(const std::shared_ptr<Port> &port, DWORD milliseconds)
{
    if (guest_wait([port] { return port->closed || !port->done.empty(); }, milliseconds, {"a completion port"}) && !port->done.empty()) return true;
    return SetLastError(port->closed ? 735 /* ERROR_ABANDONED_WAIT_0 */ : WAIT_TIMEOUT), false;
}
static BOOL own_GetQueuedCompletionStatus(HANDLE handle, DWORD *bytes, uint64_t *key, OVERLAPPED **overlapped, DWORD milliseconds)
{
    auto port = port_of(handle);
    *overlapped = nullptr;
    if (!port || !wait_at(port, milliseconds)) return FALSE;
    const Finished one = port->done.front();
    port->done.pop_front();
    *bytes = one.bytes, *key = one.key, *overlapped = one.overlapped;
    if (one.error) SetLastError(one.error);
    return !one.error;
}
static BOOL own_GetQueuedCompletionStatusEx(HANDLE handle, Finished *out, ULONG room, ULONG *count, DWORD milliseconds, BOOL)
{
    auto port = port_of(handle);
    *count = 0;
    if (!port || !wait_at(port, milliseconds)) return FALSE;
    while (*count < room && !port->done.empty()) {
        out[*count] = port->done.front(), port->done.pop_front();
        out[(*count)++].error = 0; // it stands in the OVERLAPPED
    }
    return TRUE;
}
static BOOL own_SetFileCompletionNotificationModes(HANDLE file, BYTE) { return joined.count(reinterpret_cast<uint64_t>(file)) ? (SetLastError(ERROR_NOT_SUPPORTED), FALSE) : TRUE; }
void port_close64(HANDLE handle)
{
    if (auto found = ports.find(handle); found != ports.end()) found->second->closed = true, ports.erase(found);
    joined.erase(reinterpret_cast<uint64_t>(handle));
}

BRIDGE_TABLE64(guest_ports64) {
    OWN64(CreateIoCompletionPort), OWN64(PostQueuedCompletionStatus), OWN64(GetQueuedCompletionStatus), OWN64(GetQueuedCompletionStatusEx),
    OWN64(SetFileCompletionNotificationModes), {nullptr, nullptr, nullptr},
};
