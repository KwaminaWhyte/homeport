// COM startup, task memory, guest BSTRs, variants and safe arrays.
#include "bridge.h"

#include <ole2.h>

#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

uint32_t ole_bstr_alloc(uint32_t text, uint32_t length);
uint32_t ole_bstr_clone(uint32_t bstr);
void ole_bstr_free(uint32_t bstr);
uint32_t ole_bstr_len(uint32_t bstr);
bool ole_guest_addref(uint32_t object);
bool ole_guest_release(uint32_t object);
HRESULT ole_variant_clear(uint32_t v);
HRESULT ole_variant_copy(uint32_t dest, uint32_t src);
HRESULT ole_variant_copy_ind(uint32_t dest, uint32_t src);
HRESULT ole_variant_change_type(uint32_t dest, uint32_t src, uint32_t lcid, uint16_t wflags, uint16_t vt);
HRESULT ole_vari8_from_str(uint32_t bstr, uint32_t out);
uint32_t ole_bstr_alloc_bytes(const uint8_t *bytes, uint32_t count);
bool ole_guest_readable(uint32_t at, uint32_t bytes);
bool ole_guest_call_method(uint32_t object, unsigned slot, const uint32_t *args, int count, uint32_t *result);
namespace {

const HRESULT DISP_E_BADINDEX = static_cast<HRESULT>(0x8002000Bu);
const HRESULT DISP_E_OVERFLOW = static_cast<HRESULT>(0x8002000Au);
const HRESULT DISP_E_ARRAYISLOCKED = static_cast<HRESULT>(0x8002000Du);
const HRESULT DISP_E_TYPEMISMATCH = static_cast<HRESULT>(0x80020005u);

enum : uint16_t {
    VT_EMPTY = 0, VT_NULL = 1, VT_I2 = 2, VT_I4 = 3, VT_R4 = 4, VT_R8 = 5, VT_CY = 6, VT_DATE = 7,
    VT_BSTR = 8, VT_DISPATCH = 9, VT_ERROR = 10, VT_BOOL = 11, VT_VARIANT = 12, VT_UNKNOWN = 13,
    VT_DECIMAL = 14, VT_I1 = 16, VT_UI1 = 17, VT_UI2 = 18, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21,
    VT_INT = 22, VT_UINT = 23, VT_RECORD = 36,
};
enum : uint16_t {
    VT_VECTOR = 0x1000, VT_ARRAY = 0x2000, VT_BYREF = 0x4000, VT_RESERVED = 0x8000, VT_TYPEMASK = 0x0fff,
};
enum : uint16_t {
    FADF_AUTO = 0x0001, FADF_STATIC = 0x0002, FADF_EMBEDDED = 0x0004, FADF_FIXEDSIZE = 0x0010,
    FADF_RECORD = 0x0020, FADF_HAVEIID = 0x0040, FADF_HAVEVARTYPE = 0x0080, FADF_BSTR = 0x0100,
    FADF_UNKNOWN = 0x0200, FADF_DISPATCH = 0x0400, FADF_VARIANT = 0x0800,
};

const GUID GUEST_IID_IDispatch = {0x00020400, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
const GUID GUEST_IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
const size_t HIDDEN_BYTES = 16; // GUID at -16, vartype or record info at -4

static void zero_guest(uint32_t at, size_t n)
{
    if (at && n) std::memset(&M8(at), 0, n);
}
static uint32_t sa_element_size(uint16_t vt)
{
    switch (vt & VT_TYPEMASK) {
    case VT_I1: case VT_UI1: return 1;
    case VT_I2: case VT_UI2: case VT_BOOL: return 2;
    case VT_I4: case VT_UI4: case VT_INT: case VT_UINT: case VT_R4: case VT_ERROR: return 4;
    case VT_I8: case VT_UI8: case VT_R8: case VT_CY: case VT_DATE: return 8;
    case VT_BSTR: case VT_DISPATCH: case VT_UNKNOWN: return 4;
    case VT_VARIANT: case VT_DECIMAL: return 16;
    case 37: case 38: return 4; // VT_INT_PTR, VT_UINT_PTR on 32-bit Windows
    default: return 0;
    }
}
// SafeArray descriptors live in the program's heap, with 16 hidden bytes before the visible header.
struct SafeArrayState {
    std::unordered_map<uint32_t, uint32_t> descriptors; // descriptor -> allocation base
    std::unordered_set<uint32_t> data;                  // data blocks from this bridge
};
static SafeArrayState arrays;

static uint32_t array_bound(uint32_t psa, unsigned dimension, uint32_t *elements, int32_t *lower)
{
    uint32_t at = psa + 16 + dimension * 8;
    *elements = M32(at);
    *lower = static_cast<int32_t>(M32(at + 4));
    return at;
}
static HRESULT array_total(uint32_t psa, uint64_t *cells, uint64_t *bytes)
{
    uint16_t dims = M16(psa);
    uint64_t total = 1;
    for (unsigned i = 0; i < dims; ++i) {
        uint32_t elements = M32(psa + 16 + i * 8);
        if (!elements) { total = 0; break; }
        if (total > UINT64_MAX / elements) return E_OUTOFMEMORY;
        total *= elements;
    }
    uint64_t cb = M32(psa + 4);
    if (cb && total > UINT64_MAX / cb) return E_OUTOFMEMORY;
    uint64_t size = total * cb;
    if (size > 0x7fffffffull) return E_OUTOFMEMORY;
    *cells = total;
    *bytes = size;
    return S_OK;
}
static bool record_addref(uint32_t record)
{
    if (!record) return true;
    uint32_t result = 0;
    return ole_guest_call_method(record, 1, nullptr, 0, &result);
}
static void record_release(uint32_t record)
{
    if (!record) return;
    uint32_t result = 0;
    ole_guest_call_method(record, 2, nullptr, 0, &result);
}
static HRESULT record_copy(uint32_t record, uint32_t from, uint32_t to)
{
    if (!record) return E_INVALIDARG;
    if (!record_addref(record)) return E_INVALIDARG;
    const uint32_t args[2] = {from, to};
    uint32_t result = 0;
    bool ok = ole_guest_call_method(record, 5, args, 2, &result);
    record_release(record);
    return ok ? static_cast<HRESULT>(result) : E_INVALIDARG;
}
static void record_clear(uint32_t record, uint32_t at)
{
    if (!record) return;
    const uint32_t args[1] = {at};
    uint32_t result = 0;
    ole_guest_call_method(record, 4, args, 1, &result);
}
static bool record_size(uint32_t record, uint32_t *size)
{
    if (!record || !size) return false;
    uint32_t slot = guest_alloc(4);
    if (!slot) return false;
    M32(slot) = 0;
    const uint32_t args[1] = {slot};
    uint32_t result = 0;
    bool ok = ole_guest_call_method(record, 8, args, 1, &result);
    *size = M32(slot);
    guest_free(slot);
    return ok;
}
static uint32_t array_descriptor_alloc(uint32_t dims)
{
    if (dims == 0 || dims > 0xffff) return 0;
    uint64_t bytes = HIDDEN_BYTES + 16 + 8 * static_cast<uint64_t>(dims);
    if (bytes > 0x7fffffffull) return 0;
    uint32_t base = guest_alloc(static_cast<uint32_t>(bytes));
    if (!base) return 0;
    zero_guest(base, static_cast<uint32_t>(bytes));
    uint32_t psa = base + static_cast<uint32_t>(HIDDEN_BYTES);
    arrays.descriptors[psa] = base;
    return psa;
}
static void array_descriptor_free(uint32_t psa)
{
    auto found = arrays.descriptors.find(psa);
    if (found == arrays.descriptors.end()) return;
    uint16_t flags = M16(psa + 2);
    if (flags & FADF_RECORD) {
        uint32_t record = M32(psa - 4);
        if (record) record_release(record);
    }
    guest_free(found->second);
    arrays.descriptors.erase(found);
}
static HRESULT array_alloc_data(uint32_t psa)
{
    uint64_t cells = 0, bytes = 0;
    HRESULT hr = array_total(psa, &cells, &bytes);
    if (FAILED(hr)) return hr;
    uint32_t old = M32(psa + 12);
    if (old && arrays.data.erase(old)) guest_free(old);
    uint32_t size = static_cast<uint32_t>(bytes ? bytes : 1);
    uint32_t data = guest_alloc(size);
    if (!data) return E_OUTOFMEMORY;
    zero_guest(data, size);
    arrays.data.insert(data);
    M32(psa + 12) = data;
    return S_OK;
}

static void array_element_clear(uint32_t at, uint16_t flags, uint32_t cb, uint32_t record)
{
    if (flags & FADF_VARIANT) {
        if (cb >= 16) ole_variant_clear(at);
    } else if (flags & FADF_BSTR) {
        uint32_t bstr = M32(at);
        if (bstr) { ole_bstr_free(bstr); M32(at) = 0; }
    } else if (flags & (FADF_UNKNOWN | FADF_DISPATCH)) {
        uint32_t object = M32(at);
        if (object) { ole_guest_release(object); M32(at) = 0; }
    } else if (flags & FADF_RECORD) {
        record_clear(record, at);
    }
}
static void array_clear_elements(uint32_t psa, uint16_t flags, uint64_t cells, uint32_t record)
{
    uint32_t cb = M32(psa + 4), data = M32(psa + 12);
    if (!data || !cb) return;
    for (uint64_t i = 0; i < cells; ++i) {
        uint64_t offset = i * cb;
        if (offset > 0xffffffffu) break;
        array_element_clear(data + static_cast<uint32_t>(offset), flags, cb, record);
    }
}
static HRESULT array_element_copy(uint32_t to, uint32_t from, uint16_t flags, uint32_t cb, uint32_t record)
{
    if (flags & FADF_VARIANT) {
        if (cb < 16) return E_INVALIDARG;
        return ole_variant_copy(to, from);
    }
    if (flags & FADF_BSTR) {
        uint32_t source = M32(from), copy = 0;
        if (source) {
            copy = ole_bstr_clone(source);
            if (!copy) return E_OUTOFMEMORY;
        }
        uint32_t old = M32(to);
        if (old) ole_bstr_free(old);
        M32(to) = copy;
        return S_OK;
    }
    if (flags & (FADF_UNKNOWN | FADF_DISPATCH)) {
        uint32_t object = M32(from);
        if (object && !ole_guest_addref(object)) return E_INVALIDARG;
        uint32_t old = M32(to);
        if (old) ole_guest_release(old);
        M32(to) = object;
        return S_OK;
    }
    if (flags & FADF_RECORD) return record_copy(record, from, to);
    if (cb) std::memcpy(&M8(to), &M8(from), cb);
    return S_OK;
}
static HRESULT array_cell_address(uint32_t psa, uint32_t indices, uint32_t *out)
{
    if (!psa || !indices) return E_INVALIDARG;
    uint16_t dims = M16(psa);
    if (!dims) return E_INVALIDARG;
    uint64_t cell = 0;
    for (unsigned i = 0; i < dims; ++i) {
        unsigned index_position = dims - 1 - i;
        int32_t index = static_cast<int32_t>(M32(indices + index_position * 4));
        uint32_t elements = M32(psa + 16 + i * 8);
        int32_t lower = static_cast<int32_t>(M32(psa + 16 + i * 8 + 4));
        if (!elements) return DISP_E_BADINDEX;
        int64_t offset = static_cast<int64_t>(index) - static_cast<int64_t>(lower);
        if (offset < 0 || static_cast<uint64_t>(offset) >= elements) return DISP_E_BADINDEX;
        if (cell > UINT64_MAX / elements) return DISP_E_BADINDEX;
        cell = cell * elements + static_cast<uint64_t>(offset);
    }
    uint32_t cb = M32(psa + 4), data = M32(psa + 12);
    uint64_t offset = cell * cb;
    if (offset > 0xffffffffu) return DISP_E_BADINDEX;
    *out = data ? data + static_cast<uint32_t>(offset) : 0;
    return S_OK;
}
static HRESULT array_lock(uint32_t psa)
{
    if (!psa) return E_INVALIDARG;
    uint32_t locks = M32(psa + 8);
    if (locks >= 0xffff) return E_UNEXPECTED;
    M32(psa + 8) = locks + 1;
    return S_OK;
}
static HRESULT array_unlock(uint32_t psa)
{
    if (!psa) return E_INVALIDARG;
    uint32_t locks = M32(psa + 8);
    if (!locks) return E_UNEXPECTED;
    M32(psa + 8) = locks - 1;
    return S_OK;
}
static HRESULT safe_array_destroy_data(uint32_t psa)
{
    if (!psa) return E_INVALIDARG;
    if (M32(psa + 8)) return DISP_E_ARRAYISLOCKED;
    uint16_t flags = M16(psa + 2);
    uint32_t data = M32(psa + 12);
    if (!data) return S_OK;
    uint64_t cells = 0, bytes = 0;
    HRESULT hr = array_total(psa, &cells, &bytes);
    if (FAILED(hr)) return hr;
    uint32_t record = (flags & FADF_RECORD) ? M32(psa - 4) : 0;
    array_clear_elements(psa, flags, cells, record);
    if (flags & (FADF_STATIC | FADF_AUTO | FADF_EMBEDDED)) {
        if (bytes) zero_guest(data, static_cast<uint32_t>(bytes));
        return S_OK;
    }
    if (arrays.data.erase(data)) guest_free(data);
    M32(psa + 12) = 0;
    return S_OK;
}
static HRESULT safe_array_destroy_descriptor(uint32_t psa)
{
    if (!psa) return E_INVALIDARG;
    if (M32(psa + 8)) return DISP_E_ARRAYISLOCKED;
    uint16_t flags = M16(psa + 2);
    if (!(flags & (FADF_STATIC | FADF_AUTO | FADF_EMBEDDED))) array_descriptor_free(psa);
    return S_OK;
}
static HRESULT safe_array_destroy(uint32_t psa)
{
    if (!psa) return E_INVALIDARG;
    if (M32(psa + 8)) return DISP_E_ARRAYISLOCKED;
    HRESULT hr = safe_array_destroy_data(psa);
    if (FAILED(hr)) return hr;
    return safe_array_destroy_descriptor(psa);
}
static HRESULT safe_array_copy(uint32_t psa, uint32_t *out)
{
    if (out) *out = 0;
    if (!psa) return S_OK;
    uint16_t dims = M16(psa), flags = M16(psa + 2);
    uint32_t cb = M32(psa + 4);
    if (!dims || !cb) return E_INVALIDARG;
    uint32_t copy = array_descriptor_alloc(dims);
    if (!copy) return E_OUTOFMEMORY;
    M16(copy) = dims;
    M16(copy + 2) = static_cast<uint16_t>(flags & ~(FADF_AUTO | FADF_STATIC | FADF_EMBEDDED | FADF_FIXEDSIZE));
    M32(copy + 4) = cb;
    if (flags & FADF_HAVEVARTYPE) M32(copy - 4) = M32(psa - 4);
    if (flags & FADF_HAVEIID) std::memcpy(&M8(copy - 16), &M8(psa - 16), 16);
    uint32_t record = 0;
    if (flags & FADF_RECORD) {
        record = M32(psa - 4);
        if (record && !record_addref(record)) { array_descriptor_free(copy); return E_INVALIDARG; }
        M32(copy - 4) = record;
    }
    std::memcpy(&M8(copy + 16), &M8(psa + 16), static_cast<size_t>(dims) * 8);
    HRESULT hr = array_alloc_data(copy);
    if (FAILED(hr)) { array_descriptor_free(copy); return hr; }
    uint64_t cells = 0, bytes = 0;
    array_total(psa, &cells, &bytes);
    uint32_t source_data = M32(psa + 12), target_data = M32(copy + 12);
    if (cells && (!source_data || !target_data)) {
        safe_array_destroy(copy);
        return E_INVALIDARG;
    }
    for (uint64_t i = 0; i < cells; ++i) {
        uint64_t offset = i * cb;
        hr = array_element_copy(target_data + static_cast<uint32_t>(offset), source_data + static_cast<uint32_t>(offset), flags, cb, record);
        if (FAILED(hr)) { safe_array_destroy(copy); return hr; }
    }
    if (out) *out = copy;
    else safe_array_destroy(copy);
    return S_OK;
}
static HRESULT safe_array_copy_internal(uint32_t source, uint32_t target)
{
    if (!source || !target) return E_INVALIDARG;
    if (source == target) return S_OK;
    uint16_t dims = M16(source);
    if (dims != M16(target) || M32(source + 4) != M32(target + 4)) return E_INVALIDARG;
    for (unsigned i = 0; i < dims; ++i) {
        if (M32(source + 16 + i * 8) != M32(target + 16 + i * 8)) return E_INVALIDARG;
    }
    uint64_t cells = 0, bytes = 0;
    HRESULT hr = array_total(source, &cells, &bytes);
    if (FAILED(hr)) return hr;
    if (!cells || !bytes) return S_OK;
    uint32_t source_data = M32(source + 12), target_data = M32(target + 12);
    if (!source_data) return S_OK;
    if (!target_data) return E_INVALIDARG;
    uint16_t old_flags = M16(target + 2), source_flags = M16(source + 2);
    if ((source_flags & FADF_RECORD) != (old_flags & FADF_RECORD)) return E_INVALIDARG;
    uint32_t source_record = (source_flags & FADF_RECORD) ? M32(source - 4) : 0;
    uint32_t old_record = (old_flags & FADF_RECORD) ? M32(target - 4) : 0;
    if (!(source_flags & FADF_RECORD)) array_clear_elements(target, old_flags, cells, old_record);
    uint16_t keep = old_flags & (FADF_AUTO | FADF_STATIC | FADF_EMBEDDED | FADF_FIXEDSIZE);
    uint16_t fresh = static_cast<uint16_t>((source_flags & ~(FADF_AUTO | FADF_STATIC | FADF_EMBEDDED | FADF_FIXEDSIZE)) | keep);
    M16(target + 2) = fresh;
    if (source_flags & FADF_HAVEVARTYPE) M32(target - 4) = M32(source - 4);
    if (source_flags & FADF_HAVEIID) std::memcpy(&M8(target - 16), &M8(source - 16), 16);
    uint32_t cb = M32(source + 4);
    for (uint64_t i = 0; i < cells; ++i) {
        uint64_t offset = i * cb;
        hr = array_element_copy(target_data + static_cast<uint32_t>(offset), source_data + static_cast<uint32_t>(offset), source_flags, cb, source_record);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

} // namespace

HRESULT ole_safe_array_destroy(uint32_t psa) { return safe_array_destroy(psa); }
HRESULT ole_safe_array_copy(uint32_t psa, uint32_t *out) { return safe_array_copy(psa, out); }

static std::unordered_set<uint32_t> task_blocks;

uint32_t guest_task_alloc(uint32_t size)
{
    uint32_t block = guest_alloc(size);
    if (block) task_blocks.insert(block);
    return block;
}

static void bridge_CoTaskMemAlloc(Cpu *c)
{
    finish(c, guest_task_alloc(argument(c, 0)), 1);
}
static void bridge_CoTaskMemRealloc(Cpu *c)
{
    uint32_t old = argument(c, 0), size = argument(c, 1);
    if (!old) {
        uint32_t block = guest_alloc(size);
        if (block) task_blocks.insert(block);
        return finish(c, block, 2);
    }
    if (!task_blocks.count(old)) return finish(c, 0, 2);
    if (!size) {
        task_blocks.erase(old);
        guest_free(old);
        return finish(c, 0, 2);
    }
    uint32_t before = guest_size(old), block = guest_alloc(size);
    if (!block) return finish(c, 0, 2);
    std::memcpy(&M8(block), &M8(old), size < before ? size : before);
    task_blocks.erase(old);
    guest_free(old);
    task_blocks.insert(block);
    finish(c, block, 2);
}
void guest_task_free(uint32_t block)
{
    if (block && task_blocks.erase(block)) guest_free(block);
}
static void bridge_CoTaskMemFree(Cpu *c)
{
    guest_task_free(argument(c, 0));
    finish(c, 0, 1);
}

static void bridge_SysAllocStringLen(Cpu *c)
{
    finish(c, ole_bstr_alloc(argument(c, 0), argument(c, 1)), 2);
}
static void bridge_SysAllocString(Cpu *c)
{
    uint32_t text = argument(c, 0);
    if (!text) return finish(c, 0, 1);
    uint32_t length = 0;
    while (M16(text + length * 2)) ++length;
    finish(c, ole_bstr_alloc(text, length), 1);
}
static void bridge_SysFreeString(Cpu *c)
{
    ole_bstr_free(argument(c, 0));
    finish(c, 0, 1);
}
static void bridge_SysStringLen(Cpu *c)
{
    finish(c, ole_bstr_len(argument(c, 0)), 1);
}

static void bridge_CoInitializeSecurity(Cpu *c) { finish(c, 0, 9); }
static void bridge_CoSetProxyBlanket(Cpu *c) { finish(c, 0, 8); }
static void bridge_OleInitialize(Cpu *c)
{
    finish(c, static_cast<uint32_t>(OleInitialize(nullptr)), 1);
}
static void bridge_OleUninitialize(Cpu *c)
{
    OleUninitialize();
    finish(c, 0, 0);
}

extern "C" HRESULT rr95_com_create_instance(const GUID *clsid, IUnknown *outer, DWORD context,
                                            const GUID *iid, void **out, const char **type);
HRESULT ddraw_create_instance(const GUID &clsid, IUnknown *outer, const GUID &iid, void **out);

static void bridge_CoCreateInstance(Cpu *c)
{
    uint32_t clsid_at = argument(c, 0), outer_at = argument(c, 1), context = argument(c, 2);
    uint32_t iid_at = argument(c, 3), out_at = argument(c, 4);
    if (!out_at) return finish(c, static_cast<uint32_t>(E_POINTER), 5);
    M32(out_at) = 0;
    if (!clsid_at || !iid_at) return finish(c, static_cast<uint32_t>(E_POINTER), 5);
    GUID clsid = *pointer<GUID>(clsid_at), iid = *pointer<GUID>(iid_at);
    IUnknown *outer = outer_at ? com_any_object(outer_at) : nullptr;
    void *object = nullptr;
    const char *type = nullptr;
    HRESULT hr = rr95_com_create_instance(&clsid, outer, context, &iid, &object, &type);
    if (hr == REGDB_E_CLASSNOTREG) hr = ddraw_create_instance(clsid, outer, iid, &object);
    if (SUCCEEDED(hr) && object) {
        const char *requested = com_iid_type(iid);
        if (requested && !com_iid_is_iunknown(iid)) type = requested;
        M32(out_at) = com_number(static_cast<IUnknown *>(object), type ? type : "IUnknown");
    }
    finish(c, static_cast<uint32_t>(hr), 5);
}

static void bridge_VariantInit(Cpu *c)
{
    if (argument(c, 0)) zero_guest(argument(c, 0), 16);
    finish(c, 0, 1);
}
static void bridge_VariantClear(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_variant_clear(argument(c, 0))), 1);
}
static void bridge_VariantCopy(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_variant_copy(argument(c, 0), argument(c, 1))), 2);
}
static void bridge_VariantCopyInd(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_variant_copy_ind(argument(c, 0), argument(c, 1))), 2);
}
static void bridge_VariantChangeType(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_variant_change_type(argument(c, 0), argument(c, 1), 0,
                                                           static_cast<uint16_t>(argument(c, 2)), static_cast<uint16_t>(argument(c, 3)))), 4);
}
static void bridge_VariantChangeTypeEx(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_variant_change_type(argument(c, 0), argument(c, 1), argument(c, 2),
                                                           static_cast<uint16_t>(argument(c, 3)), static_cast<uint16_t>(argument(c, 4)))), 5);
}
static void bridge_VarI8FromStr(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ole_vari8_from_str(argument(c, 0), argument(c, 3))), 4);
}
static void bridge_CreateErrorInfo(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 0;
    finish(c, 0x80004001u, 1);
}
static void bridge_SetErrorInfo(Cpu *c) { finish(c, 0, 2); }
static void bridge_GetErrorInfo(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, 1, 2); // S_FALSE: no error info
}

static uint32_t create_common(uint16_t vt, uint32_t dims, uint32_t bounds_at, uint32_t extra_at, bool fixed, bool ex)
{
    if (!bounds_at || dims == 0 || dims > 0xffff) return 0;
    if (vt & (VT_ARRAY | VT_BYREF | VT_VECTOR | VT_RESERVED)) return 0;
    if (vt == VT_EMPTY || vt == VT_NULL) return 0;
    uint32_t size = 0, record = 0;
    if (vt == VT_RECORD) {
        if (!ex || !extra_at || !record_size(extra_at, &size) || size > 0x7fffffffu) return 0;
        record = extra_at;
    } else {
        size = sa_element_size(vt);
        if (!size) return 0;
    }
    uint32_t psa = array_descriptor_alloc(dims);
    if (!psa) return 0;
    M16(psa) = static_cast<uint16_t>(dims);
    uint16_t flags = 0;
    if (vt == VT_RECORD) {
        flags = FADF_RECORD;
        M32(psa - 4) = record;
        if (!record_addref(record)) { M32(psa - 4) = 0; array_descriptor_free(psa); return 0; }
    } else if (vt == VT_DISPATCH) {
        flags = FADF_HAVEIID;
        std::memcpy(&M8(psa - 16), &GUEST_IID_IDispatch, 16);
    } else if (vt == VT_UNKNOWN) {
        flags = FADF_HAVEIID;
        std::memcpy(&M8(psa - 16), &GUEST_IID_IUnknown, 16);
    } else {
        flags = FADF_HAVEVARTYPE;
        M32(psa - 4) = vt;
    }
    if (vt == VT_BSTR) flags |= FADF_BSTR;
    if (vt == VT_UNKNOWN) flags |= FADF_UNKNOWN;
    if (vt == VT_DISPATCH) flags |= FADF_DISPATCH;
    if (vt == VT_VARIANT) flags |= FADF_VARIANT;
    if (fixed) flags |= FADF_FIXEDSIZE;
    M16(psa + 2) = flags;
    M32(psa + 4) = size;
    if (ex && extra_at && (vt == VT_DISPATCH || vt == VT_UNKNOWN)) {
        std::memcpy(&M8(psa - 16), &M8(extra_at), 16);
    }
    for (uint32_t i = 0; i < dims; ++i) {
        uint32_t at = psa + 16 + i * 8;
        uint32_t source = bounds_at + (dims - 1 - i) * 8;
        M32(at) = M32(source);
        M32(at + 4) = M32(source + 4);
    }
    if (FAILED(array_alloc_data(psa))) {
        array_descriptor_free(psa);
        return 0;
    }
    return psa;
}
static void bridge_SafeArrayCreate(Cpu *c)
{
    uint32_t result = create_common(static_cast<uint16_t>(argument(c, 0)), argument(c, 1), argument(c, 2), 0, false, false);
    finish(c, result, 3);
}
static void bridge_SafeArrayCreateEx(Cpu *c)
{
    uint32_t result = create_common(static_cast<uint16_t>(argument(c, 0)), argument(c, 1), argument(c, 2), argument(c, 3), false, true);
    finish(c, result, 4);
}
static void bridge_SafeArrayCreateVector(Cpu *c)
{
    uint32_t bound = guest_alloc(8);
    if (bound) { M32(bound) = argument(c, 2); M32(bound + 4) = argument(c, 1); }
    uint32_t result = bound ? create_common(static_cast<uint16_t>(argument(c, 0)), 1, bound, 0, true, false) : 0;
    if (bound) guest_free(bound);
    finish(c, result, 3);
}
static void bridge_SafeArrayCreateVectorEx(Cpu *c)
{
    uint32_t bound = guest_alloc(8);
    if (bound) { M32(bound) = argument(c, 2); M32(bound + 4) = argument(c, 1); }
    uint32_t result = bound ? create_common(static_cast<uint16_t>(argument(c, 0)), 1, bound, argument(c, 3), true, true) : 0;
    if (bound) guest_free(bound);
    finish(c, result, 4);
}
static void bridge_SafeArrayDestroy(Cpu *c) { finish(c, static_cast<uint32_t>(safe_array_destroy(argument(c, 0))), 1); }
static void bridge_SafeArrayDestroyData(Cpu *c) { finish(c, static_cast<uint32_t>(safe_array_destroy_data(argument(c, 0))), 1); }
static void bridge_SafeArrayDestroyDescriptor(Cpu *c) { finish(c, static_cast<uint32_t>(safe_array_destroy_descriptor(argument(c, 0))), 1); }
static void bridge_SafeArrayGetDim(Cpu *c)
{
    uint32_t psa = argument(c, 0);
    finish(c, psa ? M16(psa) : 0, 1);
}
static void bridge_SafeArrayGetElemsize(Cpu *c)
{
    uint32_t psa = argument(c, 0);
    finish(c, psa ? M32(psa + 4) : 0, 1);
}
static void bridge_SafeArrayGetLBound(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 2);
    if (!psa || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    uint32_t dim = argument(c, 1);
    if (!dim || dim > M16(psa)) return finish(c, static_cast<uint32_t>(DISP_E_BADINDEX), 3);
    M32(out) = M32(psa + 16 + (M16(psa) - dim) * 8 + 4);
    finish(c, 0, 3);
}
static void bridge_SafeArrayGetUBound(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 2);
    if (!psa || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    uint32_t dim = argument(c, 1);
    if (!dim || dim > M16(psa)) return finish(c, static_cast<uint32_t>(DISP_E_BADINDEX), 3);
    uint32_t at = psa + 16 + (M16(psa) - dim) * 8;
    int64_t lower = static_cast<int32_t>(M32(at + 4)), elements = M32(at);
    int64_t upper = lower + elements - 1;
    if (upper < INT32_MIN || upper > INT32_MAX) return finish(c, static_cast<uint32_t>(DISP_E_OVERFLOW), 3);
    M32(out) = static_cast<uint32_t>(static_cast<int32_t>(upper));
    finish(c, 0, 3);
}
static void bridge_SafeArrayGetVartype(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!psa || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint16_t flags = M16(psa + 2), vt;
    if (flags & FADF_RECORD) vt = VT_RECORD;
    else if ((flags & (FADF_HAVEIID | FADF_DISPATCH)) == (FADF_HAVEIID | FADF_DISPATCH)) vt = VT_DISPATCH;
    else if (flags & FADF_HAVEIID) vt = VT_UNKNOWN;
    else if (flags & FADF_HAVEVARTYPE) vt = static_cast<uint16_t>(M32(psa - 4));
    else return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    M16(out) = vt;
    finish(c, 0, 2);
}
static void bridge_SafeArrayLock(Cpu *c) { finish(c, static_cast<uint32_t>(array_lock(argument(c, 0))), 1); }
static void bridge_SafeArrayUnlock(Cpu *c) { finish(c, static_cast<uint32_t>(array_unlock(argument(c, 0))), 1); }
static void bridge_SafeArrayAccessData(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!psa || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    HRESULT hr = array_lock(psa);
    M32(out) = SUCCEEDED(hr) ? M32(psa + 12) : 0;
    finish(c, static_cast<uint32_t>(hr), 2);
}
static void bridge_SafeArrayUnaccessData(Cpu *c) { finish(c, static_cast<uint32_t>(array_unlock(argument(c, 0))), 1); }
static void bridge_SafeArrayPtrOfIndex(Cpu *c)
{
    uint32_t psa = argument(c, 0), indices = argument(c, 1), out = argument(c, 2);
    if (!psa || !indices || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    uint32_t cell = 0;
    HRESULT hr = array_cell_address(psa, indices, &cell);
    M32(out) = SUCCEEDED(hr) ? cell : 0;
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_SafeArrayGetElement(Cpu *c)
{
    uint32_t psa = argument(c, 0), indices = argument(c, 1), pv = argument(c, 2);
    if (!psa || !indices || !pv) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    HRESULT hr = array_lock(psa);
    if (FAILED(hr)) return finish(c, static_cast<uint32_t>(hr), 3);
    uint32_t cell = 0;
    hr = array_cell_address(psa, indices, &cell);
    if (SUCCEEDED(hr)) {
        uint16_t flags = M16(psa + 2);
        uint32_t cb = M32(psa + 4);
        if (flags & FADF_VARIANT) {
            zero_guest(pv, 16);
            hr = ole_variant_copy(pv, cell);
        } else if (flags & FADF_BSTR) {
            uint32_t source = M32(cell), copy = 0;
            if (source) {
                copy = ole_bstr_clone(source);
                if (!copy) hr = E_OUTOFMEMORY;
            }
            M32(pv) = copy;
        } else if (flags & (FADF_UNKNOWN | FADF_DISPATCH)) {
            uint32_t object = M32(cell);
            if (object && !ole_guest_addref(object)) hr = E_INVALIDARG;
            else M32(pv) = object;
        } else if (flags & FADF_RECORD) {
            hr = record_copy(M32(psa - 4), cell, pv);
        } else if (cb) {
            std::memcpy(&M8(pv), &M8(cell), cb);
        }
    }
    array_unlock(psa);
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_SafeArrayPutElement(Cpu *c)
{
    uint32_t psa = argument(c, 0), indices = argument(c, 1), pv = argument(c, 2);
    if (!psa || !indices) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    uint16_t flags = M16(psa + 2);
    if (!pv && !(flags & (FADF_BSTR | FADF_UNKNOWN | FADF_DISPATCH))) {
        return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    }
    HRESULT hr = array_lock(psa);
    if (FAILED(hr)) return finish(c, static_cast<uint32_t>(hr), 3);
    uint32_t cell = 0;
    hr = array_cell_address(psa, indices, &cell);
    if (SUCCEEDED(hr)) {
        uint32_t cb = M32(psa + 4);
        if (flags & FADF_VARIANT) {
            hr = ole_variant_copy(cell, pv);
        } else if (flags & FADF_BSTR) {
            uint32_t copy = 0;
            if (pv) {
                copy = ole_bstr_clone(pv);
                if (!copy) hr = E_OUTOFMEMORY;
            }
            if (SUCCEEDED(hr)) {
                uint32_t old = M32(cell);
                if (old) ole_bstr_free(old);
                M32(cell) = copy;
            }
        } else if (flags & (FADF_UNKNOWN | FADF_DISPATCH)) {
            if (pv && !ole_guest_addref(pv)) hr = E_INVALIDARG;
            else {
                uint32_t old = M32(cell);
                if (old) ole_guest_release(old);
                M32(cell) = pv;
            }
        } else if (flags & FADF_RECORD) {
            hr = record_copy(M32(psa - 4), pv, cell);
        } else if (cb) {
            std::memcpy(&M8(cell), &M8(pv), cb);
        }
    }
    array_unlock(psa);
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_SafeArrayCopy(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    M32(out) = 0;
    uint32_t copy = 0;
    HRESULT hr = safe_array_copy(psa, &copy);
    if (SUCCEEDED(hr)) M32(out) = copy;
    finish(c, static_cast<uint32_t>(hr), 2);
}
static void bridge_SafeArrayCopyData(Cpu *c)
{
    finish(c, static_cast<uint32_t>(safe_array_copy_internal(argument(c, 0), argument(c, 1))), 2);
}
static void bridge_SafeArrayRedim(Cpu *c)
{
    uint32_t psa = argument(c, 0), bound = argument(c, 1);
    if (!psa || !bound) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint16_t flags = M16(psa + 2);
    uint16_t dims = M16(psa);
    if (!dims) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    if ((flags & FADF_FIXEDSIZE) || M32(psa + 8)) return finish(c, static_cast<uint32_t>(DISP_E_ARRAYISLOCKED), 2);
    uint32_t right = psa + 16 + (dims - 1) * 8;
    uint32_t old_elements = M32(right);
    int32_t old_lower = static_cast<int32_t>(M32(right + 4));
    uint32_t new_elements = M32(bound);
    int32_t new_lower = static_cast<int32_t>(M32(bound + 4));
    if (new_elements == old_elements && new_lower == old_lower) return finish(c, 0, 2);
    uint32_t cb = M32(psa + 4);
    uint64_t slow = 1;
    for (unsigned i = 0; i + 1 < dims; ++i) {
        uint32_t elements = M32(psa + 16 + i * 8);
        if (!elements) { slow = 0; break; }
        if (slow > UINT64_MAX / elements) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
        slow *= elements;
    }
    if (slow > UINT64_MAX / (new_elements ? new_elements : 1)) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    uint64_t new_cells = slow * new_elements;
    if (cb && new_cells > UINT64_MAX / cb) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    uint64_t new_bytes = new_cells * cb;
    if (new_bytes > 0x7fffffffull) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    uint32_t alloc_size = static_cast<uint32_t>(new_bytes ? new_bytes : 1);
    uint32_t data = guest_alloc(alloc_size);
    if (!data) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    zero_guest(data, alloc_size);
    uint32_t old_data = M32(psa + 12);
    uint32_t record = (flags & FADF_RECORD) ? M32(psa - 4) : 0;
    if (old_data && old_elements && new_elements < old_elements) {
        for (uint64_t row = 0; row < slow; ++row) {
            for (uint32_t i = new_elements; i < old_elements; ++i) {
                uint64_t offset = (row * old_elements + i) * cb;
                if (offset > 0xffffffffu) break;
                array_element_clear(old_data + static_cast<uint32_t>(offset), flags, cb, record);
            }
        }
    }
    uint32_t copy_elements = new_elements < old_elements ? new_elements : old_elements;
    if (old_data && copy_elements && cb) {
        for (uint64_t row = 0; row < slow; ++row) {
            uint64_t from = row * old_elements * cb, to = row * new_elements * cb;
            if (from > 0xffffffffu || to > 0xffffffffu) break;
            std::memcpy(&M8(data + static_cast<uint32_t>(to)), &M8(old_data + static_cast<uint32_t>(from)), copy_elements * cb);
        }
    }
    if (old_data && arrays.data.erase(old_data)) guest_free(old_data);
    arrays.data.insert(data);
    M32(psa + 12) = data;
    M32(right) = new_elements;
    M32(right + 4) = static_cast<uint32_t>(new_lower);
    finish(c, 0, 2);
}
static void bridge_SafeArrayAllocDescriptor(Cpu *c)
{
    uint32_t dims = argument(c, 0), out = argument(c, 1);
    if (!out) return finish(c, static_cast<uint32_t>(E_POINTER), 2);
    M32(out) = 0;
    if (dims == 0 || dims > 0xffff) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint32_t psa = array_descriptor_alloc(dims);
    if (!psa) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    M16(psa) = static_cast<uint16_t>(dims);
    M32(out) = psa;
    finish(c, 0, 2);
}
static void bridge_SafeArrayAllocDescriptorEx(Cpu *c)
{
    uint16_t vt = static_cast<uint16_t>(argument(c, 0));
    uint32_t dims = argument(c, 1), out = argument(c, 2);
    if (!out) return finish(c, static_cast<uint32_t>(E_POINTER), 3);
    M32(out) = 0;
    if (dims == 0 || dims > 0xffff) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    uint32_t psa = array_descriptor_alloc(dims);
    if (!psa) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 3);
    M16(psa) = static_cast<uint16_t>(dims);
    if (vt == VT_DISPATCH) {
        M16(psa + 2) = FADF_HAVEIID;
        M32(psa + 4) = 4;
        std::memcpy(&M8(psa - 16), &GUEST_IID_IDispatch, 16);
    } else if (vt == VT_UNKNOWN) {
        M16(psa + 2) = FADF_HAVEIID;
        M32(psa + 4) = 4;
        std::memcpy(&M8(psa - 16), &GUEST_IID_IUnknown, 16);
    } else if (vt == VT_RECORD) {
        M16(psa + 2) = FADF_RECORD;
    } else {
        M16(psa + 2) = FADF_HAVEVARTYPE;
        M32(psa - 4) = vt;
        M32(psa + 4) = sa_element_size(vt);
    }
    M32(out) = psa;
    finish(c, 0, 3);
}
static void bridge_SafeArrayAllocData(Cpu *c)
{
    finish(c, static_cast<uint32_t>(array_alloc_data(argument(c, 0))), 1);
}
static void bridge_SafeArrayGetIID(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!psa || !out || !(M16(psa + 2) & FADF_HAVEIID)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    std::memcpy(&M8(out), &M8(psa - 16), 16);
    finish(c, 0, 2);
}
static void bridge_SafeArraySetIID(Cpu *c)
{
    uint32_t psa = argument(c, 0), guid = argument(c, 1);
    if (!psa || !guid || !(M16(psa + 2) & FADF_HAVEIID)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    std::memcpy(&M8(psa - 16), &M8(guid), 16);
    finish(c, 0, 2);
}
static void bridge_SafeArrayGetRecordInfo(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!psa || !out || !(M16(psa + 2) & FADF_RECORD)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint32_t record = M32(psa - 4);
    if (record && !record_addref(record)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    M32(out) = record;
    finish(c, 0, 2);
}
static void bridge_SafeArraySetRecordInfo(Cpu *c)
{
    uint32_t psa = argument(c, 0), record = argument(c, 1);
    if (!psa || !(M16(psa + 2) & FADF_RECORD)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint32_t old = M32(psa - 4);
    if (record == old) return finish(c, 0, 2);
    if (old) record_release(old);
    M32(psa - 4) = 0;
    if (record) {
        if (!record_addref(record)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
        M32(psa - 4) = record;
    }
    finish(c, 0, 2);
}

HRESULT ole_safe_array_vector_ui1(uint32_t psa, const uint8_t **bytes, uint32_t *count)
{
    if (bytes) *bytes = nullptr;
    if (count) *count = 0;
    if (!psa) return E_INVALIDARG;
    uint16_t flags = M16(psa + 2);
    if (!(flags & FADF_HAVEVARTYPE) || (flags & (FADF_RECORD | FADF_HAVEIID | FADF_VARIANT | FADF_BSTR | FADF_UNKNOWN | FADF_DISPATCH)))
        return DISP_E_TYPEMISMATCH;
    if (M16(psa) != 1 || M32(psa - 4) != VT_UI1 || M32(psa + 4) != 1) return DISP_E_TYPEMISMATCH;
    uint32_t elements = M32(psa + 16), data = M32(psa + 12);
    if (elements && (!data || !ole_guest_readable(data, elements))) return E_INVALIDARG;
    if (bytes) *bytes = elements ? &M8(data) : nullptr;
    if (count) *count = elements;
    return S_OK;
}
uint32_t ole_safe_array_from_guest_bytes_ui1(uint32_t guest_bytes, uint32_t count)
{
    if (count && !ole_guest_readable(guest_bytes, count)) return 0;
    if (count > 0x7fffffffu) return 0;
    uint32_t psa = array_descriptor_alloc(1);
    if (!psa) return 0;
    M16(psa) = 1;
    M16(psa + 2) = FADF_HAVEVARTYPE | FADF_FIXEDSIZE;
    M32(psa - 4) = VT_UI1;
    M32(psa + 4) = 1;
    M32(psa + 16) = count;
    M32(psa + 20) = 0;
    if (FAILED(array_alloc_data(psa))) { array_descriptor_free(psa); return 0; }
    if (count) std::memcpy(&M8(M32(psa + 12)), &M8(guest_bytes), count);
    return psa;
}
static void bridge_BstrFromVector(Cpu *c)
{
    uint32_t psa = argument(c, 0), out = argument(c, 1);
    if (!out) return finish(c, static_cast<uint32_t>(E_POINTER), 2);
    M32(out) = 0;
    const uint8_t *bytes = nullptr;
    uint32_t count = 0;
    HRESULT hr = ole_safe_array_vector_ui1(psa, &bytes, &count);
    if (SUCCEEDED(hr)) {
        uint32_t bstr = ole_bstr_alloc_bytes(bytes, count);
        if (!bstr) hr = E_OUTOFMEMORY;
        else M32(out) = bstr;
    }
    finish(c, static_cast<uint32_t>(hr), 2);
}
static void bridge_VectorFromBstr(Cpu *c)
{
    uint32_t bstr = argument(c, 0), out = argument(c, 1);
    if (!out) return finish(c, static_cast<uint32_t>(E_POINTER), 2);
    M32(out) = 0;
    if (!bstr || bstr < 4 || !ole_guest_readable(bstr - 4, 4)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint32_t bytes = M32(bstr - 4);
    if (bytes && !ole_guest_readable(bstr, bytes)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    uint32_t psa = ole_safe_array_from_guest_bytes_ui1(bstr, bytes);
    if (!psa) return finish(c, static_cast<uint32_t>(E_OUTOFMEMORY), 2);
    M32(out) = psa;
    finish(c, 0, 2);
}

template <int Args, uint32_t Result = 0> static void stub(Cpu *c) { finish(c, Result, Args); }

BRIDGE_TABLE(guest_bridge_ole) {
    CALL(CoInitialize), CALL(CoInitializeEx), CALL(CoUninitialize), OWN(CoCreateInstance),
    OWN(OleInitialize), OWN(OleUninitialize),
    OWN(CoTaskMemAlloc), OWN(CoTaskMemRealloc), OWN(CoTaskMemFree),
    OWN(CoInitializeSecurity), OWN(CoSetProxyBlanket),
    OWN(SysAllocString), OWN(SysAllocStringLen), OWN(SysFreeString), OWN(SysStringLen),
    OWN(VariantInit), OWN(VariantClear), OWN(VariantCopy), OWN(VariantCopyInd),
    OWN(VariantChangeType), OWN(VariantChangeTypeEx), OWN(VarI8FromStr),
    OWN(CreateErrorInfo), OWN(SetErrorInfo), OWN(GetErrorInfo),
    OWN(SafeArrayCreate), OWN(SafeArrayCreateEx), OWN(SafeArrayCreateVector), OWN(SafeArrayCreateVectorEx),
    OWN(SafeArrayDestroy), OWN(SafeArrayDestroyData), OWN(SafeArrayDestroyDescriptor),
    OWN(SafeArrayGetDim), OWN(SafeArrayGetElemsize), OWN(SafeArrayGetLBound), OWN(SafeArrayGetUBound),
    OWN(SafeArrayGetVartype), OWN(SafeArrayLock), OWN(SafeArrayUnlock), OWN(SafeArrayAccessData),
    OWN(SafeArrayUnaccessData), OWN(SafeArrayGetElement), OWN(SafeArrayPutElement), OWN(SafeArrayPtrOfIndex),
    OWN(SafeArrayCopy), OWN(SafeArrayCopyData), OWN(SafeArrayRedim),
    OWN(SafeArrayAllocDescriptor), OWN(SafeArrayAllocDescriptorEx), OWN(SafeArrayAllocData),
    OWN(SafeArrayGetIID), OWN(SafeArraySetIID), OWN(SafeArrayGetRecordInfo), OWN(SafeArraySetRecordInfo),
    OWN(BstrFromVector), OWN(VectorFromBstr),
    {nullptr, nullptr},
};
