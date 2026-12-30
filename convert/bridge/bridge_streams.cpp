// Streams in memory, for programs that hand pictures and lists from one part to another.
#include "bridge_absent.h"

#include <algorithm>
#include <memory>
#include <unordered_map>

namespace {

uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }

struct Memory { uint32_t handle; uint64_t size; bool owned; }; // a block from GlobalAlloc, which may grow
struct Stream { std::shared_ptr<Memory> memory; uint64_t at; uint32_t references; };
std::unordered_map<uint32_t, Stream> &streams = *new std::unordered_map<uint32_t, Stream>;

uint32_t make(std::shared_ptr<Memory> memory, uint64_t at)
{
    uint32_t object = guest_alloc(8);
    if (!object) return 0;
    M32(object) = bridge_methods("IStream");
    streams[object] = {std::move(memory), at, 1};
    return object;
}
Stream &stream(Cpu *c)
{
    auto found = streams.find(argument(c, 0));
    if (found == streams.end()) guest_stop("it used 0x%x as a stream, which it was never given", argument(c, 0));
    return found->second;
}
bool resize(Memory &m, uint64_t size)
{
    enum { MOVEABLE = 2, ZERO = 0x40 };
    if (size > 0x7fffffff) return false;
    if (size > windows("GlobalSize", {m.handle})) {
        uint32_t grown = windows("GlobalReAlloc", {m.handle, static_cast<uint32_t>(std::max<uint64_t>(size, m.size + m.size / 2)), MOVEABLE | ZERO});
        if (!grown) return false;
        m.handle = grown;
    }
    m.size = size;
    return true;
}
struct Locked { // the bytes, as long as this lives
    explicit Locked(const Memory &m) : handle(m.handle), at(windows("GlobalLock", {m.handle})) {}
    Locked(const Locked &) = delete;
    ~Locked() { windows("GlobalUnlock", {handle}); }
    uint32_t handle, at;
};

void bridge_CreateStreamOnHGlobal(Cpu *c)
{
    uint32_t handle = argument(c, 0), out = argument(c, 2);
    if (!out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    bool given = handle != 0;
    if (!given) handle = windows("GlobalAlloc", {2, 0});
    uint32_t object = handle ? make(std::make_shared<Memory>(Memory{handle, given ? windows("GlobalSize", {handle}) : 0, argument(c, 1) != 0}), 0) : 0;
    M32(out) = object;
    finish(c, static_cast<uint32_t>(object ? S_OK : E_OUTOFMEMORY), 3);
}
void bridge_GetHGlobalFromStream(Cpu *c)
{
    auto found = streams.find(argument(c, 0));
    if (found == streams.end() || !argument(c, 1)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    M32(argument(c, 1)) = found->second.memory->handle;
    finish(c, 0, 2);
}

void bridge_IStream_QueryInterface(Cpu *c)
{
    static const GUID known[] = {{0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, {0xc, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, {0x0c733a30, 0x2a1c, 0x11ce, {0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d}}};
    const GUID &wanted = *pointer<GUID>(argument(c, 1));
    bool has = std::any_of(std::begin(known), std::end(known), [&](const GUID &id) { return !std::memcmp(&id, &wanted, sizeof id); });
    if (has) ++stream(c).references;
    M32(argument(c, 2)) = has ? argument(c, 0) : 0;
    finish(c, static_cast<uint32_t>(has ? S_OK : E_NOINTERFACE), 3);
}
void bridge_IStream_AddRef(Cpu *c) { finish(c, ++stream(c).references, 1); }
void bridge_IStream_Release(Cpu *c)
{
    Stream &s = stream(c);
    uint32_t left = --s.references, object = argument(c, 0);
    if (!left) {
        std::shared_ptr<Memory> memory = std::move(s.memory);
        streams.erase(object);
        guest_free(object);
        if (memory.use_count() == 1 && memory->owned) windows("GlobalFree", {memory->handle});
    }
    finish(c, left, 1);
}
void bridge_IStream_Read(Cpu *c)
{
    Stream &s = stream(c);
    auto size = static_cast<uint32_t>(std::min<uint64_t>(argument(c, 2), s.at < s.memory->size ? s.memory->size - s.at : 0));
    if (size) {
        Locked bytes(*s.memory);
        std::memcpy(&M8(argument(c, 1)), &M8(bytes.at + static_cast<uint32_t>(s.at)), size);
    }
    s.at += size;
    if (argument(c, 3)) M32(argument(c, 3)) = size;
    finish(c, 0, 4);
}
bool put(Stream &s, uint32_t from, uint32_t size)
{
    if (size && s.at + size > s.memory->size && !resize(*s.memory, s.at + size)) return false;
    if (size) {
        Locked bytes(*s.memory);
        std::memmove(&M8(bytes.at + static_cast<uint32_t>(s.at)), &M8(from), size);
    }
    s.at += size;
    return true;
}
enum : uint32_t { MEDIUM_FULL = 0x80030070, INVALID_FUNCTION = 0x80030001 }; // STG_E_...
void bridge_IStream_Write(Cpu *c)
{
    bool good = put(stream(c), argument(c, 1), argument(c, 2));
    if (argument(c, 3)) M32(argument(c, 3)) = good ? argument(c, 2) : 0;
    finish(c, good ? 0 : static_cast<uint32_t>(MEDIUM_FULL), 4);
}
void bridge_IStream_Seek(Cpu *c)
{
    Stream &s = stream(c);
    auto move = static_cast<int64_t>(M64(c->esp + 8));
    uint32_t origin = argument(c, 3), out = argument(c, 4);
    int64_t from = origin == 0 ? 0 : origin == 1 ? static_cast<int64_t>(s.at) : static_cast<int64_t>(s.memory->size);
    if (origin > 2 || from + move < 0) return finish(c, INVALID_FUNCTION, 5);
    s.at = static_cast<uint64_t>(from + move);
    if (out) M64(out) = s.at;
    finish(c, 0, 5);
}
void bridge_IStream_SetSize(Cpu *c) { finish(c, resize(*stream(c).memory, M64(c->esp + 8)) ? 0 : static_cast<uint32_t>(MEDIUM_FULL), 3); }
void bridge_IStream_CopyTo(Cpu *c) // to any stream, through its own Write
{
    Stream &s = stream(c);
    uint32_t to = argument(c, 1), read = argument(c, 4), written = argument(c, 5);
    auto size = static_cast<uint32_t>(std::min<uint64_t>(M64(c->esp + 12), s.at < s.memory->size ? s.memory->size - s.at : 0));
    uint32_t result = 0, done = guest_alloc(4), copy = guest_alloc(size + 1);
    if (size) {
        Locked bytes(*s.memory);
        std::memcpy(&M8(copy), &M8(bytes.at + static_cast<uint32_t>(s.at)), size);
    }
    s.at += size;
    const uint32_t arguments[] = {to, copy, size, done};
    M32(done) = 0;
    if (size) result = guest_callback(M32(M32(to) + 16), arguments, 4);
    if (read) M64(read) = size;
    if (written) M64(written) = M32(done);
    guest_free(copy), guest_free(done);
    finish(c, result, 6);
}
void bridge_IStream_Commit(Cpu *c) { finish(c, 0, 2); } // what is written is there
void bridge_IStream_Revert(Cpu *c) { finish(c, 0, 1); }
void bridge_IStream_LockRegion(Cpu *c) { finish(c, INVALID_FUNCTION, 6); }
void bridge_IStream_UnlockRegion(Cpu *c) { finish(c, INVALID_FUNCTION, 6); }
void bridge_IStream_Stat(Cpu *c)
{
    enum : uint32_t { SIZE_ = 72, IS_STREAM = 2 };
    uint32_t out = argument(c, 1);
    std::memset(&M8(out), 0, SIZE_);
    M32(out + 4) = IS_STREAM, M64(out + 8) = stream(c).memory->size;
    finish(c, 0, 3);
}
void bridge_IStream_Clone(Cpu *c) // the same bytes, with a place of its own
{
    Stream &s = stream(c);
    M32(argument(c, 1)) = make(s.memory, s.at);
    finish(c, 0, 2);
}

void bridge_ReleaseStgMedium(Cpu *c)
{
    enum : uint32_t { HGLOBAL_ = 1, FILE_ = 2, STREAM = 4, STORAGE = 8, GDI = 16 };
    uint32_t medium = argument(c, 0);
    if (!medium) return finish(c, 0, 1);
    uint32_t kind = M32(medium), what = M32(medium + 4), owner = M32(medium + 8);
    auto release = [](uint32_t object) { if (object) guest_callback(M32(M32(object) + 8), &object, 1); };
    if (owner) release(owner);
    else if (kind == HGLOBAL_ && what) windows("GlobalFree", {what});
    else if (kind == FILE_ && what) guest_task_free(what);
    else if (kind == STREAM || kind == STORAGE) release(what);
    else if (kind == GDI && what) windows("DeleteObject", {what});
    M32(medium) = M32(medium + 4) = M32(medium + 8) = 0;
    finish(c, 0, 1);
}

} // namespace

// The methods must be here in their order: this is what the table is made from.
BRIDGE_TABLE(guest_bridge_streams) {
    OWN(CreateStreamOnHGlobal), OWN(GetHGlobalFromStream), OWN(ReleaseStgMedium),
    OWN_METHOD(IStream, QueryInterface), OWN_METHOD(IStream, AddRef), OWN_METHOD(IStream, Release), OWN_METHOD(IStream, Read), OWN_METHOD(IStream, Write), OWN_METHOD(IStream, Seek),
    OWN_METHOD(IStream, SetSize), OWN_METHOD(IStream, CopyTo), OWN_METHOD(IStream, Commit), OWN_METHOD(IStream, Revert), OWN_METHOD(IStream, LockRegion), OWN_METHOD(IStream, UnlockRegion),
    OWN_METHOD(IStream, Stat), OWN_METHOD(IStream, Clone),
    {nullptr, nullptr},
};
