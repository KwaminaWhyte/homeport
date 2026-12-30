// OLE Automation for 64-bit programs: texts, variants and safe arrays. The conversions are in ole_variant.cpp and ole_extra.cpp.
#define OLE_64
#include "ole_places.h"

#include <oleauto.h>

#include <climits>
#include <unordered_set>

namespace {

enum : WORD { OF_I2 = 2, OF_BSTR = 8, OF_DISPATCH = 9, OF_VARIANT = 12, OF_UNKNOWN = 13, OF_BYTES = 17, OF_RECORD = 36 }; // VT_...
enum : WORD { ON_STACK = 1, IS_STATIC = 2, IS_EMBEDDED = 4, NOT_OURS = 7, FIXED = 0x10, HAS_RECORD = 0x20, HAS_IID = 0x40, HAS_TYPE = 0x80, OF_TEXTS = 0x100,
              OF_UNKNOWNS = 0x200, OF_DISPATCHES = 0x400, OF_VARIANTS = 0x800 }; // FADF_...
const HRESULT BAD_INDEX = static_cast<HRESULT>(0x8002000Bu), TOO_LARGE = static_cast<HRESULT>(0x8002000Au), IS_LOCKED = static_cast<HRESULT>(0x8002000Du),
              WRONG_TYPE = static_cast<HRESULT>(0x80020005u);

struct Bound { ULONG count; LONG first; };
struct Array { WORD sides, flags; ULONG each, locks; uint8_t *data; Bound bounds[1]; }; // the left-most side first, as Microsoft's page of SAFEARRAY says
static_assert(offsetof(Array, data) == 16 && offsetof(Array, bounds) == 24, "SAFEARRAY");
struct Variant { WORD type, none[3]; uint64_t value, more; };
static_assert(sizeof(Variant) == VARIANT_BYTES);

// Before an array lie 16 bytes: an interface's number, or in the last four what its elements are, or in the last eight their IRecordInfo.
struct Hidden { union { GUID iid; struct { uint32_t none[3], type; }; struct { uint64_t nothing, record; }; }; };
static_assert(sizeof(Hidden) == 16);
static Hidden &hidden(Array *a) { return reinterpret_cast<Hidden *>(a)[-1]; }
static uint64_t record_of(Array *a) { return a->flags & HAS_RECORD ? hidden(a).record : 0; }
static std::unordered_set<void *> &ours = *new std::unordered_set<void *>; // arrays and data that this file made

static Place place(const void *p) { return reinterpret_cast<Place>(p); }
template <class T> static T &at(void *p) { return *static_cast<T *>(p); }

static uint32_t size_of(WORD type)
{
    switch (type) {
    case 16: case 17: return 1;
    case 2: case 11: case 18: return 2;
    case 3: case 4: case 10: case 19: case 22: case 23: return 4;
    case 5: case 6: case 7: case 8: case 9: case 13: case 20: case 21: case 37: case 38: return 8; // the last two: whole numbers as long as addresses
    case 14: return 16;
    case 12: return VARIANT_BYTES;
    default: return 0;
    }
}
static bool total(const Array *a, uint64_t *count)
{
    unsigned __int128 all = 1;
    for (WORD i = 0; i < a->sides; ++i) if ((all *= a->bounds[i].count) > UINT32_MAX) return false;
    *count = static_cast<uint64_t>(all);
    return true;
}
static void *zeros(size_t bytes)
{
    void *p = std::calloc(1, bytes ? bytes : 1);
    if (p) ours.insert(p);
    return p;
}
static void let_go(void *p) { if (ours.erase(p)) std::free(p); }

static Array *new_array(uint32_t sides)
{
    if (!sides || sides > 0xffff) return nullptr;
    auto base = static_cast<Hidden *>(std::calloc(1, sizeof(Hidden) + offsetof(Array, bounds) + sides * sizeof(Bound)));
    if (!base) return nullptr;
    auto a = reinterpret_cast<Array *>(base + 1);
    a->sides = static_cast<WORD>(sides);
    ours.insert(a);
    return a;
}
static void end_array(Array *a)
{
    if (uint64_t record = record_of(a)) ole_guest_release(record);
    if (ours.erase(a)) std::free(&hidden(a));
}
static HRESULT new_data(Array *a)
{
    uint64_t count = 0;
    if (!total(a, &count)) return E_OUTOFMEMORY;
    let_go(a->data);
    a->data = static_cast<uint8_t *>(zeros(count * a->each));
    return a->data ? S_OK : E_OUTOFMEMORY;
}

// One element. A record's own functions clear and copy it: IRecordInfo's RecordClear, RecordCopy and GetSize.
static void clear_one(Array *a, void *one)
{
    if (a->flags & OF_VARIANTS) ole_variant_clear(place(one));
    else if (a->flags & OF_TEXTS) SysFreeString(std::exchange(at<BSTR>(one), nullptr));
    else if (a->flags & (OF_UNKNOWNS | OF_DISPATCHES)) ole_guest_release(std::exchange(at<uint64_t>(one), 0));
    else if (uint64_t record = record_of(a)) {
        const Place arguments[] = {place(one)};
        ole_guest_call_method(record, 4, arguments, 1, nullptr);
    }
}
static HRESULT copy_one(Array *a, void *to, const void *from, bool fresh) // fresh: nothing to free is there yet
{
    if (a->flags & OF_VARIANTS) {
        if (fresh) std::memset(to, 0, VARIANT_BYTES);
        return ole_variant_copy(place(to), place(from));
    }
    if (a->flags & (OF_TEXTS | OF_UNKNOWNS | OF_DISPATCHES)) {
        const uint64_t was = at<const uint64_t>(const_cast<void *>(from));
        uint64_t now = was;
        if (was && a->flags & OF_TEXTS) {
            if (!(now = ole_bstr_clone(was))) return E_OUTOFMEMORY;
        } else if (was) ole_guest_addref(was);
        if (!fresh) clear_one(a, to);
        return at<uint64_t>(to) = now, S_OK;
    }
    if (uint64_t record = record_of(a)) {
        const Place arguments[] = {place(from), place(to)};
        uint32_t result = 0;
        return ole_guest_call_method(record, 5, arguments, 2, &result) ? static_cast<HRESULT>(result) : E_INVALIDARG;
    }
    return std::memcpy(to, from, a->each), S_OK;
}
static HRESULT place_of(Array *a, const LONG *indices, void **out)
{
    if (!a || !indices || !a->sides) return E_INVALIDARG;
    uint64_t cell = 0;
    for (WORD i = 0; i < a->sides; ++i) { // the indices begin with the right-most side
        const Bound &b = a->bounds[i];
        const int64_t index = static_cast<int64_t>(indices[a->sides - 1 - i]) - b.first;
        if (index < 0 || index >= b.count) return BAD_INDEX;
        cell = cell * b.count + static_cast<uint64_t>(index);
    }
    *out = a->data ? a->data + cell * a->each : nullptr;
    return S_OK;
}

static HRESULT own_SafeArrayLock(Array *a) { return !a ? E_INVALIDARG : a->locks >= 0xffff ? E_UNEXPECTED : (++a->locks, S_OK); }
static HRESULT own_SafeArrayUnlock(Array *a) { return !a ? E_INVALIDARG : !a->locks ? E_UNEXPECTED : (--a->locks, S_OK); }
static HRESULT own_SafeArrayDestroyData(Array *a)
{
    uint64_t count = 0;
    if (!a || !total(a, &count)) return E_INVALIDARG;
    if (a->locks) return IS_LOCKED;
    if (!a->data) return S_OK;
    for (uint64_t i = 0; i < count; ++i) clear_one(a, a->data + i * a->each);
    if (a->flags & NOT_OURS) return std::memset(a->data, 0, count * a->each), S_OK;
    return let_go(std::exchange(a->data, nullptr)), S_OK;
}
static HRESULT own_SafeArrayDestroyDescriptor(Array *a)
{
    if (!a) return E_INVALIDARG;
    if (a->locks) return IS_LOCKED;
    if (!(a->flags & NOT_OURS)) end_array(a);
    return S_OK;
}
static HRESULT own_SafeArrayDestroy(Array *a)
{
    const HRESULT error = own_SafeArrayDestroyData(a);
    return FAILED(error) ? error : own_SafeArrayDestroyDescriptor(a);
}

static Array *create(WORD type, UINT sides, const Bound *bounds, void *extra, WORD flags)
{
    uint32_t each = size_of(type);
    const uint64_t record = type == OF_RECORD ? place(extra) : 0;
    if (record) {
        const Place arguments[] = {place(&each)};
        if (!ole_guest_call_method(record, 8, arguments, 1, nullptr)) return nullptr;
    }
    Array *a = bounds && each ? new_array(sides) : nullptr;
    if (!a) return nullptr;
    a->each = each, a->flags = flags;
    if (record) ole_guest_addref(record), hidden(a).record = record, a->flags |= HAS_RECORD;
    else if (type == OF_UNKNOWN || type == OF_DISPATCH) {
        hidden(a).iid = extra ? at<GUID>(extra) : GUID{type == OF_DISPATCH ? 0x20400u : 0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
        a->flags |= HAS_IID | (type == OF_DISPATCH ? OF_DISPATCHES : OF_UNKNOWNS);
    } else {
        hidden(a).type = type;
        a->flags |= HAS_TYPE | (type == OF_BSTR ? OF_TEXTS : type == OF_VARIANT ? OF_VARIANTS : 0);
    }
    for (UINT i = 0; i < sides; ++i) a->bounds[i] = bounds[sides - 1 - i];
    if (FAILED(new_data(a))) return end_array(a), nullptr;
    return a;
}
static Array *own_SafeArrayCreate(WORD type, UINT sides, const Bound *bounds) { return create(type, sides, bounds, nullptr, 0); }
static Array *own_SafeArrayCreateEx(WORD type, UINT sides, const Bound *bounds, void *extra) { return create(type, sides, bounds, extra, 0); }
static Array *own_SafeArrayCreateVectorEx(WORD type, LONG first, ULONG count, void *extra)
{
    const Bound bound = {count, first};
    return create(type, 1, &bound, extra, FIXED);
}
static Array *own_SafeArrayCreateVector(WORD type, LONG first, ULONG count) { return own_SafeArrayCreateVectorEx(type, first, count, nullptr); }
static HRESULT own_SafeArrayAllocDescriptor(UINT sides, Array **out)
{
    if (!out) return E_POINTER;
    if (!sides || sides > 0xffff) return *out = nullptr, E_INVALIDARG;
    return (*out = new_array(sides)) ? S_OK : E_OUTOFMEMORY;
}
static HRESULT own_SafeArrayAllocDescriptorEx(WORD type, UINT sides, Array **out)
{
    const HRESULT error = own_SafeArrayAllocDescriptor(sides, out);
    if (FAILED(error)) return error;
    Array *a = *out;
    a->each = size_of(type);
    if (type == OF_RECORD) a->flags = HAS_RECORD;
    else if (type == OF_UNKNOWN || type == OF_DISPATCH) {
        hidden(a).iid = GUID{type == OF_DISPATCH ? 0x20400u : 0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
        a->flags = HAS_IID | (type == OF_DISPATCH ? OF_DISPATCHES : OF_UNKNOWNS);
    } else hidden(a).type = type, a->flags = HAS_TYPE | (type == OF_BSTR ? OF_TEXTS : type == OF_VARIANT ? OF_VARIANTS : 0);
    return S_OK;
}
static HRESULT own_SafeArrayAllocData(Array *a) { return a ? new_data(a) : E_INVALIDARG; }

static UINT own_SafeArrayGetDim(const Array *a) { return a ? a->sides : 0; }
static UINT own_SafeArrayGetElemsize(const Array *a) { return a ? a->each : 0; }
static HRESULT own_SafeArrayGetLBound(const Array *a, UINT side, LONG *out)
{
    if (!a || !out) return E_INVALIDARG;
    if (!side || side > a->sides) return BAD_INDEX;
    return *out = a->bounds[a->sides - side].first, S_OK;
}
static HRESULT own_SafeArrayGetUBound(const Array *a, UINT side, LONG *out)
{
    if (!a || !out) return E_INVALIDARG;
    if (!side || side > a->sides) return BAD_INDEX;
    const Bound &b = a->bounds[a->sides - side];
    const int64_t last = static_cast<int64_t>(b.first) + b.count - 1;
    if (last > INT_MAX || last < INT_MIN) return TOO_LARGE;
    return *out = static_cast<LONG>(last), S_OK;
}
static HRESULT own_SafeArrayGetVartype(Array *a, WORD *out)
{
    if (!a || !out) return E_INVALIDARG;
    if (a->flags & HAS_RECORD) *out = OF_RECORD;
    else if (a->flags & HAS_IID) *out = a->flags & OF_DISPATCHES ? OF_DISPATCH : OF_UNKNOWN;
    else if (a->flags & HAS_TYPE) *out = static_cast<WORD>(hidden(a).type);
    else return E_INVALIDARG;
    return S_OK;
}
static HRESULT own_SafeArrayAccessData(Array *a, void **out)
{
    if (!a || !out) return E_INVALIDARG;
    const HRESULT error = own_SafeArrayLock(a);
    return *out = FAILED(error) ? nullptr : a->data, error;
}
static HRESULT own_SafeArrayPtrOfIndex(Array *a, const LONG *indices, void **out)
{
    if (!out) return E_INVALIDARG;
    return *out = nullptr, place_of(a, indices, out);
}
static HRESULT own_SafeArrayGetElement(Array *a, const LONG *indices, void *out)
{
    void *one = nullptr;
    const HRESULT error = out ? place_of(a, indices, &one) : E_INVALIDARG;
    return FAILED(error) ? error : one ? copy_one(a, out, one, true) : E_INVALIDARG;
}
static HRESULT own_SafeArrayPutElement(Array *a, const LONG *indices, const void *value) // a text or an object comes itself, not its address
{
    void *one = nullptr;
    const HRESULT error = place_of(a, indices, &one);
    if (FAILED(error)) return error;
    const bool itself = a->flags & (OF_TEXTS | OF_UNKNOWNS | OF_DISPATCHES);
    if (!one || (!value && !itself)) return E_INVALIDARG;
    return copy_one(a, one, itself ? &value : value, false);
}
static HRESULT copy_data(Array *from, Array *to, bool fresh)
{
    uint64_t count = 0;
    if (!total(from, &count) || (count && (!from->data || !to->data))) return E_INVALIDARG;
    for (uint64_t i = 0; i < count; ++i) {
        const HRESULT error = copy_one(from, to->data + i * from->each, from->data + i * from->each, fresh);
        if (FAILED(error)) return error;
    }
    return S_OK;
}
static HRESULT own_SafeArrayCopy(Array *a, Array **out)
{
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!a) return S_OK;
    if (!a->sides || !a->each) return E_INVALIDARG;
    Array *copy = new_array(a->sides);
    if (!copy) return E_OUTOFMEMORY;
    copy->each = a->each, copy->flags = a->flags & static_cast<WORD>(~(NOT_OURS | FIXED));
    if (a->flags & (HAS_RECORD | HAS_IID | HAS_TYPE)) hidden(copy) = hidden(a);
    if (uint64_t record = record_of(copy)) ole_guest_addref(record);
    std::copy_n(a->bounds, a->sides, copy->bounds);
    HRESULT error = new_data(copy);
    if (SUCCEEDED(error)) error = copy_data(a, copy, true);
    if (FAILED(error)) return own_SafeArrayDestroy(copy), error;
    return *out = copy, S_OK;
}
static HRESULT own_SafeArrayCopyData(Array *from, Array *to)
{
    if (!from || !to || from->sides != to->sides || from->each != to->each || (from->flags ^ to->flags) & (HAS_RECORD | OF_TEXTS | OF_UNKNOWNS | OF_DISPATCHES | OF_VARIANTS)) return E_INVALIDARG;
    for (WORD i = 0; i < from->sides; ++i) if (from->bounds[i].count != to->bounds[i].count) return E_INVALIDARG;
    return from == to ? S_OK : copy_data(from, to, false);
}
// The right-most side only, whose elements lie together: the last of the bounds, and the first of the indices.
static HRESULT own_SafeArrayRedim(Array *a, const Bound *bound)
{
    if (!a || !bound || !a->sides) return E_INVALIDARG;
    if (a->flags & FIXED || a->locks) return IS_LOCKED;
    uint64_t before = 0, after = 0;
    Bound &side = a->bounds[a->sides - 1];
    const Bound was = side;
    if (!total(a, &before)) return E_INVALIDARG;
    side = *bound;
    auto data = total(a, &after) ? static_cast<uint8_t *>(zeros(after * a->each)) : nullptr;
    if (!data) return side = was, E_OUTOFMEMORY;
    const uint64_t rows = a->data && was.count ? before / was.count : 0, kept = std::min(was.count, bound->count);
    for (uint64_t row = 0; row < rows; ++row) {
        uint8_t *from = a->data + row * was.count * a->each;
        for (uint64_t i = kept; i < was.count; ++i) clear_one(a, from + i * a->each);
        if (kept) std::memcpy(data + row * bound->count * a->each, from, kept * a->each);
    }
    let_go(a->data);
    return a->data = data, S_OK;
}
static HRESULT own_SafeArrayGetIID(Array *a, GUID *out) { return a && out && a->flags & HAS_IID ? (*out = hidden(a).iid, S_OK) : E_INVALIDARG; }
static HRESULT own_SafeArraySetIID(Array *a, const GUID *iid) { return a && iid && a->flags & HAS_IID ? (hidden(a).iid = *iid, S_OK) : E_INVALIDARG; }
static HRESULT own_SafeArrayGetRecordInfo(Array *a, uint64_t *out)
{
    if (!a || !out || !(a->flags & HAS_RECORD)) return E_INVALIDARG;
    return ole_guest_addref(*out = hidden(a).record), S_OK;
}
static HRESULT own_SafeArraySetRecordInfo(Array *a, uint64_t record)
{
    if (!a || !(a->flags & HAS_RECORD)) return E_INVALIDARG;
    ole_guest_addref(record), ole_guest_release(std::exchange(hidden(a).record, record));
    return S_OK;
}

// -- Variants and texts ----------------------------------------------------------------------------------------------------

static void own_VariantInit(Variant *v) { if (v) *v = {}; }
static HRESULT own_VariantClear(Variant *v) { return ole_variant_clear(place(v)); }
static HRESULT own_VariantCopy(Variant *to, const Variant *from) { return ole_variant_copy(place(to), place(from)); }
static HRESULT own_VariantCopyInd(Variant *to, const Variant *from) { return ole_variant_copy_ind(place(to), place(from)); }
static HRESULT own_VariantChangeTypeEx(Variant *to, const Variant *from, DWORD language, WORD flags, WORD type)
    { return ole_variant_change_type(place(to), place(from), language, flags, type); }
static HRESULT own_VariantChangeType(Variant *to, const Variant *from, WORD flags, WORD type) { return own_VariantChangeTypeEx(to, from, 0, flags, type); }
static HRESULT own_VarI8FromStr(const WCHAR *text, DWORD, ULONG, int64_t *out)
{
    BSTR copy = SysAllocString(text);
    const HRESULT error = copy ? ole_vari8_from_str(place(copy), place(out)) : WRONG_TYPE;
    return SysFreeString(copy), error;
}
static UINT own_SysStringByteLen(BSTR text) { return text ? at<UINT>(reinterpret_cast<char *>(text) - 4) : 0; }
static BSTR own_SysAllocStringByteLen(const char *bytes, UINT count)
{
    BSTR out = SysAllocStringLen(nullptr, count / 2 + 1);
    if (!out) return nullptr;
    if (bytes) std::memcpy(out, bytes, count);
    at<UINT>(reinterpret_cast<char *>(out) - 4) = count;
    return out;
}
static BOOL own_SysReAllocStringLen(BSTR *text, const WCHAR *from, UINT length)
{
    if (!text) return FALSE;
    BSTR now = SysAllocStringLen(from, length); // first: from may be in the old one
    if (!now) return FALSE;
    if (!from && *text) std::memcpy(now, *text, std::min(SysStringLen(*text), length) * sizeof(WCHAR));
    return SysFreeString(std::exchange(*text, now)), TRUE;
}
static BOOL own_SysReAllocString(BSTR *text, const WCHAR *from)
{
    UINT length = 0;
    while (from && from[length]) ++length;
    return own_SysReAllocStringLen(text, from, length);
}
static HRESULT own_VectorFromBstr(BSTR text, Array **out)
{
    if (!out) return E_POINTER;
    *out = reinterpret_cast<Array *>(ole_safe_array_from_guest_bytes_ui1(place(text), own_SysStringByteLen(text)));
    return *out ? S_OK : E_OUTOFMEMORY;
}
static HRESULT own_BstrFromVector(Array *a, BSTR *out)
{
    if (!out) return E_POINTER;
    const uint8_t *bytes = nullptr;
    uint32_t count = 0;
    *out = nullptr;
    const HRESULT error = ole_safe_array_vector_ui1(place(a), &bytes, &count);
    if (FAILED(error)) return error;
    return (*out = own_SysAllocStringByteLen(reinterpret_cast<const char *>(bytes), count)) ? S_OK : E_OUTOFMEMORY;
}

} // namespace

HRESULT ole_safe_array_destroy(Place a) { return own_SafeArrayDestroy(reinterpret_cast<Array *>(a)); }
HRESULT ole_safe_array_copy(Place a, Place *out)
{
    Array *copy = nullptr;
    const HRESULT error = own_SafeArrayCopy(reinterpret_cast<Array *>(a), &copy);
    return *out = place(copy), error;
}
HRESULT ole_safe_array_vector_ui1(Place from, const uint8_t **bytes, uint32_t *count)
{
    auto a = reinterpret_cast<Array *>(from);
    if (!a) return E_INVALIDARG;
    if (a->sides != 1 || a->each != 1 || !(a->flags & HAS_TYPE) || hidden(a).type != OF_BYTES) return WRONG_TYPE;
    return *bytes = a->data, *count = a->bounds[0].count, S_OK;
}
Place ole_safe_array_from_guest_bytes_ui1(Place bytes, uint32_t count)
{
    Array *a = own_SafeArrayCreateVector(OF_BYTES, 0, count);
    if (a && count) std::memcpy(a->data, reinterpret_cast<const void *>(bytes), count);
    return place(a);
}

BRIDGE_TABLE64(guest_ole64) {
    OWN64(SafeArrayLock), OWN64(SafeArrayUnlock), {"SafeArrayUnaccessData", automatic64<&own_SafeArrayUnlock>, reinterpret_cast<const void *>(&own_SafeArrayUnlock)},
    OWN64(SafeArrayDestroyData), OWN64(SafeArrayDestroyDescriptor), OWN64(SafeArrayDestroy), OWN64(SafeArrayCreate), OWN64(SafeArrayCreateEx),
    OWN64(SafeArrayCreateVector), OWN64(SafeArrayCreateVectorEx), OWN64(SafeArrayAllocDescriptor), OWN64(SafeArrayAllocDescriptorEx), OWN64(SafeArrayAllocData),
    OWN64(SafeArrayGetDim), OWN64(SafeArrayGetElemsize), OWN64(SafeArrayGetLBound), OWN64(SafeArrayGetUBound), OWN64(SafeArrayGetVartype),
    OWN64(SafeArrayAccessData), OWN64(SafeArrayPtrOfIndex), OWN64(SafeArrayGetElement), OWN64(SafeArrayPutElement), OWN64(SafeArrayCopy),
    OWN64(SafeArrayCopyData), OWN64(SafeArrayRedim), OWN64(SafeArrayGetIID), OWN64(SafeArraySetIID), OWN64(SafeArrayGetRecordInfo), OWN64(SafeArraySetRecordInfo),
    OWN64(VariantInit), OWN64(VariantClear), OWN64(VariantCopy), OWN64(VariantCopyInd), OWN64(VariantChangeType), OWN64(VariantChangeTypeEx), OWN64(VarI8FromStr),
    OWN64(SysStringByteLen), OWN64(SysAllocStringByteLen), OWN64(SysReAllocString), OWN64(SysReAllocStringLen), OWN64(VectorFromBstr), OWN64(BstrFromVector),
    {nullptr, nullptr, nullptr},
};
