/* Where only SDL can say what a wheel is made of. */
#include "wheel_hid.h"

#include <stddef.h>

int kit_hid_usages(uint16_t vendor, uint16_t product, uint32_t *usages, int room) { return (void)vendor, (void)product, (void)usages, (void)room, 0; }
KitPedals *kit_pedals_open(uint16_t vendor, uint16_t product, int gas, int brake) { return (void)vendor, (void)product, (void)gas, (void)brake, NULL; }
void kit_pedals_close(KitPedals *pedals) { (void)pedals; }
int kit_pedals_read(const KitPedals *pedals, bool brake) { return (void)pedals, (void)brake, -1; }
