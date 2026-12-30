// Calls for something that is not here: a printer, a console, another program. They fail as Windows does without it, and the log
// (RR95_TRACE) says so the first time.
#ifndef CONVERT_BRIDGE_ABSENT_H
#define CONVERT_BRIDGE_ABSENT_H

#include "bridge.h"

void kit_absent(const char *name, const char *why); // once for each name

#define ABSENT(name, arguments, result, error, why) {#name, [](Cpu *c) { kit_absent(#name, why); SetLastError(error); finish(c, static_cast<uint32_t>(result), arguments); }}

#endif
