/* What the bridge needs from the runtime. */
#ifndef CONVERT_RUNTIME_H
#define CONVERT_RUNTIME_H

#include "guest.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Bridge { const char *name; void (*call)(Cpu *c); } Bridge;
/* Each ends with an empty entry. */
extern const Bridge guest_bridge_xaudio2[], guest_bridge_core[], guest_bridge_user[], guest_bridge_kernel[], guest_bridge_media[], guest_bridge_ddraw[], guest_bridge_ddraw_surface[], guest_bridge_d3d7[], guest_bridge_d3d7_device[], guest_bridge_input[], guest_bridge_threads[], guest_bridge_exceptions[], guest_bridge_memory[],
    guest_bridge_calls[], guest_bridge_zlib[], guest_bridge_crt[], guest_bridge_legacy[], guest_bridge_d3d11_device[], guest_bridge_d3d11_context[], guest_bridge_d3d11_resources[],
    guest_bridge_d3d8_device[], guest_bridge_d3d8_resources[], guest_bridge_d3d9_core[], guest_bridge_d3d9_device[], guest_bridge_d3d9_resources[], guest_bridge_extra[],
    guest_bridge_d3d10_device[], guest_bridge_d3d10_resources[], guest_bridge_d3d10_shader[],
    guest_bridge_d3d11_dxgi[], guest_bridge_d3d11_reflect[], guest_bridge_xinput[], guest_bridge_rawinput[], guest_bridge_net[], guest_bridge_net_names[], guest_bridge_net_events[], guest_bridge_ole[], guest_bridge_film[], guest_bridge_film_stream[], guest_bridge_codecs[], guest_bridge_dialogs[], guest_bridge_shell[],
    guest_bridge_d3d12_device[], guest_bridge_d3d12_list[], guest_bridge_d3d12_dxgi[];

#define BRIDGE_BASE 0x70000000u /* the program sees Windows functions here, 16 bytes apart */
uint32_t bridge_address(const char *name); /* 0 when the bridge lacks it */
uint32_t bridge_methods(const char *type); /* a table of the functions named "interface::method", in their order, then ComUnknownMethod */
bool guest_can_call(uint32_t address); /* the start of one of the program's own functions, or a Windows function that the bridge has */

/* Calls the program's own function with its arguments on the stack, last one first. */
uint32_t guest_callback(uint32_t address, const uint32_t *arguments, int count);

/* The same for the running thread, but false when an exception or longjmp left the function for one outside it. */
bool guest_try(Cpu *c, uint32_t address, const uint32_t *arguments, int count, uint32_t *result);
Cpu *guest_cpu(void); /* the running thread's */
void guest_start_cpu(Cpu *c, uint32_t stack, uint32_t stack_size);
void guest_watch_memory(void);
const char *guest_last_call(void);

uint32_t guest_load_module(uint32_t base); /* call a converted DLL's entry point if it has not run yet */
bool guest_unload_module(uint32_t base); /* FreeLibrary: drop a reference and detach at zero */
bool guest_disable_thread_library_calls(uint32_t base);
void guest_thread_notifications(uint32_t reason); /* from the converted program's thread notification trampoline */
uint32_t guest_alloc(uint32_t size);
uint32_t guest_data_symbol(const char *name); /* guest memory for a data import such as _iob or _adjust_fdiv */
void guest_free(uint32_t address);
uint32_t guest_size(uint32_t address);
/* Pages, in bridge_memory.cpp. Reserved ones belong to the runtime: the program can ask about them but not free them. */
uint32_t guest_reserve(uint32_t size); /* 0 when there is no room */
bool guest_has_room(uint32_t size); /* in one piece */
void guest_give_back(uint32_t address);
void guest_claim(uint32_t address, uint32_t size, bool image); /* a block at a place of the runtime's own choice */
void guest_commit(uint32_t address, uint32_t size);
void guest_decommit(uint32_t address, uint32_t size);
void guest_describe_section(uint32_t address, uint32_t size, uint32_t flags); /* flags as in the section table */
bool guest_is_committed(uint32_t address); /* and may be read */
bool guest_take_guard(uint32_t address); /* true when it was a guard page, which it is no longer */
bool guest_loosen(uint32_t address); /* lets the kit use a page that the program protected; false when that is not what stops it */
#define STACK_SPARE 0x10000u /* kept free below each stack, to notice when one is used up */
/* The program's address for a place in its .exe file, such as resource data. */
uint32_t guest_from_file(const void *place);
GUEST_NORETURN void guest_stop(const char *format, ...) __attribute__((format(printf, 1, 2)));

#ifdef __cplusplus
}
#endif
#endif
