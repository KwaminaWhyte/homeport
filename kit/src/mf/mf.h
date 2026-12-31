/* What the parts of Media Foundation share. The objects are the kit's own; streams, callbacks and whatever a program puts into
 * attributes may be the program's, and are only called through the host (see host.h). */
#ifndef KIT_MF_H
#define KIT_MF_H

#include "../dshow/film.h"
#include "host.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace mf {

enum : LONGLONG { SECOND = 10000000 };

class Counted { /* begins with one reference */
  public:
    virtual ~Counted() = default;
    ULONG more() { return ++references_; }
    ULONG less()
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }

  private:
    std::atomic<ULONG> references_{1};
};
#define COUNTED \
    STDMETHODIMP_(ULONG) AddRef() override { return more(); } \
    STDMETHODIMP_(ULONG) Release() override { return less(); }

/* A call of an object that may be the program's, by the method's place in its table. */
template <class... A> uint64_t call(IUnknown *object, int slot, A... arguments)
{
    const uint64_t words[sizeof...(A) + 1] = {(uint64_t)(arguments)...};
    return kit_mf_host()->call(object, slot, words, (int)sizeof...(A));
}

/* A reference to such an object. */
template <class T = IUnknown> class Held {
  public:
    Held() = default;
    explicit Held(T *object, bool taken = false) : object_(object) { if (object && !taken) call(object, 1); }
    Held(const Held &other) : Held(other.object_) {}
    Held(Held &&other) noexcept : object_(std::exchange(other.object_, nullptr)) {}
    Held &operator=(Held other) noexcept { return std::swap(object_, other.object_), *this; }
    ~Held() { if (object_) call(object_, 2); }
    T *get() const { return object_; }
    T *given() const { if (object_) call(object_, 1); return object_; } /* with a reference for whoever gets it */
    explicit operator bool() const { return object_; }

  private:
    T *object_ = nullptr;
};

struct Value {
    MF_ATTRIBUTE_TYPE type = MF_ATTRIBUTE_UINT32;
    UINT64 number = 0; /* or the bits of a double */
    GUID guid = {};
    std::vector<WCHAR> text; /* with its end */
    std::vector<BYTE> bytes;
    Held<> object;
    bool operator==(const Value &other) const;
};
struct Before { bool operator()(const GUID &a, const GUID &b) const { return memcmp(&a, &b, sizeof a) < 0; } };

HRESULT from_variant(const PROPVARIANT &from, Value *to);
HRESULT to_variant(const Value &from, PROPVARIANT *to);
void clear(PROPVARIANT *value);

class Store {
  public:
    std::map<GUID, Value, Before> all;
    const Value *find(REFGUID key, MF_ATTRIBUTE_TYPE type, HRESULT *problem) const;
    HRESULT put(REFGUID key, Value value) { return all[key] = std::move(value), S_OK; }
    HRESULT number(REFGUID key, MF_ATTRIBUTE_TYPE type, UINT64 value) { Value v; v.type = type, v.number = value; return put(key, std::move(v)); }
    bool same(IMFAttributes *theirs, MF_ATTRIBUTES_MATCH_TYPE how);
};

/* An interface that is made from IMFAttributes, with those methods done. */
template <class I> class Attributes : public I, public Counted {
  public:
    Store store;
    COUNTED
    STDMETHODIMP GetItem(REFGUID key, PROPVARIANT *value) override;
    STDMETHODIMP GetItemType(REFGUID key, MF_ATTRIBUTE_TYPE *type) override;
    STDMETHODIMP CompareItem(REFGUID key, REFPROPVARIANT value, BOOL *same) override;
    STDMETHODIMP Compare(IMFAttributes *theirs, MF_ATTRIBUTES_MATCH_TYPE how, BOOL *same) override;
    STDMETHODIMP GetUINT32(REFGUID key, UINT32 *value) override;
    STDMETHODIMP GetUINT64(REFGUID key, UINT64 *value) override;
    STDMETHODIMP GetDouble(REFGUID key, double *value) override;
    STDMETHODIMP GetGUID(REFGUID key, GUID *value) override;
    STDMETHODIMP GetStringLength(REFGUID key, UINT32 *length) override;
    STDMETHODIMP GetString(REFGUID key, LPWSTR value, UINT32 size, UINT32 *length) override;
    STDMETHODIMP GetAllocatedString(REFGUID key, LPWSTR *value, UINT32 *length) override;
    STDMETHODIMP GetBlobSize(REFGUID key, UINT32 *size) override;
    STDMETHODIMP GetBlob(REFGUID key, UINT8 *value, UINT32 room, UINT32 *size) override;
    STDMETHODIMP GetAllocatedBlob(REFGUID key, UINT8 **value, UINT32 *size) override;
    STDMETHODIMP GetUnknown(REFGUID key, REFIID iid, void **out) override;
    STDMETHODIMP SetItem(REFGUID key, REFPROPVARIANT value) override;
    STDMETHODIMP DeleteItem(REFGUID key) override { return store.all.erase(key), S_OK; }
    STDMETHODIMP DeleteAllItems() override { return store.all.clear(), S_OK; }
    STDMETHODIMP SetUINT32(REFGUID key, UINT32 value) override { return store.number(key, MF_ATTRIBUTE_UINT32, value); }
    STDMETHODIMP SetUINT64(REFGUID key, UINT64 value) override { return store.number(key, MF_ATTRIBUTE_UINT64, value); }
    STDMETHODIMP SetDouble(REFGUID key, double value) override;
    STDMETHODIMP SetGUID(REFGUID key, REFGUID value) override;
    STDMETHODIMP SetString(REFGUID key, LPCWSTR value) override;
    STDMETHODIMP SetBlob(REFGUID key, const UINT8 *value, UINT32 size) override;
    STDMETHODIMP SetUnknown(REFGUID key, IUnknown *value) override;
    STDMETHODIMP LockStore() override { return S_OK; }
    STDMETHODIMP UnlockStore() override { return S_OK; }
    STDMETHODIMP GetCount(UINT32 *count) override { return count ? *count = (UINT32)store.all.size(), S_OK : E_POINTER; }
    STDMETHODIMP GetItemByIndex(UINT32 index, GUID *key, PROPVARIANT *value) override;
    STDMETHODIMP CopyAllItems(IMFAttributes *to) override;
};

class MediaType final : public Attributes<IMFMediaType> {
  public:
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override;
    STDMETHODIMP GetMajorType(GUID *major) override { return GetGUID(MF_MT_MAJOR_TYPE, major); }
    STDMETHODIMP IsCompressedFormat(BOOL *compressed) override;
    STDMETHODIMP IsEqual(IMFMediaType *other, DWORD *flags) override;
    STDMETHODIMP GetRepresentation(GUID, void **) override { return E_NOTIMPL; }
    STDMETHODIMP FreeRepresentation(GUID, void *) override { return E_NOTIMPL; }
};
inline UINT64 pair(UINT32 high, UINT32 low) { return (UINT64)high << 32 | low; }

/* A buffer of bytes; with a pitch it is a picture too (IMF2DBuffer). */
IMFMediaBuffer *make_buffer(size_t size, LONG pitch = 0);
IMFSample *make_sample(IMFMediaBuffer *buffer, LONGLONG time, LONGLONG duration); /* takes the reference of the buffer */

/* A film that was opened from a file or a stream. */
IMFMediaType *film_type(const FilmFacts &facts, bool picture); /* as it is in the file */
HRESULT open_source(IMFByteStream *stream, LPCWSTR url, IMFMediaSource **out);
struct Opened { std::string path; bool ours; }; /* ours: a copy, to delete */
const Opened *opened_by(IMFMediaSource *source); /* NULL when the source is not the kit's */

void work(std::function<void()> item); /* later, on the thread for Media Foundation's own work */

}

#endif
