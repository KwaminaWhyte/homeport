// Windows calls that go straight from a 64-bit program to the kit, as the kit declares them. calls64.py found out which can.
#include "bridge64_calls.h"

#include "interfaces64_direct.inc"
void bridge_objects64() { know_interfaces64_direct(); }

BRIDGE_TABLE64(guest_calls64) {
#include "calls64.inc"
    {nullptr, nullptr, nullptr},
};
