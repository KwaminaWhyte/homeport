/* Wheels through the Mac's own HID calls: what each axis is called, and pedals that SDL does not read. */
#include "wheel_hid.h"

#include <IOKit/hid/IOHIDLib.h>
#include <stdatomic.h>
#include <stdlib.h>

/* The first controller of this make and model, for the caller to release. Nothing is opened, so the Mac asks no permission. */
static IOHIDDeviceRef find_device(uint16_t vendor, uint16_t product)
{
    IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    if (!manager) return NULL;
    int make = vendor, model = product;
    CFNumberRef numbers[] = {CFNumberCreate(NULL, kCFNumberIntType, &make), CFNumberCreate(NULL, kCFNumberIntType, &model)};
    const void *keys[] = {CFSTR(kIOHIDVendorIDKey), CFSTR(kIOHIDProductIDKey)};
    CFDictionaryRef wanted = CFDictionaryCreate(NULL, keys, (const void **)numbers, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDManagerSetDeviceMatching(manager, wanted);
    CFRelease(wanted), CFRelease(numbers[0]), CFRelease(numbers[1]);
    IOHIDDeviceRef found = NULL;
    CFSetRef all = IOHIDManagerCopyDevices(manager);
    CFIndex count = all ? CFSetGetCount(all) : 0;
    const void **devices = count ? calloc((size_t)count, sizeof *devices) : NULL;
    if (devices) CFSetGetValues(all, devices);
    for (CFIndex i = 0; devices && i < count && !found; ++i) {
        IOHIDDeviceRef device = (IOHIDDeviceRef)devices[i];
        if (IOHIDDeviceConformsTo(device, kHIDPage_GenericDesktop, kHIDUsage_GD_Joystick) || IOHIDDeviceConformsTo(device, kHIDPage_GenericDesktop, kHIDUsage_GD_GamePad)
            || IOHIDDeviceConformsTo(device, kHIDPage_GenericDesktop, kHIDUsage_GD_MultiAxisController)) found = (IOHIDDeviceRef)CFRetain(device);
    }
    free(devices);
    if (all) CFRelease(all);
    CFRelease(manager);
    return found;
}

static bool is_axis(uint32_t page, uint32_t usage)
{
    if (page == kHIDPage_GenericDesktop) return usage >= kHIDUsage_GD_X && usage <= kHIDUsage_GD_Wheel;
    return page == kHIDPage_Simulation
        && (usage == kHIDUsage_Sim_Rudder || usage == kHIDUsage_Sim_Throttle || usage == kHIDUsage_Sim_Accelerator || usage == kHIDUsage_Sim_Brake);
}

/* SDL sorts the axes by the number of their usage, whatever the page, and leaves equal ones as they come. */
int kit_hid_usages(uint16_t vendor, uint16_t product, uint32_t *usages, int room)
{
    IOHIDDeviceRef device = find_device(vendor, product);
    CFArrayRef elements = device ? IOHIDDeviceCopyMatchingElements(device, NULL, kIOHIDOptionsTypeNone) : NULL;
    int count = 0;
    for (CFIndex i = 0; elements && i < CFArrayGetCount(elements) && count < room; ++i) {
        IOHIDElementRef element = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
        IOHIDElementType type = IOHIDElementGetType(element);
        uint32_t page = IOHIDElementGetUsagePage(element), usage = IOHIDElementGetUsage(element);
        if (type != kIOHIDElementTypeInput_Misc && type != kIOHIDElementTypeInput_Button && type != kIOHIDElementTypeInput_Axis) continue;
        if (!is_axis(page, usage)) continue;
        int at = count++;
        for (; at && (usages[at - 1] & 0xffff) > usage; --at) usages[at] = usages[at - 1];
        usages[at] = page << 16 | usage;
    }
    if (elements) CFRelease(elements);
    if (device) CFRelease(device);
    return count;
}

struct KitPedals {
    IOHIDDeviceRef device;
    int gas, brake;
    atomic_int value[2];
    uint8_t report[64];
};

static void arrived(void *context, IOReturn result, void *sender, IOHIDReportType type, uint32_t id, uint8_t *report, CFIndex length)
{
    (void)sender, (void)type, (void)id;
    KitPedals *pedals = context;
    if (result != kIOReturnSuccess || length <= pedals->gas || length <= pedals->brake) return;
    pedals->value[0] = report[pedals->gas], pedals->value[1] = report[pedals->brake];
}

KitPedals *kit_pedals_open(uint16_t vendor, uint16_t product, int gas, int brake)
{
    IOHIDDeviceRef device = find_device(vendor, product);
    if (!device) return NULL;
    KitPedals *pedals = calloc(1, sizeof *pedals);
    if (!pedals || IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone) != kIOReturnSuccess) return free(pedals), CFRelease(device), NULL;
    pedals->device = device, pedals->gas = gas, pedals->brake = brake;
    pedals->value[0] = pedals->value[1] = -1;
    IOHIDDeviceRegisterInputReportCallback(device, pedals->report, sizeof pedals->report, arrived, pedals);
    IOHIDDeviceSetDispatchQueue(device, dispatch_queue_create("wheel pedals", DISPATCH_QUEUE_SERIAL));
    /* The Mac may still be passing on a report when it is told to stop, so the memory goes only after the last one. */
    IOHIDDeviceSetCancelHandler(device, ^{
        IOHIDDeviceClose(device, kIOHIDOptionsTypeNone);
        CFRelease(device);
        free(pedals);
    });
    IOHIDDeviceActivate(device);
    return pedals;
}

void kit_pedals_close(KitPedals *pedals)
{
    if (pedals) IOHIDDeviceCancel(pedals->device);
}

int kit_pedals_read(const KitPedals *pedals, bool brake) { return pedals ? pedals->value[brake] : -1; }
