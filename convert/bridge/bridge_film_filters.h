#ifndef CONVERT_BRIDGE_FILM_FILTERS_H
#define CONVERT_BRIDGE_FILM_FILTERS_H

#include "bridge.h"

#include <dshow.h>

// A DirectShow filter that the program wrote itself, for the kit. The same address always gives the same one, which stays for good and
// only passes calls on. Null when there is no object there.
IBaseFilter *film_own_filter(uint32_t address);
uint32_t film_own_filter_address(IBaseFilter *filter);

#endif
