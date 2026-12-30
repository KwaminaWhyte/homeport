// SetPrivateData and its kin, which every Direct3D and DXGI object has: bytes, or a COM object, kept under a name.
// The program counts 4 bytes for an object and the kit 8, and the object may be one that the program wrote.
#ifndef CONVERT_BRIDGE_PRIVATE_DATA_H
#define CONVERT_BRIDGE_PRIVATE_DATA_H

#include "runtime.h"

void private_data_get(Cpu *c, int slot, bool size_last, bool counted = true); // counted: the program is given a reference to an object
void private_interface_set(Cpu *c, int slot);
void private_data_set_9(Cpu *c, int slot, uint32_t wrong = 0x8876086c); // D3DERR_INVALIDCALL

template <int Slot> void get_private_data(Cpu *c) { private_data_get(c, Slot, false); } // name, size, data
template <int Slot> void get_private_data_9(Cpu *c) { private_data_get(c, Slot, true); } // Direct3D 8 and 9: name, data, size
template <int Slot> void set_private_interface(Cpu *c) { private_interface_set(c, Slot); }
template <int Slot> void set_private_data_9(Cpu *c) { private_data_set_9(c, Slot); } // a flag says that it is an object
template <int Slot> void get_private_data_ddraw(Cpu *c) { private_data_get(c, Slot, true, false); }
template <int Slot> void set_private_data_ddraw(Cpu *c) { private_data_set_9(c, Slot, 0x80070057); } // DDERR_INVALIDPARAMS

#endif
