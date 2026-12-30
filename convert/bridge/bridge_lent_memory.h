#ifndef CONVERT_BRIDGE_LENT_MEMORY_H
#define CONVERT_BRIDGE_LENT_MEMORY_H

#include "bridge.h"

void *lent_take(size_t size); // from the program's 4 GB, or nullptr
void lent_give(void *memory, size_t size);

#endif
