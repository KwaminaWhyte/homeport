/* Action mapping: which part of a device does what a program asks for, such as steering or changing up a gear. */
#ifndef KIT_DINPUT_ACTIONS_H
#define KIT_DINPUT_ACTIONS_H

#include "device.h"

bool actions_fit(const DIACTIONFORMATA *format);
/* Fills in the actions this device can do, and returns how many those are. */
int map_actions(const InputDescription &device, const KitAxisPlan &plan, const std::vector<InputObject> &objects, DIACTIONFORMATA &format, DWORD flags);
/* Whether the program asks for anything on such a device by name, as it must for the mouse and the keyboard. */
bool actions_want(const DIACTIONFORMATA &format, InputKind kind);

#endif
