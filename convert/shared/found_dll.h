// A DLL that the converted program loads by a name nobody knew when it was converted: see found_dll.cpp.
#pragma once
#include <cstdint>
#include <string>

// The number of the converted DLL that this file is, as guest_files counts them, or -1. A DLL for `machine` that is none of them
// is written down for Homeport.
int guest_dll_in_file(const std::string &path, uint16_t machine);

// The program asked Direct3D 12 for a device of this feature level. When it was refused one and none was made after that, Homeport
// finds the level in "not converted/level.txt": the game may do with a device all the same, see kit_higher_level_device.
void guest_level_asked(uint32_t level, bool refused, bool made);
