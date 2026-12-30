// DirectShow filters that the program wrote itself, such as a renderer that copies a film into a texture: the kit calls their
// methods through here. The other way round, they get the kit's pin, buffers and allocator (kit/src/dshow/film_feed.cpp).
#include "bridge_film_filters.h"
#include "com_guest.h"
#include "threads.h"

#include <initializer_list>
#include <memory>
#include <unordered_map>

COM_INTERFACE(IPin)
COM_INTERFACE(IMediaSample)
COM_INTERFACE(IMemAllocator)
SAME_LAYOUT(ALLOCATOR_PROPERTIES, 16);
SAME_LAYOUT(PIN_DIRECTION, 4);
static_assert(sizeof(VIDEOINFOHEADER) == 88); // as in 32 bits

namespace {

// AM_MEDIA_TYPE, which has two pointers near its end.
enum : uint32_t { TYPE_SIZE = 72, TYPE_UNKNOWN = 60, TYPE_LENGTH = 64, TYPE_FORMAT = 68, SAME_START = 60 };
static_assert(offsetof(AM_MEDIA_TYPE, formattype) + sizeof(GUID) == SAME_START);
void write_type(uint32_t at, const AM_MEDIA_TYPE &type, uint32_t format)
{
    std::memcpy(&M8(at), &type, SAME_START);
    M32(at + TYPE_UNKNOWN) = 0, M32(at + TYPE_LENGTH) = format ? type.cbFormat : 0, M32(at + TYPE_FORMAT) = format;
    if (format) std::memcpy(&M8(format), type.pbFormat, type.cbFormat);
}

// Memory of the program's for the length of one call.
struct Block {
    explicit Block(uint32_t size) : at(guest_alloc(size)) { if (at) std::memset(&M8(at), 0, size); }
    ~Block() { if (at) guest_free(at); }
    Block(const Block &) = delete;
    Block &operator=(const Block &) = delete;
    const uint32_t at;
};

struct Own { // an object of the program's, by its address
    uint32_t address;
    HRESULT ask(uint32_t slot, std::initializer_list<uint32_t> arguments = {}) const
    {
        auto result = static_cast<uint32_t>(E_UNEXPECTED);
        com_guest_call(address, slot, arguments.begin(), static_cast<int>(arguments.size()), &result);
        return static_cast<HRESULT>(result);
    }
    HRESULT query(const GUID &iid, uint32_t *out) const
    {
        Block place(20);
        if (!place.at) return E_OUTOFMEMORY;
        std::memcpy(&M8(place.at), &iid, 16);
        const HRESULT result = ask(0, {place.at, place.at + 16});
        *out = SUCCEEDED(result) ? M32(place.at + 16) : 0;
        return SUCCEEDED(result) && !*out ? E_NOINTERFACE : result;
    }
};

#define PASSED_ON \
    HRESULT WINAPI QueryInterface(REFIID, void **out) override { return *out = nullptr, E_NOINTERFACE; } \
    ULONG WINAPI AddRef() override { return static_cast<ULONG>(own.ask(1)); } \
    ULONG WINAPI Release() override { return static_cast<ULONG>(own.ask(2)); }
#define NOT_ASKED override { return E_NOTIMPL; } // the kit has no use for these

// On Windows a film's pictures come on a thread of the graph's, and the filter may wait there for something that the program's other
// threads do. So here too: the thread takes one job after the other, and ends with the connection.
struct Deliveries {
    std::deque<std::function<void()>> jobs;
    bool busy = false, over = false;
    uint32_t thread = 0;
};
void drop_sample(IMediaSample *sample) { if (!sample->Release()) com_ended(sample); }
void forget_unless_held(IUnknown *&object) // the kit lets go of it next. When the program still holds it, its own Release does this.
{
    if (object && object->AddRef() == 2) com_forget(object);
    if (object) object->Release();
    object = nullptr;
}

template <class T> T *lasting(uint32_t address) // the one object of ours for each of the program's
{
    static std::unordered_map<uint32_t, std::unique_ptr<T>> all;
    std::unique_ptr<T> &one = all[address];
    if (!one) one = std::make_unique<T>(address);
    return one.get();
}

struct OwnPin;
struct OwnInput final : IMemInputPin {
    Own own = {};
    OwnPin *pin = nullptr;
    IUnknown *allocator_given = nullptr;
    PASSED_ON
    HRESULT WINAPI GetAllocator(IMemAllocator **) NOT_ASKED
    HRESULT WINAPI NotifyAllocator(IMemAllocator *allocator, BOOL read_only) override
    {
        allocator_given = allocator;
        return own.ask(4, {com_number(allocator, "IMemAllocator"), static_cast<uint32_t>(read_only)});
    }
    HRESULT WINAPI GetAllocatorRequirements(ALLOCATOR_PROPERTIES *out) override
    {
        Block place(sizeof *out);
        if (!place.at) return E_OUTOFMEMORY;
        const HRESULT result = own.ask(5, {place.at});
        std::memcpy(out, &M8(place.at), sizeof *out);
        return result;
    }
    HRESULT WINAPI Receive(IMediaSample *sample) override;
    HRESULT WINAPI ReceiveMultiple(IMediaSample **, LONG, LONG *) NOT_ASKED
    HRESULT WINAPI ReceiveCanBlock() NOT_ASKED
};

struct OwnPin final : IPin {
    explicit OwnPin(uint32_t address) : own{address} { input.pin = this; }
    const Own own;
    OwnInput input;
    std::shared_ptr<Deliveries> deliveries;
    IUnknown *connector_given = nullptr;

    void deliver(std::function<void()> job)
    {
        if (!deliveries) {
            deliveries = std::make_shared<Deliveries>();
            guest_helper([mine = deliveries]() -> uint32_t {
                mine->thread = GetCurrentThreadId();
                while (!mine->over) {
                    if (!guest_wait([&] { return mine->over || !mine->jobs.empty(); }, 1000, {"the next picture of a film"}) || mine->jobs.empty()) continue;
                    const std::function<void()> next = std::move(mine->jobs.front());
                    mine->jobs.pop_front();
                    mine->busy = true;
                    next();
                    mine->busy = false;
                }
                return 0;
            });
        }
        deliveries->jobs.push_back(std::move(job));
    }

    ULONG WINAPI AddRef() override { return static_cast<ULONG>(own.ask(1)); }
    ULONG WINAPI Release() override { return static_cast<ULONG>(own.ask(2)); }
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override
    {
        *out = nullptr;
        if (!IsEqualGUID(iid, IID_IMemInputPin)) return E_NOINTERFACE;
        const HRESULT result = own.query(iid, &input.own.address);
        if (SUCCEEDED(result)) *out = static_cast<IMemInputPin *>(&input);
        return result;
    }
    HRESULT WINAPI Connect(IPin *, const AM_MEDIA_TYPE *) NOT_ASKED
    HRESULT WINAPI ReceiveConnection(IPin *connector, const AM_MEDIA_TYPE *type) override
    {
        Block place(TYPE_SIZE), format(type->cbFormat);
        if (!place.at || !format.at) return E_OUTOFMEMORY;
        write_type(place.at, *type, format.at);
        connector_given = connector;
        const HRESULT result = own.ask(4, {com_number(connector, "IPin"), place.at});
        if (FAILED(result)) forget_unless_held(connector_given);
        return result;
    }
    HRESULT WINAPI Disconnect() override
    {
        if (const auto ending = std::exchange(deliveries, nullptr)) {
            // The filter has stopped, so what it is busy with comes to an end. Not when it is that which disconnects.
            if (ending->thread != GetCurrentThreadId())
                guest_wait([&] { return !ending->busy && ending->jobs.empty(); }, 10000, {"a filter to be done with its last picture"});
            ending->over = true;
        }
        const HRESULT result = own.ask(5);
        forget_unless_held(connector_given), forget_unless_held(input.allocator_given);
        return result;
    }
    HRESULT WINAPI ConnectedTo(IPin **out) override
    {
        Block place(4);
        *out = nullptr;
        if (!place.at) return E_OUTOFMEMORY;
        const HRESULT result = own.ask(6, {place.at});
        if (SUCCEEDED(result) && com_guest_is_object(M32(place.at))) *out = lasting<OwnPin>(M32(place.at));
        return result;
    }
    HRESULT WINAPI ConnectionMediaType(AM_MEDIA_TYPE *) NOT_ASKED
    HRESULT WINAPI QueryPinInfo(void *) NOT_ASKED
    HRESULT WINAPI QueryDirection(PIN_DIRECTION *out) override
    {
        Block place(4);
        if (!place.at) return E_OUTOFMEMORY;
        const HRESULT result = own.ask(9, {place.at});
        *out = M32(place.at) == PINDIR_INPUT ? PINDIR_INPUT : PINDIR_OUTPUT;
        return result;
    }
    HRESULT WINAPI QueryId(LPWSTR *) NOT_ASKED
    HRESULT WINAPI QueryAccept(const AM_MEDIA_TYPE *) NOT_ASKED
    HRESULT WINAPI EnumMediaTypes(struct IEnumMediaTypes **) NOT_ASKED
    HRESULT WINAPI QueryInternalConnections(IPin **, ULONG *) NOT_ASKED
    HRESULT WINAPI EndOfStream() override { return deliver([this] { own.ask(14); }), S_OK; }
    HRESULT WINAPI BeginFlush() override
    {
        const HRESULT result = own.ask(15);
        if (deliveries) { // on Windows this waits for the thread, which has nothing more to bring then
            auto &all = *deliveries;
            if (all.thread != GetCurrentThreadId()) guest_wait([&] { return !all.busy && all.jobs.empty(); }, 10000, {"a filter to be done with its last picture"});
        }
        return result;
    }
    HRESULT WINAPI EndFlush() override { return own.ask(16); }
    HRESULT WINAPI NewSegment(REFERENCE_TIME start, REFERENCE_TIME stop, double rate) override
    {
        uint32_t words[6];
        std::memcpy(words, &start, 8), std::memcpy(words + 2, &stop, 8), std::memcpy(words + 4, &rate, 8);
        return own.ask(17, {words[0], words[1], words[2], words[3], words[4], words[5]});
    }
};

HRESULT WINAPI OwnInput::Receive(IMediaSample *sample)
{
    sample->AddRef();
    pin->deliver([this, sample] {
        own.ask(6, {com_number(sample, "IMediaSample")});
        drop_sample(sample);
    });
    return S_OK;
}

struct OwnPins final : IEnumPins {
    explicit OwnPins(uint32_t address) : own{address} {}
    const Own own;
    PASSED_ON
    HRESULT WINAPI Next(ULONG count, IPin **out, ULONG *) override
    {
        Block place(8);
        *out = nullptr;
        if (count != 1 || !place.at) return E_FAIL;
        const HRESULT result = own.ask(3, {1, place.at, place.at + 4});
        if (result == S_OK && com_guest_is_object(M32(place.at))) *out = lasting<OwnPin>(M32(place.at));
        return result;
    }
    HRESULT WINAPI Skip(ULONG) NOT_ASKED
    HRESULT WINAPI Reset() NOT_ASKED
    HRESULT WINAPI Clone(IEnumPins **) NOT_ASKED
};

struct OwnFilter final : IBaseFilter {
    explicit OwnFilter(uint32_t address) : own{address} {}
    const Own own;
    PASSED_ON
    HRESULT WINAPI GetClassID(GUID *) NOT_ASKED
    HRESULT WINAPI Stop() override { return own.ask(4); }
    HRESULT WINAPI Pause() override { return own.ask(5); }
    HRESULT WINAPI Run(REFERENCE_TIME start) override { return own.ask(6, {static_cast<uint32_t>(start), static_cast<uint32_t>(start >> 32)}); }
    HRESULT WINAPI GetState(DWORD, int *) NOT_ASKED
    HRESULT WINAPI SetSyncSource(struct IReferenceClock *) NOT_ASKED
    HRESULT WINAPI GetSyncSource(struct IReferenceClock **) NOT_ASKED
    HRESULT WINAPI EnumPins(IEnumPins **out) override
    {
        Block place(4);
        *out = nullptr;
        if (!place.at) return E_OUTOFMEMORY;
        const HRESULT result = own.ask(10, {place.at});
        if (SUCCEEDED(result) && com_guest_is_object(M32(place.at))) *out = lasting<OwnPins>(M32(place.at));
        return result;
    }
    HRESULT WINAPI FindPin(LPCWSTR, IPin **) NOT_ASKED
    HRESULT WINAPI QueryFilterInfo(void *) NOT_ASKED
    HRESULT WINAPI JoinFilterGraph(IGraphBuilder *graph, LPCWSTR name) override
    {
        uint32_t length = 0;
        while (name && name[length]) ++length;
        Block text((length + 1) * 2);
        if (!text.at) return E_OUTOFMEMORY;
        if (length) std::memcpy(&M8(text.at), name, length * 2);
        return own.ask(13, {graph ? com_number(graph, "IGraphBuilder") : 0, name ? text.at : 0});
    }
    HRESULT WINAPI QueryVendorInfo(LPWSTR *) NOT_ASKED
};

// -- What the kit gives to such a filter

template <int Slots> void refuse(Cpu *c) { finish(c, static_cast<uint32_t>(E_NOTIMPL), 1 + Slots); }
void pin_connected_to(Cpu *c)
{
    IPin *other = nullptr;
    const HRESULT result = static_cast<IPin *>(com_object(argument(c, 0)))->ConnectedTo(&other);
    if (argument(c, 1)) M32(argument(c, 1)) = other ? static_cast<OwnPin *>(other)->own.address : 0; // our pins are only connected to the program's
    finish(c, static_cast<uint32_t>(result), 2);
}
void pin_media_type(Cpu *c)
{
    AM_MEDIA_TYPE type = {};
    const uint32_t out = argument(c, 1);
    if (!out) return finish(c, static_cast<uint32_t>(E_POINTER), 2);
    HRESULT result = static_cast<IPin *>(com_object(argument(c, 0)))->ConnectionMediaType(&type);
    const uint32_t format = SUCCEEDED(result) ? guest_task_alloc(type.cbFormat) : 0; // the program frees it
    if (SUCCEEDED(result) && !format) result = E_OUTOFMEMORY;
    write_type(out, type, format);
    CoTaskMemFree(type.pbFormat);
    finish(c, static_cast<uint32_t>(result), 2);
}
void sample_media_type(Cpu *c) // none: the type stays the one of the connection
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, static_cast<uint32_t>(argument(c, 1) ? S_FALSE : E_POINTER), 2);
}

} // namespace

IBaseFilter *film_own_filter(uint32_t address) { return com_guest_is_object(address) ? lasting<OwnFilter>(address) : nullptr; }
uint32_t film_own_filter_address(IBaseFilter *filter) { return filter ? static_cast<OwnFilter *>(filter)->own.address : 0; }

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}

BRIDGE_TABLE(guest_bridge_film_filters) {
    UNKNOWN(IPin),
    {"IPin::Connect", refuse<2>}, {"IPin::ReceiveConnection", refuse<2>}, METHOD(IPin, Disconnect), {"IPin::ConnectedTo", pin_connected_to},
    {"IPin::ConnectionMediaType", pin_media_type}, {"IPin::QueryPinInfo", refuse<1>}, METHOD(IPin, QueryDirection), {"IPin::QueryId", refuse<1>},
    {"IPin::QueryAccept", refuse<1>}, {"IPin::EnumMediaTypes", refuse<1>}, {"IPin::QueryInternalConnections", refuse<2>},
    METHOD(IPin, EndOfStream), METHOD(IPin, BeginFlush), METHOD(IPin, EndFlush), {"IPin::NewSegment", refuse<6>},
    UNKNOWN(IMediaSample),
    METHOD(IMediaSample, GetPointer), METHOD(IMediaSample, GetSize), METHOD(IMediaSample, GetTime), METHOD(IMediaSample, SetTime),
    METHOD(IMediaSample, IsSyncPoint), METHOD(IMediaSample, SetSyncPoint), METHOD(IMediaSample, IsPreroll), METHOD(IMediaSample, SetPreroll),
    METHOD(IMediaSample, GetActualDataLength), METHOD(IMediaSample, SetActualDataLength), {"IMediaSample::GetMediaType", sample_media_type},
    {"IMediaSample::SetMediaType", refuse<1>}, METHOD(IMediaSample, IsDiscontinuity), METHOD(IMediaSample, SetDiscontinuity),
    METHOD(IMediaSample, GetMediaTime), METHOD(IMediaSample, SetMediaTime),
    UNKNOWN(IMemAllocator),
    METHOD(IMemAllocator, SetProperties), METHOD(IMemAllocator, GetProperties), METHOD(IMemAllocator, Commit), METHOD(IMemAllocator, Decommit),
    METHOD(IMemAllocator, GetBuffer), METHOD(IMemAllocator, ReleaseBuffer),
    UNKNOWN(IMediaEventSink), METHOD(IMediaEventSink, Notify),
    {nullptr, nullptr}};
