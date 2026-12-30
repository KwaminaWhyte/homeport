/* What the Mac has at an address. By itself, because the Mac's headers and the Windows ones cannot meet in one file. */
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdbool.h>
#include <stdint.h>

/* The first piece of memory at or after an address: where it begins and how long it is. False when nothing follows. */
bool guest_mapped64(uint64_t address, uint64_t *start, uint64_t *size, bool *readable, bool *writable)
{
    mach_vm_address_t at = address;
    mach_vm_size_t length = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    if (mach_vm_region(mach_task_self(), &at, &length, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object) != KERN_SUCCESS) return false;
    *start = at, *size = length;
    *readable = info.protection & VM_PROT_READ, *writable = info.protection & VM_PROT_WRITE;
    return true;
}
