/* Direct3D 12 for the kit: what a caller outside the layer needs beside Microsoft's d3d12.h. */
#ifndef KIT_D3D12_HOST_H
#define KIT_D3D12_HOST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The parts of the kit's Direct3D 12 calls that a converted program reaches without Microsoft's headers. */
int32_t kit_d3d12_create_device(void *adapter, uint32_t feature_level, const void *iid, void **device);
int32_t kit_d3d12_get_debug_interface(const void *iid, void **debug);
int32_t kit_d3d12_serialize_root_signature(const void *desc, uint32_t version, void **blob, void **error);
int32_t kit_d3d12_serialize_versioned_root_signature(const void *desc, void **blob, void **error);
int32_t kit_d3d12_create_root_signature_deserializer(const void *data, size_t size, const void *iid, void **deserializer);

/* Where buffers that the program can map get their memory. A converted program can only reach its own 4 GB, so its bridge
 * gives memory from there. take returns null when there is none. Both are called with whole pages of 16 KB. */
void kit_d3d12_set_mapped_memory(void *(*take)(size_t size), void (*give)(void *memory, size_t size));

#ifdef __cplusplus
}
#endif
#endif
