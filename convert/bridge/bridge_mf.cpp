// Media Foundation for 32-bit programs: the methods of kit/src/mf, in the order Windows has them. The kit's work gets a thread that
// takes turns with the program's, and calls the program's own objects: a stream that it reads a film from, and callbacks.
#include "com_guest.h"
#include "handed_over.h"
#include "threads.h"

#include "../../kit/src/mf/host.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <unordered_map>

COM_INTERFACE(IMFAttributes)
COM_INTERFACE(IMFMediaBuffer)
COM_INTERFACE(IMFSample)
COM_INTERFACE(IMFMediaType)
COM_INTERFACE(IMFMediaTypeHandler)
COM_INTERFACE(IMFByteStream)
COM_INTERFACE(IMFAsyncResult)
COM_INTERFACE(IMFStreamDescriptor)
COM_INTERFACE(IMFPresentationDescriptor)
COM_INTERFACE(IMFSourceResolver)
COM_INTERFACE(IMFSourceReader)
SAME_LAYOUT(MF_ATTRIBUTE_TYPE, 4);

namespace {

template <class T> T *self(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
void done(Cpu *c, HRESULT result, size_t places) { finish(c, static_cast<uint32_t>(result), 1 + places); }
uint64_t wide(const Cpu *c, size_t i) { return argument(c, i) | static_cast<uint64_t>(argument(c, i + 1)) << 32; } // it takes two places
const GUID &id(const Cpu *c, size_t i) { return *pointer<GUID>(argument(c, i)); }

// The program's objects. The kit calls a method by its place alone, so what an object is gets noted when it comes.
enum Kind { A_STREAM = 1, A_CALLBACK, A_READER_CALLBACK };
std::unordered_map<uint32_t, Kind> kinds;
IUnknown *of_kind(uint32_t address, Kind kind)
{
    IUnknown *object = com_any_object(address);
    if (object && com_guest_address(object)) kinds[address] = kind;
    return object;
}

// Shows the program an object for the length of a call. When nothing holds on to it but the kit, its address goes again.
class Shown {
  public:
    Shown(uint64_t object, const char *type) : object_(reinterpret_cast<IUnknown *>(object)), address(object ? com_number(object_, type) : 0) {}
    ~Shown()
    {
        if (!object_ || com_guest_address(object_)) return;
        object_->AddRef();
        if (object_->Release() == 1) com_ended(object_);
    }

  private:
    IUnknown *object_;

  public:
    const uint32_t address;
};

HRESULT call_program(uint32_t object, int slot, const uint64_t *a)
{
    uint32_t result = static_cast<uint32_t>(E_UNEXPECTED);
    const auto found = kinds.find(object);
    const Kind kind = found == kinds.end() ? Kind() : found->second;
    const auto low = [&](int i) { return static_cast<uint32_t>(a[i]); };
    const auto high = [&](int i) { return static_cast<uint32_t>(a[i] >> 32); };
    if (kind == A_STREAM && slot == 4) { // GetLength
        const uint32_t place = guest_alloc(8);
        if (!place) return E_OUTOFMEMORY;
        M64(place) = 0;
        com_guest_call(object, 4, &place, 1, &result);
        *reinterpret_cast<QWORD *>(a[0]) = M64(place);
        guest_free(place);
    } else if (kind == A_STREAM && slot == 7) { // SetCurrentPosition
        const uint32_t to[] = {low(0), high(0)};
        com_guest_call(object, 7, to, 2, &result);
    } else if (kind == A_STREAM && slot == 9) { // Read
        const uint32_t size = low(1), place = guest_alloc(size + 8);
        if (!place) return E_OUTOFMEMORY;
        const uint32_t to[] = {place + 8, size, place};
        M32(place) = 0;
        com_guest_call(object, 9, to, 3, &result);
        const uint32_t got = std::min(M32(place), size);
        std::memcpy(reinterpret_cast<void *>(a[0]), pointer(place + 8), got);
        *reinterpret_cast<ULONG *>(a[2]) = got;
        guest_free(place);
    } else if (kind == A_CALLBACK && slot == 4) { // Invoke
        const Shown shown(a[0], "IMFAsyncResult");
        com_guest_call(object, 4, &shown.address, 1, &result);
    } else if (kind == A_READER_CALLBACK && slot == 3) { // OnReadSample
        const Shown sample(a[4], "IMFSample");
        const uint32_t to[] = {low(0), low(1), low(2), low(3), high(3), sample.address};
        com_guest_call(object, 3, to, 6, &result);
    } else if (kind == A_READER_CALLBACK && slot == 4) { // OnFlush
        const uint32_t stream = low(0);
        com_guest_call(object, 4, &stream, 1, &result);
    }
    return static_cast<HRESULT>(result);
}
uint64_t call_method(void *object, int slot, const uint64_t *given, int count)
{
    const uint32_t address = com_guest_address(static_cast<IUnknown *>(object));
    if (address && slot > 2) return static_cast<uint32_t>(call_program(address, slot, given));
    uint64_t a[6] = {};
    std::copy_n(given, std::min(count, 6), a);
    using Method = uint64_t (*)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    const uint64_t result = reinterpret_cast<Method>((*static_cast<void ***>(object))[slot])(object, a[0], a[1], a[2], a[3], a[4], a[5]);
    if (address && !slot && !static_cast<HRESULT>(result) && *reinterpret_cast<const GUID *>(a[0]) == IID_IMFSourceReaderCallback) {
        if (IUnknown *other = *reinterpret_cast<IUnknown **>(a[1]); const uint32_t at = com_guest_address(other)) kinds[at] = A_READER_CALLBACK;
    }
    return result;
}
void start_work(void (*loop)(void)) { guest_helper([loop]() -> uint32_t { return loop(), 0; }); }
void wait_for_work(bool (*ready)(void)) { guest_wait([=] { return ready(); }, INFINITE, {"films to read"}); }
void *take(size_t size) // what a buffer holds is in the program's memory, which it reads and writes by itself
{
    const uint32_t at = guest_alloc(static_cast<uint32_t>(std::max<size_t>(size, 1)));
    return at ? pointer(at) : nullptr;
}
const KitMfHost turns = {call_method, [](void *, const void *) {}, start_work, wait_for_work, [] {}, take, [](void *at) { guest_free(guest_address(at)); }};
const bool takes_turns = (kit_mf_use_host(&turns), true);

void give_object(uint32_t out, IUnknown *object, const char *type)
{
    if (out) M32(out) = object ? com_number(object, type ? type : "IUnknown") : 0;
    else if (object) object->Release();
}

// A PROPVARIANT has 16 bytes in a 32-bit program: the kind, and at 8 the value.
void variant_out(uint32_t at, const PROPVARIANT &value)
{
    if (!at) return;
    std::memset(pointer(at), 0, 16);
    M16(at) = value.vt;
    switch (value.vt) {
    case MF_ATTRIBUTE_GUID: M32(at + 8) = handed_over(value.puuid, sizeof(GUID)); break;
    case MF_ATTRIBUTE_STRING: M32(at + 8) = handed_over(value.pwszVal); break;
    case MF_ATTRIBUTE_BLOB: M32(at + 8) = value.blob.cbSize, M32(at + 12) = handed_over(value.blob.pBlobData, value.blob.cbSize); break;
    case MF_ATTRIBUTE_IUNKNOWN: give_object(at + 8, value.punkVal, nullptr); break;
    default: M64(at + 8) = value.uhVal.QuadPart;
    }
}
PROPVARIANT variant_in(uint32_t at)
{
    PROPVARIANT value = {};
    if (!at) return value;
    value.vt = M16(at);
    switch (value.vt) {
    case MF_ATTRIBUTE_GUID: value.puuid = pointer<GUID>(M32(at + 8)); break;
    case MF_ATTRIBUTE_STRING: value.pwszVal = pointer<WCHAR>(M32(at + 8)); break;
    case MF_ATTRIBUTE_BLOB: value.blob.cbSize = M32(at + 8), value.blob.pBlobData = pointer<BYTE>(M32(at + 12)); break;
    case MF_ATTRIBUTE_IUNKNOWN: value.punkVal = com_any_object(M32(at + 8)); break;
    default: value.uhVal.QuadPart = M64(at + 8);
    }
    return value;
}

template <class T> void get_item(Cpu *c)
{
    PROPVARIANT value = {};
    const HRESULT result = self<T>(c)->GetItem(id(c, 1), argument(c, 2) ? &value : nullptr);
    variant_out(argument(c, 2), value);
    done(c, result, 2);
}
template <class T> void get_item_by_index(Cpu *c)
{
    PROPVARIANT value = {};
    const HRESULT result = self<T>(c)->GetItemByIndex(argument(c, 1), pointer<GUID>(argument(c, 2)), argument(c, 3) ? &value : nullptr);
    variant_out(argument(c, 3), value);
    done(c, result, 3);
}
template <class T> void compare_item(Cpu *c) { done(c, self<T>(c)->CompareItem(id(c, 1), variant_in(argument(c, 2)), pointer<BOOL>(argument(c, 3))), 3); }
template <class T> void set_item(Cpu *c) { done(c, self<T>(c)->SetItem(id(c, 1), variant_in(argument(c, 2))), 2); }
template <class T> void set_uint64(Cpu *c) { done(c, self<T>(c)->SetUINT64(id(c, 1), wide(c, 2)), 3); }
template <class T> void set_double(Cpu *c)
{
    const uint64_t bits = wide(c, 2);
    double value;
    std::memcpy(&value, &bits, sizeof value);
    done(c, self<T>(c)->SetDouble(id(c, 1), value), 3);
}
template <class T> void allocated_string(Cpu *c)
{
    WCHAR *text = nullptr;
    const uint32_t out = argument(c, 2);
    const HRESULT result = self<T>(c)->GetAllocatedString(id(c, 1), out ? &text : nullptr, pointer<UINT32>(argument(c, 3)));
    if (out) M32(out) = handed_over(text);
    done(c, result, 3);
}
template <class T> void allocated_blob(Cpu *c)
{
    UINT8 *data = nullptr;
    UINT32 size = 0;
    const uint32_t out = argument(c, 2);
    const HRESULT result = self<T>(c)->GetAllocatedBlob(id(c, 1), out ? &data : nullptr, &size);
    if (out) M32(out) = handed_over(data, size);
    if (argument(c, 3)) M32(argument(c, 3)) = size;
    done(c, result, 3);
}
template <class T> void get_unknown(Cpu *c)
{
    void *object = nullptr;
    const HRESULT result = self<T>(c)->GetUnknown(id(c, 1), id(c, 2), argument(c, 3) ? &object : nullptr);
    give_object(argument(c, 3), static_cast<IUnknown *>(object), com_iid_type(id(c, 2)));
    done(c, result, 3);
}

template <class T, HRESULT (T::*Method)(BYTE **, LONG *)> void lock_lines(Cpu *c) // the pitch may be missing only here
{
    BYTE *data = nullptr;
    LONG pitch = 0;
    const HRESULT result = argument(c, 1) && argument(c, 2) ? (self<T>(c)->*Method)(&data, &pitch) : E_POINTER;
    if (!result) M32(argument(c, 1)) = guest_address(data), M32(argument(c, 2)) = static_cast<uint32_t>(pitch);
    done(c, result, 2);
}
void set_time(Cpu *c) { done(c, self<IMFSample>(c)->SetSampleTime(static_cast<LONGLONG>(wide(c, 1))), 2); }
void set_duration(Cpu *c) { done(c, self<IMFSample>(c)->SetSampleDuration(static_cast<LONGLONG>(wide(c, 1))), 2); }
template <int Places> void not_made(Cpu *c) { done(c, E_NOTIMPL, Places); }

IMFAsyncCallback *callback(const Cpu *c, size_t i) { return static_cast<IMFAsyncCallback *>(of_kind(argument(c, i), A_CALLBACK)); }
void stream_length(Cpu *c) { done(c, self<IMFByteStream>(c)->SetLength(wide(c, 1)), 2); }
void stream_go(Cpu *c) { done(c, self<IMFByteStream>(c)->SetCurrentPosition(wide(c, 1)), 2); }
void stream_begin_read(Cpu *c) { done(c, self<IMFByteStream>(c)->BeginRead(pointer<BYTE>(argument(c, 1)), argument(c, 2), callback(c, 3), com_any_object(argument(c, 4))), 4); }
void stream_begin_write(Cpu *c) { done(c, self<IMFByteStream>(c)->BeginWrite(pointer<BYTE>(argument(c, 1)), argument(c, 2), callback(c, 3), com_any_object(argument(c, 4))), 4); }
void stream_seek(Cpu *c)
{
    done(c, self<IMFByteStream>(c)->Seek(static_cast<MFBYTESTREAM_SEEK_ORIGIN>(argument(c, 1)), static_cast<LONGLONG>(wide(c, 2)), argument(c, 4), pointer<QWORD>(argument(c, 5))), 5);
}
template <HRESULT (IMFAsyncResult::*Method)(IUnknown **)> void result_object(Cpu *c)
{
    IUnknown *object = nullptr;
    const HRESULT result = argument(c, 1) ? (self<IMFAsyncResult>(c)->*Method)(&object) : E_POINTER;
    give_object(argument(c, 1), object, nullptr);
    done(c, result, 1);
}
void result_state(Cpu *c)
{
    IUnknown *object = self<IMFAsyncResult>(c)->GetStateNoAddRef();
    finish(c, object ? com_number(object, "IUnknown") : 0, 1);
}

void source_begin_event(Cpu *c) { done(c, self<IMFMediaSource>(c)->BeginGetEvent(callback(c, 1), com_any_object(argument(c, 2))), 2); }
void source_start(Cpu *c)
{
    const PROPVARIANT position = variant_in(argument(c, 3));
    done(c, self<IMFMediaSource>(c)->Start(static_cast<IMFPresentationDescriptor *>(com_object(argument(c, 1))), pointer<GUID>(argument(c, 2)), &position), 3);
}
template <class T> void get_service(Cpu *c)
{
    void *object = nullptr;
    const HRESULT result = argument(c, 3) ? self<T>(c)->GetService(id(c, 1), id(c, 2), &object) : E_POINTER;
    give_object(argument(c, 3), static_cast<IUnknown *>(object), com_iid_type(id(c, 2)));
    done(c, result, 3);
}

const char *type_of(MF_OBJECT_TYPE type) { return type == MF_OBJECT_MEDIASOURCE ? "IMFMediaSource" : type == MF_OBJECT_BYTESTREAM ? "IMFByteStream" : nullptr; }
void resolved(Cpu *c, HRESULT result, MF_OBJECT_TYPE type, IUnknown *object, size_t places) // the last two are for its kind and itself
{
    if (argument(c, places - 1)) M32(argument(c, places - 1)) = type;
    give_object(argument(c, places), object, type_of(type));
    done(c, result, places);
}
const WCHAR *text(const Cpu *c, size_t i) { return argument(c, i) ? pointer<WCHAR>(argument(c, i)) : nullptr; }
IMFByteStream *stream(const Cpu *c, size_t i) { return static_cast<IMFByteStream *>(of_kind(argument(c, i), A_STREAM)); }
void resolve_url(Cpu *c) // (url, flags, properties, kind, object)
{
    MF_OBJECT_TYPE type = MF_OBJECT_INVALID;
    IUnknown *object = nullptr;
    const HRESULT result = self<IMFSourceResolver>(c)->CreateObjectFromURL(text(c, 1), argument(c, 2), nullptr, &type, &object);
    resolved(c, result, type, object, 5);
}
void resolve_stream(Cpu *c) // (stream, url, flags, properties, kind, object)
{
    MF_OBJECT_TYPE type = MF_OBJECT_INVALID;
    IUnknown *object = nullptr;
    const HRESULT result = self<IMFSourceResolver>(c)->CreateObjectFromByteStream(stream(c, 1), text(c, 2), argument(c, 3), nullptr, &type, &object);
    resolved(c, result, type, object, 6);
}
void resolve_url_later(Cpu *c) // (url, flags, properties, cancel, callback, state)
{
    IUnknown *cancel = nullptr;
    const HRESULT result = self<IMFSourceResolver>(c)->BeginCreateObjectFromURL(text(c, 1), argument(c, 2), nullptr, argument(c, 4) ? &cancel : nullptr, callback(c, 5), com_any_object(argument(c, 6)));
    give_object(argument(c, 4), cancel, nullptr);
    done(c, result, 6);
}
void resolve_stream_later(Cpu *c) // (stream, url, flags, properties, cancel, callback, state)
{
    IUnknown *cancel = nullptr;
    const HRESULT result = self<IMFSourceResolver>(c)->BeginCreateObjectFromByteStream(stream(c, 1), text(c, 2), argument(c, 3), nullptr, argument(c, 5) ? &cancel : nullptr, callback(c, 6),
                                                                                       com_any_object(argument(c, 7)));
    give_object(argument(c, 5), cancel, nullptr);
    done(c, result, 7);
}
template <HRESULT (IMFSourceResolver::*Method)(IMFAsyncResult *, MF_OBJECT_TYPE *, IUnknown **)> void resolve_end(Cpu *c)
{
    MF_OBJECT_TYPE type = MF_OBJECT_INVALID;
    IUnknown *object = nullptr;
    const HRESULT result = (self<IMFSourceResolver>(c)->*Method)(static_cast<IMFAsyncResult *>(com_object(argument(c, 1))), &type, &object);
    resolved(c, result, type, object, 3);
}

void reader_go(Cpu *c) { done(c, self<IMFSourceReader>(c)->SetCurrentPosition(id(c, 1), variant_in(argument(c, 2))), 2); }
void reader_service(Cpu *c)
{
    void *object = nullptr;
    const HRESULT result = argument(c, 4) ? self<IMFSourceReader>(c)->GetServiceForStream(argument(c, 1), id(c, 2), id(c, 3), &object) : E_POINTER;
    give_object(argument(c, 4), static_cast<IUnknown *>(object), com_iid_type(id(c, 3)));
    done(c, result, 4);
}
void reader_attribute(Cpu *c)
{
    PROPVARIANT value = {};
    const HRESULT result = argument(c, 3) ? self<IMFSourceReader>(c)->GetPresentationAttribute(argument(c, 1), id(c, 2), &value) : E_POINTER;
    variant_out(argument(c, 3), value);
    done(c, result, 3);
}

IMFAttributes *attributes(const Cpu *c, size_t i) { return static_cast<IMFAttributes *>(com_object(argument(c, i))); }
void give_reader(Cpu *c, HRESULT result, IMFSourceReader *reader)
{
    give_object(argument(c, 2), reader, "IMFSourceReader");
    finish(c, static_cast<uint32_t>(result), 3);
}
void bridge_MFCreateSourceReaderFromByteStream(Cpu *c)
{
    IMFSourceReader *reader = nullptr;
    const HRESULT result = MFCreateSourceReaderFromByteStream(stream(c, 0), attributes(c, 1), argument(c, 2) ? &reader : nullptr);
    give_reader(c, result, reader);
}
void bridge_MFCreateSourceReaderFromMediaSource(Cpu *c)
{
    IMFSourceReader *reader = nullptr;
    const HRESULT result = MFCreateSourceReaderFromMediaSource(static_cast<IMFMediaSource *>(com_any_object(argument(c, 0))), attributes(c, 1), argument(c, 2) ? &reader : nullptr);
    give_reader(c, result, reader);
}
void bridge_MFCreateSinkWriterFromURL(Cpu *c)
{
    if (argument(c, 3)) M32(argument(c, 3)) = 0;
    finish(c, static_cast<uint32_t>(E_NOTIMPL), 4);
}
void bridge_MFCreateAsyncResult(Cpu *c)
{
    IMFAsyncResult *made = nullptr;
    const HRESULT result = MFCreateAsyncResult(com_any_object(argument(c, 0)), callback(c, 1), com_any_object(argument(c, 2)), argument(c, 3) ? &made : nullptr);
    give_object(argument(c, 3), made, "IMFAsyncResult");
    finish(c, static_cast<uint32_t>(result), 4);
}
void bridge_MFPutWorkItem(Cpu *c) { finish(c, static_cast<uint32_t>(MFPutWorkItem(argument(c, 0), callback(c, 1), com_any_object(argument(c, 2)))), 3); }
void bridge_MFGetService(Cpu *c)
{
    void *object = nullptr;
    const HRESULT result = MFGetService(com_any_object(argument(c, 0)), id(c, 1), id(c, 2), argument(c, 3) ? &object : nullptr);
    give_object(argument(c, 3), static_cast<IUnknown *>(object), com_iid_type(id(c, 2)));
    finish(c, static_cast<uint32_t>(result), 4);
}
void none_yet(Cpu *c) // (what for, out): the kit makes neither a manager of devices nor pictures of a device
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, static_cast<uint32_t>(argument(c, 1) ? E_NOTIMPL : E_POINTER), 2);
}
void bridge_MFTEnumEx(Cpu *c) // (what they do, by value, flags, from, to, found, how many): there are none
{
    const uint32_t found = argument(c, 7), count = argument(c, 8);
    if (found) M32(found) = 0;
    if (count) M32(count) = 0;
    finish(c, static_cast<uint32_t>(found && count ? S_OK : E_POINTER), 9);
}
void bridge_MFAverageTimePerFrameToFrameRate(Cpu *c)
{
    finish(c, static_cast<uint32_t>(MFAverageTimePerFrameToFrameRate(wide(c, 0), pointer<UINT32>(argument(c, 2)), pointer<UINT32>(argument(c, 3)))), 4);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define ATTRIBUTES(I) \
    UNKNOWN(I), {#I "::GetItem", get_item<I>}, METHOD(I, GetItemType), {#I "::CompareItem", compare_item<I>}, METHOD(I, Compare), METHOD(I, GetUINT32), METHOD(I, GetUINT64), \
    METHOD(I, GetDouble), METHOD(I, GetGUID), METHOD(I, GetStringLength), METHOD(I, GetString), {#I "::GetAllocatedString", allocated_string<I>}, METHOD(I, GetBlobSize), \
    METHOD(I, GetBlob), {#I "::GetAllocatedBlob", allocated_blob<I>}, {#I "::GetUnknown", get_unknown<I>}, {#I "::SetItem", set_item<I>}, METHOD(I, DeleteItem), \
    METHOD(I, DeleteAllItems), METHOD(I, SetUINT32), {#I "::SetUINT64", set_uint64<I>}, {#I "::SetDouble", set_double<I>}, METHOD(I, SetGUID), METHOD(I, SetString), \
    METHOD(I, SetBlob), METHOD(I, SetUnknown), METHOD(I, LockStore), METHOD(I, UnlockStore), METHOD(I, GetCount), {#I "::GetItemByIndex", get_item_by_index<I>}, \
    METHOD(I, CopyAllItems)

BRIDGE_TABLE(guest_bridge_mf) {
    CALL(MFStartup), CALL(MFShutdown), CALL(MFGetSystemTime), CALL(MFCreateAttributes), CALL(MFCreateMediaType), CALL(MFCreateSample), CALL(MFCreateMemoryBuffer),
    CALL(MFCreateAlignedMemoryBuffer), CALL(MFCreateFile), OWN(MFCreateAsyncResult), CALL(MFInvokeCallback), OWN(MFPutWorkItem), CALL(MFGetStrideForBitmapInfoHeader),
    OWN(MFAverageTimePerFrameToFrameRate), CALL(MFFrameRateToAverageTimePerFrame), {"MFCreateDXGIDeviceManager", none_yet}, {"MFCreateVideoSampleAllocatorEx", none_yet}, OWN(MFTEnumEx),
    CALL(MFCreateSourceResolver), OWN(MFGetService), CALL(MFCreateSourceReaderFromURL), OWN(MFCreateSourceReaderFromByteStream), OWN(MFCreateSourceReaderFromMediaSource),
    OWN(MFCreateSinkWriterFromURL),
    ATTRIBUTES(IMFAttributes),
    UNKNOWN(IMFMediaBuffer), METHOD(IMFMediaBuffer, Lock), METHOD(IMFMediaBuffer, Unlock), METHOD(IMFMediaBuffer, GetCurrentLength), METHOD(IMFMediaBuffer, SetCurrentLength),
    METHOD(IMFMediaBuffer, GetMaxLength),
    UNKNOWN(IMF2DBuffer), {"IMF2DBuffer::Lock2D", lock_lines<IMF2DBuffer, &IMF2DBuffer::Lock2D>}, METHOD(IMF2DBuffer, Unlock2D),
    {"IMF2DBuffer::GetScanline0AndPitch", lock_lines<IMF2DBuffer, &IMF2DBuffer::GetScanline0AndPitch>}, METHOD(IMF2DBuffer, IsContiguousFormat), METHOD(IMF2DBuffer, GetContiguousLength),
    METHOD(IMF2DBuffer, ContiguousCopyTo), METHOD(IMF2DBuffer, ContiguousCopyFrom),
    ATTRIBUTES(IMFSample), METHOD(IMFSample, GetSampleFlags), METHOD(IMFSample, SetSampleFlags), METHOD(IMFSample, GetSampleTime), {"IMFSample::SetSampleTime", set_time},
    METHOD(IMFSample, GetSampleDuration), {"IMFSample::SetSampleDuration", set_duration}, METHOD(IMFSample, GetBufferCount), METHOD(IMFSample, GetBufferByIndex),
    METHOD(IMFSample, ConvertToContiguousBuffer), METHOD(IMFSample, AddBuffer), METHOD(IMFSample, RemoveBufferByIndex), METHOD(IMFSample, RemoveAllBuffers),
    METHOD(IMFSample, GetTotalLength), METHOD(IMFSample, CopyToBuffer),
    ATTRIBUTES(IMFMediaType), METHOD(IMFMediaType, GetMajorType), METHOD(IMFMediaType, IsCompressedFormat), METHOD(IMFMediaType, IsEqual),
    {"IMFMediaType::GetRepresentation", not_made<5>}, {"IMFMediaType::FreeRepresentation", not_made<5>},
    UNKNOWN(IMFAsyncResult), {"IMFAsyncResult::GetState", result_object<&IMFAsyncResult::GetState>}, METHOD(IMFAsyncResult, GetStatus), METHOD(IMFAsyncResult, SetStatus),
    {"IMFAsyncResult::GetObject", result_object<&IMFAsyncResult::GetObject>}, {"IMFAsyncResult::GetStateNoAddRef", result_state},
    UNKNOWN(IMFByteStream), METHOD(IMFByteStream, GetCapabilities), METHOD(IMFByteStream, GetLength), {"IMFByteStream::SetLength", stream_length},
    METHOD(IMFByteStream, GetCurrentPosition), {"IMFByteStream::SetCurrentPosition", stream_go}, METHOD(IMFByteStream, IsEndOfStream), METHOD(IMFByteStream, Read),
    {"IMFByteStream::BeginRead", stream_begin_read}, METHOD(IMFByteStream, EndRead), METHOD(IMFByteStream, Write), {"IMFByteStream::BeginWrite", stream_begin_write},
    METHOD(IMFByteStream, EndWrite), {"IMFByteStream::Seek", stream_seek}, METHOD(IMFByteStream, Flush), METHOD(IMFByteStream, Close),
    UNKNOWN(IMFMediaTypeHandler), METHOD(IMFMediaTypeHandler, IsMediaTypeSupported), METHOD(IMFMediaTypeHandler, GetMediaTypeCount), METHOD(IMFMediaTypeHandler, GetMediaTypeByIndex),
    METHOD(IMFMediaTypeHandler, SetCurrentMediaType), METHOD(IMFMediaTypeHandler, GetCurrentMediaType), METHOD(IMFMediaTypeHandler, GetMajorType),
    ATTRIBUTES(IMFStreamDescriptor), METHOD(IMFStreamDescriptor, GetStreamIdentifier), METHOD(IMFStreamDescriptor, GetMediaTypeHandler),
    ATTRIBUTES(IMFPresentationDescriptor), METHOD(IMFPresentationDescriptor, GetStreamDescriptorCount), METHOD(IMFPresentationDescriptor, GetStreamDescriptorByIndex),
    METHOD(IMFPresentationDescriptor, SelectStream), METHOD(IMFPresentationDescriptor, DeselectStream), METHOD(IMFPresentationDescriptor, Clone),
    UNKNOWN(IMFMediaSource), {"IMFMediaSource::GetEvent", not_made<2>}, {"IMFMediaSource::BeginGetEvent", source_begin_event}, {"IMFMediaSource::EndGetEvent", not_made<2>},
    {"IMFMediaSource::QueueEvent", not_made<4>}, METHOD(IMFMediaSource, GetCharacteristics), METHOD(IMFMediaSource, CreatePresentationDescriptor), {"IMFMediaSource::Start", source_start},
    METHOD(IMFMediaSource, Stop), METHOD(IMFMediaSource, Pause), METHOD(IMFMediaSource, Shutdown),
    UNKNOWN(IMFGetService), {"IMFGetService::GetService", get_service<IMFGetService>},
    UNKNOWN(IMFSourceResolver), {"IMFSourceResolver::CreateObjectFromURL", resolve_url}, {"IMFSourceResolver::CreateObjectFromByteStream", resolve_stream},
    {"IMFSourceResolver::BeginCreateObjectFromURL", resolve_url_later}, {"IMFSourceResolver::EndCreateObjectFromURL", resolve_end<&IMFSourceResolver::EndCreateObjectFromURL>},
    {"IMFSourceResolver::BeginCreateObjectFromByteStream", resolve_stream_later},
    {"IMFSourceResolver::EndCreateObjectFromByteStream", resolve_end<&IMFSourceResolver::EndCreateObjectFromByteStream>}, METHOD(IMFSourceResolver, CancelObjectCreation),
    UNKNOWN(IMFSourceReader), METHOD(IMFSourceReader, GetStreamSelection), METHOD(IMFSourceReader, SetStreamSelection), METHOD(IMFSourceReader, GetNativeMediaType),
    METHOD(IMFSourceReader, GetCurrentMediaType), METHOD(IMFSourceReader, SetCurrentMediaType), {"IMFSourceReader::SetCurrentPosition", reader_go}, METHOD(IMFSourceReader, ReadSample),
    METHOD(IMFSourceReader, Flush), {"IMFSourceReader::GetServiceForStream", reader_service}, {"IMFSourceReader::GetPresentationAttribute", reader_attribute},
    {nullptr, nullptr}};
