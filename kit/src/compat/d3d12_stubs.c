/* Direct3D 12 when a program does not link the kit's layer. The real functions in kit/src/d3d12 win when kit_use_d3d12 is used. */
#include "../d3d12/kit_d3d12_host.h"

#include <stdio.h>

#define WEAK __attribute__((weak))

static int32_t missing(void **out)
{
    static int said;
    if (!said++) fprintf(stderr, "d3d12: this program was built without Direct3D 12 (kit_use_d3d12)\n");
    if (out) *out = NULL;
    return (int32_t)0x80004001; /* E_NOTIMPL */
}

WEAK int32_t kit_d3d12_create_device(void *adapter, uint32_t feature_level, const void *iid, void **device)
{ (void)adapter, (void)feature_level, (void)iid; return missing(device); }
WEAK int32_t kit_d3d12_get_debug_interface(const void *iid, void **debug) { (void)iid; return missing(debug); }
WEAK int32_t kit_d3d12_serialize_root_signature(const void *desc, uint32_t version, void **blob, void **error)
{ (void)desc, (void)version, (void)error; return missing(blob); }
WEAK int32_t kit_d3d12_serialize_versioned_root_signature(const void *desc, void **blob, void **error) { (void)desc, (void)error; return missing(blob); }
WEAK int32_t kit_d3d12_create_root_signature_deserializer(const void *data, size_t size, const void *iid, void **deserializer)
{ (void)data, (void)size, (void)iid; return missing(deserializer); }
WEAK void kit_d3d12_set_mapped_memory(void *(*take)(size_t size), void (*give)(void *memory, size_t size)) { (void)take, (void)give; }
