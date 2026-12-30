/* Image lists in a stream, whatever kind of stream it is. Both answer false when the stream could not give or take all. */
#ifndef KIT_IMAGE_LIST_H
#define KIT_IMAGE_LIST_H

#include <windows.h>
#include <commctrl.h>

#include <stdbool.h>
#include <stdint.h>

RR95_EXTERN_C_BEGIN
typedef bool (*KitStreamRead)(void *context, void *out, uint32_t size);
typedef bool (*KitStreamWrite)(void *context, const void *data, uint32_t size);
HIMAGELIST kit_image_list_read(KitStreamRead read, void *context);
bool kit_image_list_write(HIMAGELIST list, KitStreamWrite write, void *context);
RR95_EXTERN_C_END

#endif
