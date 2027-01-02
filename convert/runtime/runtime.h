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
extern const Bridge guest_bridge_wasapi[], guest_bridge_mf[], guest_bridge_wic[], guest_bridge_devices[], guest_bridge_xaudio2[], guest_bridge_core[], guest_bridge_user[], guest_bridge_kernel[], guest_bridge_media[], guest_bridge_ddraw[], guest_bridge_ddraw_surface[], guest_bridge_d3d7[], guest_bridge_d3d7_device[], guest_bridge_input[], guest_bridge_threads[], guest_bridge_exceptions[], guest_bridge_memory[],
    guest_bridge_calls[], guest_bridge_zlib[], guest_bridge_crt[],
    guest_bridge_crt_text[], guest_bridge_crt_files[], guest_bridge_crt_throw[], guest_bridge_crt_universal[], guest_bridge_crt_versions[], guest_bridge_msvcp[],
    guest_bridge_legacy[], guest_bridge_d3d11_device[], guest_bridge_d3d11_context[], guest_bridge_d3d11_resources[],
    guest_bridge_d3d8_device[], guest_bridge_d3d8_resources[], guest_bridge_d3d9_core[], guest_bridge_d3d9_device[], guest_bridge_d3d9_resources[], guest_bridge_d3dx[], guest_bridge_d3dx_shaders[], guest_bridge_d3dx_mesh[], guest_bridge_d3dx_x[], guest_bridge_d3dx_anim[], guest_bridge_d3dx_pictures[], guest_bridge_d3dx_missing[], guest_bridge_extra[],
    guest_bridge_d3d10_device[], guest_bridge_d3d10_resources[], guest_bridge_d3d10_shader[], guest_bridge_d3dcompiler[],
    guest_bridge_d3d11_dxgi[], guest_bridge_d3d11_reflect[], guest_bridge_xinput[], guest_bridge_steam[], guest_bridge_rawinput[], guest_bridge_net[], guest_bridge_net_names[], guest_bridge_net_events[], guest_bridge_ole[], guest_bridge_film[], guest_bridge_film_stream[], guest_bridge_film_filters[], guest_bridge_x_files[], guest_bridge_browser[], guest_bridge_codecs[], guest_bridge_dialogs[], guest_bridge_shell[],
    guest_bridge_sound_3d[], guest_bridge_streams[], guest_bridge_small[], guest_bridge_midi[], guest_bridge_mci[], guest_bridge_capture[], guest_bridge_mmio[], guest_bridge_dmusic[], guest_bridge_messages[], guest_bridge_classes[], guest_bridge_windows_more[], guest_bridge_menus[], guest_bridge_palettes[], guest_bridge_gdi_more[], guest_bridge_image_lists[], guest_bridge_shell_more[], guest_bridge_choose[], guest_bridge_kernel_more[], guest_bridge_newer_calls[], guest_bridge_internet[], guest_bridge_absent[], guest_bridge_clipboard[], guest_bridge_console[], guest_bridge_gdiplus[],
    guest_bridge_d3d12_device[], guest_bridge_d3d12_list[], guest_bridge_d3d12_dxgi[], guest_bridge_gl[], guest_bridge_glu[], guest_bridge_wgl[], guest_bridge_programs[], guest_bridge_pool[], guest_bridge_symbols[];

#define BRIDGE_BASE 0x70000000u /* the program sees Windows functions here, 16 bytes apart */
uint32_t bridge_address(const char *name); /* 0 when the bridge lacks it */
uint32_t bridge_address_in(const char *library, const char *name);
uint32_t bridge_methods(const char *type); /* a table of the functions named "interface::method", in their order, then ComUnknownMethod */
bool guest_can_call(uint32_t address); /* the start of one of the program's own functions, or a Windows function that the bridge has */

/* Calls the program's own function with its arguments on the stack, last one first. */
uint32_t guest_callback(uint32_t address, const uint32_t *arguments, int count);

/* The same for the running thread, but false when an exception or longjmp left the function for one outside it. */
bool guest_try(Cpu *c, uint32_t address, const uint32_t *arguments, int count, uint32_t *result);
Cpu *guest_cpu(void); /* the running thread's */
/* Exceptions, in exceptions.cpp. guest_unwind is false when a handler left for elsewhere. */
void guest_raise(Cpu *c, uint32_t code, uint32_t flags, const guest_u32 *information, uint32_t count, size_t arguments);
bool guest_unwind(Cpu *c, uint32_t target, uint32_t record);
void guest_make_frame(Cpu *c); /* _EH_prolog: the one Windows function that leaves more on the stack than it found */
uint32_t guest_command_line(bool wide);
/* interpret.c: code that the program wrote while it ran, or that the converter did not find. It behaves as one converted function. */
void guest_interpret(Cpu *c, uint32_t start);
/* copies.c: copies that the program made of its own functions. */
void guest_keep_movable(void);
bool guest_is_copy(uint32_t address);
bool guest_run_copy(Cpu *c, uint32_t address); /* false if it is none */
uint32_t guest_copy_place(uint32_t function);
const GuestFunction *guest_function(uint32_t address); /* one that begins there */
bool guest_may_step(uint32_t address); /* something that could be such code */
bool guest_is_stepping(uint64_t place); /* whether a place of the Mac's code is in there. c->eip then says which instruction runs */
void guest_fault_at(Cpu *c, uint32_t code, uint32_t place); /* guest_fault, when the place is known */
void guest_start_cpu(Cpu *c, uint32_t stack, uint32_t stack_size, uint32_t thread);
void guest_end_cpu(Cpu *c); /* gives back the thread's block and its variables */
void guest_each_thread(void (*tell)(Cpu *c)); /* in threads.cpp: those that have not ended */
void guest_watch_memory(void);
const char *guest_last_call(void);

bool guest_module_started(uint32_t base); /* or starting */
enum { PROCESS_HEAP = 0x50000000 }; /* the number of the one heap */
uint32_t guest_load_module(uint32_t base); /* call a converted DLL's entry point if it has not run yet */
bool guest_unload_module(uint32_t base); /* FreeLibrary: drop a reference and detach at zero */
void guest_keep_module(uint32_t base); /* FreeLibrary does nothing to it any more */
uint32_t guest_module_at(uint32_t address); /* the base of the program or of the running DLL that an address lies in, or 0 */
bool guest_disable_thread_library_calls(uint32_t base);
void guest_thread_notifications(uint32_t reason); /* from the converted program's thread notification trampoline */
uint32_t guest_alloc(uint32_t size);
uint32_t guest_data_symbol(const char *name); /* a variable that a system library exports, such as _iob, or 0: in bridge_crt.cpp */
void guest_free(uint32_t address);
uint32_t guest_size(uint32_t address);
bool guest_is_block(uint32_t address); /* one that guest_alloc gave */
typedef struct GuestBlock { uint32_t address, size, piece; bool freed; } GuestBlock;
bool guest_next_block(GuestBlock *block); /* the one after it, or the first after address 0; false: no more */
/* Pages, in bridge_memory.cpp. Reserved ones belong to the runtime: the program can ask about them but not free them. */
uint32_t guest_reserve(uint32_t size); /* 0 when there is no room */
bool guest_has_room(uint32_t size); /* in one piece */
uint32_t guest_user_end(void); /* where the addresses end that the program can have: at 2 GB or 4 GB */
uint32_t guest_next_reserved(uint32_t after); /* the next block of the runtime's own, or 0 */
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
