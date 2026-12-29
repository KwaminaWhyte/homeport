// SetPrivateData and its kin, which every Direct3D and DXGI object has: bytes, or a COM object, kept under a name.
#include "bridge_private_data.h"
#include "bridge_methods.h"

#include <atomic>
#include <mutex>
#include <set>

namespace {

// The kit's threads may let go of an object, even while the program exits, so these are never destroyed.
std::mutex &guard = *new std::mutex;
std::set<void *> &all_kept = *new std::set<void *>;

// Kept in place of the object, to tell it from 8 bytes of data when the program asks for it back.
struct Kept final : IUnknown {
    Kept(IUnknown *object, uint32_t address) : object(object), address(address)
    {
        object->AddRef();
        std::lock_guard<std::mutex> lock(guard);
        all_kept.insert(static_cast<IUnknown *>(this));
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override
    {
        if (out) *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --count;
        if (left) return left;
        {
            std::lock_guard<std::mutex> lock(guard);
            all_kept.erase(static_cast<IUnknown *>(this));
        }
        IUnknown *held = object;
        delete this;
        held->Release();
        return 0;
    }

    std::atomic<ULONG> count{1};
    IUnknown *object;
    uint32_t address; // the program's
};

using SetData = HRESULT(STDMETHODCALLTYPE *)(void *, const GUID &, UINT, const void *);
using SetObject = HRESULT(STDMETHODCALLTYPE *)(void *, const GUID &, IUnknown *);
using SetData9 = HRESULT(STDMETHODCALLTYPE *)(void *, const GUID &, const void *, DWORD, DWORD);

HRESULT ask(void *self, int slot, bool size_last, const GUID &name, UINT *size, void *data)
{
    if (size_last) return method_slot<HRESULT(STDMETHODCALLTYPE *)(void *, const GUID &, void *, UINT *)>(self, slot)(self, name, data, size);
    return method_slot<HRESULT(STDMETHODCALLTYPE *)(void *, const GUID &, UINT *, void *)>(self, slot)(self, name, size, data);
}

} // namespace

void private_data_get(Cpu *c, int slot, bool size_last, bool counted)
{
    void *self = com_object(argument(c, 0));
    const GUID &name = *pointer<const GUID>(argument(c, 1));
    uint32_t size_at = argument(c, size_last ? 3 : 2), data_at = argument(c, size_last ? 2 : 3);
    void *found = nullptr;
    UINT size = sizeof found;
    if (size_at && SUCCEEDED(ask(self, slot, size_last, name, &size, &found)) && size == sizeof found) {
        std::unique_lock<std::mutex> lock(guard);
        if (all_kept.count(found)) {
            lock.unlock();
            auto *kept = static_cast<Kept *>(static_cast<IUnknown *>(found));
            uint32_t room = M32(size_at);
            HRESULT result = S_OK;
            M32(size_at) = 4;
            if (data_at && room >= 4) {
                if (counted) kept->object->AddRef();
                M32(data_at) = kept->address;
            } else if (data_at) {
                size = 1; // for this interface's own word for too little room
                result = ask(self, slot, size_last, name, &size, &found);
            }
            if (counted) kept->Release();
            return finish_method(c, static_cast<uint32_t>(result), 3);
        }
    }
    HRESULT result = ask(self, slot, size_last, name, size_at ? pointer<UINT>(size_at) : nullptr, data_at ? pointer<void>(data_at) : nullptr);
    finish_method(c, static_cast<uint32_t>(result), 3);
}

void private_interface_set(Cpu *c, int slot)
{
    void *self = com_object(argument(c, 0));
    const GUID &name = *pointer<const GUID>(argument(c, 1));
    uint32_t address = argument(c, 2);
    HRESULT result;
    if (address) {
        auto *kept = new Kept(com_any_object(address), address);
        result = method_slot<SetObject>(self, slot)(self, name, kept);
        kept->Release();
    } else {
        result = method_slot<SetData>(self, slot - 1)(self, name, 0, nullptr); // SetPrivateData comes just before it: forget the name
    }
    finish_method(c, static_cast<uint32_t>(result), 2);
}

void private_data_set_9(Cpu *c, int slot, uint32_t wrong)
{
    void *self = com_object(argument(c, 0));
    const GUID &name = *pointer<const GUID>(argument(c, 1));
    uint32_t data = argument(c, 2), size = argument(c, 3), flags = argument(c, 4);
    enum : uint32_t { IS_OBJECT = 1 }; // D3DSPD_IUNKNOWN, DDSPD_IUNKNOWNPOINTER
    auto set = method_slot<SetData9>(self, slot);
    if (!(flags & IS_OBJECT)) return finish_method(c, static_cast<uint32_t>(set(self, name, data ? pointer<void>(data) : nullptr, size, flags)), 4);
    if (!data || size != 4) return finish_method(c, wrong, 4);
    auto *kept = new Kept(com_any_object(data), data);
    HRESULT result = set(self, name, static_cast<IUnknown *>(kept), sizeof(void *), flags);
    kept->Release();
    finish_method(c, static_cast<uint32_t>(result), 4);
}
