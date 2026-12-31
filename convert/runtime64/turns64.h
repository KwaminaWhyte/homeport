/* Between the runtime and threads64.cpp, for a program whose threads are the Mac's (shared/own_threads.h).
 * Apart from runtime64.h, which a game's converted code is made with: a change here leaves games that were made before as they are. */
#ifndef CONVERT_TURNS64_H
#define CONVERT_TURNS64_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

extern bool guest_turns64; /* other threads of the Mac may call the program, and take turns with its own */
bool guest_come_in64(void); /* false: this one has the turn already */
void guest_go_out64(void);
void guest_use_own_threads64(void);
bool guest_has_mono64(void); /* bridge64_mono.cpp: a Unity game with its internal calls */

#ifdef __cplusplus
}
#endif

#endif
