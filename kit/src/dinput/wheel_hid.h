/* What the Mac knows of a wheel and SDL does not pass on. Plain C, because the Mac's headers and the Windows ones cannot meet. */
#ifndef KIT_DINPUT_WHEEL_HID_H
#define KIT_DINPUT_WHEEL_HID_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The axes of a controller in the order SDL numbers them, each as page << 16 | usage. Returns how many there are. */
int kit_hid_usages(uint16_t vendor, uint16_t product, uint32_t *usages, int room);

/* Two pedals that a wheel sends in bytes of their own. */
typedef struct KitPedals KitPedals;
KitPedals *kit_pedals_open(uint16_t vendor, uint16_t product, int gas, int brake);
void kit_pedals_close(KitPedals *pedals);
int kit_pedals_read(const KitPedals *pedals, bool brake); /* 0 to 255, or -1 before the wheel has sent anything */

#ifdef __cplusplus
}
#endif
#endif
