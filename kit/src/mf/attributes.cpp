/* The attributes of Media Foundation: values of a few kinds, each under an identifier. Types, samples and descriptors are made of them. */
#include "mf.h"

#include <cstring>

namespace mf {

template <class T> static T *copied(const T *from, size_t count)
{
    auto to = static_cast<T *>(CoTaskMemAlloc(sizeof(T) * (count ? count : 1)));
    if (to) memcpy(to, from, sizeof(T) * count);
    return to;
}

bool Value::operator==(const Value &other) const
{
    return type == other.type && number == other.number && guid == other.guid && text == other.text && bytes == other.bytes && object.get() == other.object.get();
}

HRESULT from_variant(const PROPVARIANT &from, Value *to)
{
    *to = {};
    to->type = static_cast<MF_ATTRIBUTE_TYPE>(from.vt);
    switch (from.vt) {
    case MF_ATTRIBUTE_UINT32: to->number = from.ulVal; return S_OK;
    case MF_ATTRIBUTE_UINT64: case MF_ATTRIBUTE_DOUBLE: to->number = from.uhVal.QuadPart; return S_OK;
    case MF_ATTRIBUTE_GUID: to->guid = *from.puuid; return S_OK;
    case MF_ATTRIBUTE_STRING: to->text.assign(from.pwszVal, from.pwszVal + lstrlenW(from.pwszVal) + 1); return S_OK;
    case MF_ATTRIBUTE_BLOB: to->bytes.assign(from.blob.pBlobData, from.blob.pBlobData + from.blob.cbSize); return S_OK;
    case MF_ATTRIBUTE_IUNKNOWN: to->object = Held<>(from.punkVal); return S_OK;
    default: return MF_E_INVALIDTYPE;
    }
}

HRESULT to_variant(const Value &from, PROPVARIANT *to)
{
    *to = {};
    to->vt = static_cast<WORD>(from.type);
    switch (from.type) {
    case MF_ATTRIBUTE_UINT32: to->ulVal = static_cast<ULONG>(from.number); return S_OK;
    case MF_ATTRIBUTE_UINT64: case MF_ATTRIBUTE_DOUBLE: to->uhVal.QuadPart = from.number; return S_OK;
    case MF_ATTRIBUTE_GUID: return (to->puuid = copied(&from.guid, 1)) ? S_OK : E_OUTOFMEMORY;
    case MF_ATTRIBUTE_STRING: return (to->pwszVal = copied(from.text.data(), from.text.size())) ? S_OK : E_OUTOFMEMORY;
    case MF_ATTRIBUTE_BLOB: to->blob.cbSize = static_cast<ULONG>(from.bytes.size()); return (to->blob.pBlobData = copied(from.bytes.data(), from.bytes.size())) ? S_OK : E_OUTOFMEMORY;
    case MF_ATTRIBUTE_IUNKNOWN: to->punkVal = from.object.given(); return S_OK;
    }
    return MF_E_INVALIDTYPE;
}

void clear(PROPVARIANT *value)
{
    if (value->vt == MF_ATTRIBUTE_IUNKNOWN && value->punkVal) call(value->punkVal, 2);
    else if (value->vt == MF_ATTRIBUTE_BLOB) CoTaskMemFree(value->blob.pBlobData);
    else if (value->vt == MF_ATTRIBUTE_GUID || value->vt == MF_ATTRIBUTE_STRING) CoTaskMemFree(value->pwszVal);
    *value = {};
}

const Value *Store::find(REFGUID key, MF_ATTRIBUTE_TYPE type, HRESULT *problem) const
{
    const auto found = all.find(key);
    *problem = found == all.end() ? MF_E_ATTRIBUTENOTFOUND : found->second.type != type ? MF_E_INVALIDTYPE : S_OK;
    return *problem ? nullptr : &found->second;
}

bool Store::same(IMFAttributes *theirs, MF_ATTRIBUTES_MATCH_TYPE how)
{
    UINT32 count = 0;
    call(theirs, 30, &count);
    if (how == MF_ATTRIBUTES_MATCH_SMALLER) how = all.size() <= count ? MF_ATTRIBUTES_MATCH_OUR_ITEMS : MF_ATTRIBUTES_MATCH_THEIR_ITEMS;
    if (how == MF_ATTRIBUTES_MATCH_ALL_ITEMS && count != all.size()) return false;
    UINT32 both = 0;
    for (const auto &[key, value] : all) {
        PROPVARIANT other = {};
        const bool there = !static_cast<HRESULT>(call(theirs, 3, &key, &other));
        Value read;
        const bool equal = there && !from_variant(other, &read) && read == value;
        if (there) clear(&other), ++both;
        if (!equal && (there || (how != MF_ATTRIBUTES_MATCH_THEIR_ITEMS && how != MF_ATTRIBUTES_MATCH_INTERSECTION))) return false;
    }
    return how != MF_ATTRIBUTES_MATCH_THEIR_ITEMS || both == count;
}

#define EACH(result, name) template <class I> result STDMETHODCALLTYPE Attributes<I>::name
EACH(HRESULT, GetItem)(REFGUID key, PROPVARIANT *value)
{
    const auto found = store.all.find(key);
    if (found == store.all.end()) return MF_E_ATTRIBUTENOTFOUND;
    return value ? to_variant(found->second, value) : S_OK;
}
EACH(HRESULT, GetItemType)(REFGUID key, MF_ATTRIBUTE_TYPE *type)
{
    const auto found = store.all.find(key);
    if (found == store.all.end()) return MF_E_ATTRIBUTENOTFOUND;
    return *type = found->second.type, S_OK;
}
EACH(HRESULT, CompareItem)(REFGUID key, REFPROPVARIANT value, BOOL *same)
{
    Value other;
    const auto found = store.all.find(key);
    *same = found != store.all.end() && !from_variant(value, &other) && other == found->second;
    return S_OK;
}
EACH(HRESULT, Compare)(IMFAttributes *theirs, MF_ATTRIBUTES_MATCH_TYPE how, BOOL *same)
{
    if (!theirs || !same) return E_POINTER;
    return *same = store.same(theirs, how), S_OK;
}
EACH(HRESULT, GetUINT32)(REFGUID key, UINT32 *value)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_UINT32, &problem)) *value = static_cast<UINT32>(found->number);
    return problem;
}
EACH(HRESULT, GetUINT64)(REFGUID key, UINT64 *value)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_UINT64, &problem)) *value = found->number;
    return problem;
}
EACH(HRESULT, GetDouble)(REFGUID key, double *value)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_DOUBLE, &problem)) memcpy(value, &found->number, sizeof *value);
    return problem;
}
EACH(HRESULT, GetGUID)(REFGUID key, GUID *value)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_GUID, &problem)) *value = found->guid;
    return problem;
}
EACH(HRESULT, GetStringLength)(REFGUID key, UINT32 *length)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_STRING, &problem)) *length = static_cast<UINT32>(found->text.size() - 1);
    return problem;
}
EACH(HRESULT, GetString)(REFGUID key, LPWSTR value, UINT32 size, UINT32 *length)
{
    HRESULT problem;
    const Value *found = store.find(key, MF_ATTRIBUTE_STRING, &problem);
    if (!found) return problem;
    if (length) *length = static_cast<UINT32>(found->text.size() - 1);
    if (size < found->text.size()) return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    return memcpy(value, found->text.data(), found->text.size() * sizeof *value), S_OK;
}
EACH(HRESULT, GetAllocatedString)(REFGUID key, LPWSTR *value, UINT32 *length)
{
    HRESULT problem;
    const Value *found = store.find(key, MF_ATTRIBUTE_STRING, &problem);
    if (!found) return problem;
    if (length) *length = static_cast<UINT32>(found->text.size() - 1);
    return (*value = copied(found->text.data(), found->text.size())) ? S_OK : E_OUTOFMEMORY;
}
EACH(HRESULT, GetBlobSize)(REFGUID key, UINT32 *size)
{
    HRESULT problem;
    if (const Value *found = store.find(key, MF_ATTRIBUTE_BLOB, &problem)) *size = static_cast<UINT32>(found->bytes.size());
    return problem;
}
EACH(HRESULT, GetBlob)(REFGUID key, UINT8 *value, UINT32 room, UINT32 *size)
{
    HRESULT problem;
    const Value *found = store.find(key, MF_ATTRIBUTE_BLOB, &problem);
    if (!found) return problem;
    if (size) *size = static_cast<UINT32>(found->bytes.size());
    if (room < found->bytes.size()) return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    return memcpy(value, found->bytes.data(), found->bytes.size()), S_OK;
}
EACH(HRESULT, GetAllocatedBlob)(REFGUID key, UINT8 **value, UINT32 *size)
{
    HRESULT problem;
    const Value *found = store.find(key, MF_ATTRIBUTE_BLOB, &problem);
    if (!found) return problem;
    if (size) *size = static_cast<UINT32>(found->bytes.size());
    return (*value = copied(found->bytes.data(), found->bytes.size())) ? S_OK : E_OUTOFMEMORY;
}
EACH(HRESULT, GetUnknown)(REFGUID key, REFIID iid, void **out)
{
    HRESULT problem;
    const Value *found = store.find(key, MF_ATTRIBUTE_IUNKNOWN, &problem);
    if (!found || !found->object) return *out = nullptr, found ? E_NOINTERFACE : problem;
    return static_cast<HRESULT>(call(found->object.get(), 0, &iid, out));
}
EACH(HRESULT, SetItem)(REFGUID key, REFPROPVARIANT value)
{
    Value made;
    const HRESULT result = from_variant(value, &made);
    return result ? result : store.put(key, std::move(made));
}
EACH(HRESULT, SetDouble)(REFGUID key, double value)
{
    UINT64 bits;
    memcpy(&bits, &value, sizeof bits);
    return store.number(key, MF_ATTRIBUTE_DOUBLE, bits);
}
EACH(HRESULT, SetGUID)(REFGUID key, REFGUID value)
{
    Value made;
    made.type = MF_ATTRIBUTE_GUID, made.guid = value;
    return store.put(key, std::move(made));
}
EACH(HRESULT, SetString)(REFGUID key, LPCWSTR value)
{
    if (!value) return E_INVALIDARG;
    Value made;
    made.type = MF_ATTRIBUTE_STRING, made.text.assign(value, value + lstrlenW(value) + 1);
    return store.put(key, std::move(made));
}
EACH(HRESULT, SetBlob)(REFGUID key, const UINT8 *value, UINT32 size)
{
    Value made;
    made.type = MF_ATTRIBUTE_BLOB, made.bytes.assign(value, value + size);
    return store.put(key, std::move(made));
}
EACH(HRESULT, SetUnknown)(REFGUID key, IUnknown *value)
{
    Value made;
    made.type = MF_ATTRIBUTE_IUNKNOWN, made.object = Held<>(value);
    return store.put(key, std::move(made));
}
EACH(HRESULT, GetItemByIndex)(UINT32 index, GUID *key, PROPVARIANT *value)
{
    if (index >= store.all.size()) return E_INVALIDARG;
    const auto found = std::next(store.all.begin(), index);
    *key = found->first;
    return value ? to_variant(found->second, value) : S_OK;
}
EACH(HRESULT, CopyAllItems)(IMFAttributes *to)
{
    if (!to) return E_POINTER;
    call(to, 20);
    for (const auto &[key, value] : store.all) {
        PROPVARIANT one = {};
        HRESULT result = to_variant(value, &one);
        if (!result) result = static_cast<HRESULT>(call(to, 18, &key, &one));
        clear(&one);
        if (FAILED(result)) return result;
    }
    return S_OK;
}

template class Attributes<IMFAttributes>;
template class Attributes<IMFMediaType>;
template class Attributes<IMFSample>;
template class Attributes<IMFStreamDescriptor>;
template class Attributes<IMFPresentationDescriptor>;

}
