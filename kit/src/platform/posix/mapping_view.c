/* File mapping views must be copied into the converted program's own memory. The mapping
 * structure is private to kernel_files.c, so this repeats the part of its layout the bridge needs. */
#include "internal.h"

typedef struct RRMappingLayout {
    RRObject base;
    int fd;
    uint64_t size;
    bool writable;
} RRMappingLayout;

SIZE_T rr95_mapping_size(HANDLE handle)
{
    RRMappingLayout *mapping = (RRMappingLayout *)rr95_object_from(handle, RR_OBJECT_MAPPING);
    return mapping ? (SIZE_T)mapping->size : 0;
}

BOOL rr95_mapping_writable(HANDLE handle)
{
    RRMappingLayout *mapping = (RRMappingLayout *)rr95_object_from(handle, RR_OBJECT_MAPPING);
    return mapping && mapping->writable;
}
