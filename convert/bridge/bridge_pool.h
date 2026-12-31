// What reads and writes tell the thread pool and the completion ports, in bridge_pool.cpp.
#ifndef CONVERT_BRIDGE_POOL_H
#define CONVERT_BRIDGE_POOL_H

#include <cstdint>

void file_call_ended(uint32_t file, uint32_t error, uint32_t bytes, uint32_t overlapped); // one with an OVERLAPPED at this address, on a file or socket
void snapshot_goes(uint32_t handle); // bridge_symbols.cpp
void file_goes(uint32_t file); // its number may stand for something else later

#endif
