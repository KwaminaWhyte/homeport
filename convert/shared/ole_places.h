// What OLE's variants and texts need to know of the program's memory, so that one source serves programs of 32 and of 64 bits.
#ifndef CONVERT_OLE_PLACES_H
#define CONVERT_OLE_PLACES_H

#ifdef OLE_64
#include "bridge64.h"

#include <cstdlib>
#include <string>

typedef uint64_t Place;                       // an address of the program
#define HELD(at) M64(at)                      // an address that lies in its memory
const uint32_t VARIANT_BYTES = 24;            // a record's variant holds two addresses
const uint32_t BSTR_HEAD = 8;                 // before the text; the last four bytes are its length. As the kit's SysAllocString
static inline Place place_alloc(size_t bytes) { return reinterpret_cast<Place>(std::malloc(bytes)); }
static inline void place_free(Place at) { std::free(reinterpret_cast<void *>(at)); }
static inline bool ole_guest_readable(Place at, uint32_t) { return at >= 0x10000; } // a wrong one stops the program, as on Windows
static inline bool place_call(Place object, unsigned slot, const Place *args, int count, uint32_t *result)
{
    uint64_t all[9] = {object};
    std::copy_n(args, count, all + 1);
    const uint64_t function = M64(M64(object) + 8 * slot);
    if (!function) return false;
    const auto answer = static_cast<uint32_t>(guest_callback64(function, all, count + 1).whole);
    if (result) *result = answer;
    return true;
}
#else
#include "bridge.h"
#include "com_guest.h"

typedef uint32_t Place;
#define HELD(at) M32(at)
const uint32_t VARIANT_BYTES = 16;
const uint32_t BSTR_HEAD = 4;
static inline Place place_alloc(size_t bytes) { return guest_alloc(static_cast<uint32_t>(bytes)); }
static inline void place_free(Place at) { guest_free(at); }
static inline bool ole_guest_readable(Place at, uint32_t bytes) { return com_guest_readable(at, bytes); }
static inline bool place_call(Place object, unsigned slot, const Place *args, int count, uint32_t *result) { return com_guest_call(object, slot, args, count, result); }
#endif

// ole_extra.cpp
bool ole_guest_call_method(Place object, unsigned slot, const Place *args, int count, uint32_t *result);
HRESULT ole_dispatch_default_value(Place object, uint32_t lcid, Place result);

// ole_variant.cpp
Place ole_bstr_alloc(Place text, uint32_t length);
Place ole_bstr_alloc_bytes(const uint8_t *bytes, uint32_t count);
Place ole_bstr_clone(Place bstr);
void ole_bstr_free(Place bstr);
uint32_t ole_bstr_len(Place bstr);
bool ole_guest_addref(Place object);
bool ole_guest_release(Place object);
HRESULT ole_variant_clear(Place v);
HRESULT ole_variant_copy(Place dest, Place src);
HRESULT ole_variant_copy_ind(Place dest, Place src);
HRESULT ole_variant_change_type(Place dest, Place src, uint32_t lcid, uint16_t wflags, uint16_t vt);
HRESULT ole_vari8_from_str(Place bstr, Place out);

// ole_browser.cpp: false when it is another class
bool ole_browser_create(REFIID clsid, IUnknown *outer, REFIID iid, void **out, HRESULT *result);

// Safe arrays: bridge_ole.cpp for 32 bits, bridge64_ole.cpp for 64
HRESULT ole_safe_array_destroy(Place psa);
HRESULT ole_safe_array_copy(Place psa, Place *out);
HRESULT ole_safe_array_vector_ui1(Place psa, const uint8_t **bytes, uint32_t *count);
Place ole_safe_array_from_guest_bytes_ui1(Place bytes, uint32_t count);

#endif
