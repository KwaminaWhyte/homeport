#ifndef KIT_X_OBJECTS_H
#define KIT_X_OBJECTS_H

#include <stdint.h>

// Set for 32-bit programs, whose data has pointers of 32 bits in it: what they know a place in memory from kit_take_memory by.
#ifdef __cplusplus
extern "C"
#else
extern
#endif
uint32_t (*kit_x_file_address)(const void *place);
#ifdef __cplusplus
extern "C"
#else
extern
#endif
const void *(*kit_x_file_place)(uint32_t address); /* and back */

#endif
