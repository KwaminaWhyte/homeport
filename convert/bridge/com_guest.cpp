// COM objects that the program itself wrote: a table of its own functions, called by the kit.
#include "com_guest.h"

#include <pthread.h>

#include <memory>
#include <unordered_map>

bool com_guest_readable(uint32_t at, uint32_t bytes)
{
    if (!bytes) return true;
    uint64_t last = static_cast<uint64_t>(at) + bytes - 1;
    if (at < 0x10000 || last > 0xffffffffu) return false;
    for (uint64_t page = at & ~0xfffu; page <= last; page += 0x1000) {
        if (!guest_is_committed(static_cast<uint32_t>(page))) return false;
    }
    return true;
}

static uint32_t method_of(uint32_t object, uint32_t slot) // 0 when it has none there
{
    if (slot > 255 || !com_guest_readable(object, 4)) return 0;
    uint32_t table = M32(object);
    if (table > 0xffffffffu - 1024 || !com_guest_readable(table + slot * 4, 4)) return 0;
    uint32_t function = M32(table + slot * 4);
    return guest_can_call(function) ? function : 0;
}

bool com_guest_call(uint32_t object, uint32_t slot, const uint32_t *args, int count, uint32_t *result)
{
    if (count < 0 || count > 15 || !pthread_main_np()) return false;
    uint32_t function = method_of(object, slot);
    if (!function) return false;
    uint32_t all[16] = {object};
    for (int i = 0; i < count; ++i) all[1 + i] = args[i];
    uint32_t value = guest_callback(function, all, 1 + count);
    if (result) *result = value;
    return true;
}

bool com_guest_is_object(uint32_t address) { return method_of(address, 0) && method_of(address, 1) && method_of(address, 2); }

namespace {

struct GuestObject final : IUnknown {
    explicit GuestObject(uint32_t address) : address(address) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        uint32_t place = guest_alloc(20), result = 0;
        if (!place) return E_OUTOFMEMORY;
        std::memcpy(&M8(place), &iid, 16);
        M32(place + 16) = 0;
        const uint32_t args[] = {place, place + 16};
        if (!com_guest_call(address, 0, args, 2, &result)) result = static_cast<uint32_t>(E_UNEXPECTED);
        uint32_t other = M32(place + 16);
        guest_free(place);
        if (SUCCEEDED(static_cast<HRESULT>(result))) *out = com_any_object(other);
        return static_cast<HRESULT>(result);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return count(1); }
    ULONG STDMETHODCALLTYPE Release() override { return count(2); }

    ULONG count(uint32_t slot)
    {
        uint32_t left = 1; // when it cannot be called, the object only stays longer than it had to
        com_guest_call(address, slot, nullptr, 0, &left);
        return left;
    }

    uint32_t address;
};

std::unordered_map<uint32_t, std::unique_ptr<GuestObject>> by_address;
std::unordered_map<const IUnknown *, uint32_t> by_object;

} // namespace

IUnknown *com_guest_object(uint32_t address)
{
    if (!com_guest_is_object(address)) return nullptr;
    std::unique_ptr<GuestObject> &object = by_address[address];
    if (!object) {
        object = std::make_unique<GuestObject>(address);
        by_object[object.get()] = address;
    }
    return object.get();
}

uint32_t com_guest_address(const IUnknown *object)
{
    auto found = by_object.find(object);
    return found == by_object.end() ? 0 : found->second;
}

// Microsoft's page says that ID3DXInclude inherits from IUnknown. Programs show that it does not: they make objects of classes that
// have Open and Close and nothing else, which no compiler allows when three methods of the base are missing.
enum : uint32_t { INCLUDE_OPEN = 0, INCLUDE_CLOSE = 1 };

GuestInclude::GuestInclude(uint32_t object) : object_(object), valid_(object && method_of(object, INCLUDE_OPEN) && method_of(object, INCLUDE_CLOSE)) {}

bool GuestInclude::open(bool system, const std::string &name, uint32_t parent, std::string &text, uint32_t &data) const
{
    data = 0;
    if (!valid_ || name.size() > 4096) return false;
    uint32_t place = guest_alloc(static_cast<uint32_t>(8 + name.size() + 1)), result = 0;
    if (!place) return false;
    M32(place) = M32(place + 4) = 0;
    std::memcpy(&M8(place + 8), name.c_str(), name.size() + 1);
    const uint32_t args[] = {system, place + 8, parent, place, place + 4};
    bool opened = com_guest_call(object_, INCLUDE_OPEN, args, 5, &result) && SUCCEEDED(static_cast<HRESULT>(result));
    uint32_t found = M32(place), bytes = M32(place + 4);
    guest_free(place);
    if (!opened) return false;
    if (bytes > 16u << 20 || !com_guest_readable(found, bytes)) {
        close(found);
        return false;
    }
    if (bytes) text.assign(reinterpret_cast<const char *>(&M8(found)), bytes);
    else text.clear();
    data = found;
    return true;
}

void GuestInclude::close(uint32_t data) const
{
    if (data) com_guest_call(object_, INCLUDE_CLOSE, &data, 1);
}
