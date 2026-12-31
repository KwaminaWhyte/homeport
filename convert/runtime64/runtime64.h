/* What the parts of the 64-bit runtime need from each other, and what convert64.py writes into program.c. */
#ifndef CONVERT_RUNTIME64_H
#define CONVERT_RUNTIME64_H

#include "guest64.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GuestFunction64 { uint32_t rva; void (*run)(Cpu64 *c); } GuestFunction64;
/* The program is the first module, then the DLLs that came with it, in the order in which Windows starts them. */
typedef struct GuestModule64 {
    const char *name;
    const unsigned char *data; /* the file */
    const size_t *size;
    uint64_t preferred;
    uint32_t image_size, entry;
    const GuestFunction64 *functions; /* by rva */
    uint32_t function_count;
    const uint32_t *callbacks; /* of its TLS directory, ended by 0 */
    const uint32_t *needed;    /* modules it imports from */
    uint32_t needed_count;
    int startup;               /* the program needs it from the start */
    uint32_t tls[4];           /* data, its size, zeros after it, index */
} GuestModule64;
typedef struct GuestImport64 { uint32_t module, slot; const char *library, *name; } GuestImport64;
typedef struct GuestLink64 { uint32_t module, slot, target, rva; } GuestLink64; /* an import from a DLL that was converted too */
/* A DLL of the game that is not in here, and what GetLastError says after LoadLibrary for it. */
typedef struct GuestLeftOut { const char *library; uint32_t error; } GuestLeftOut;

extern const GuestLeftOut guest_left_out[]; /* ended by one without a name */
extern const GuestModule64 guest_modules64[];
extern const GuestImport64 guest_imports64[];
extern const GuestLink64 guest_links64[];
extern const size_t guest_module_count64, guest_import_count64, guest_link_count64;
extern const uint64_t guest_stack_size64;
extern const unsigned char kit_program_resources[];
extern const size_t kit_program_resources_size;

enum { GUEST_MODULES = 256 };
uint64_t guest_base64(size_t module);
int guest_module_at64(uint64_t address); /* -1 outside every module */
const GuestFunction64 *guest_function64(uint64_t address);   /* one that begins there */
const GuestFunction64 *guest_function_of64(uint64_t place, uint64_t *image); /* the converted function that holds a place of the Mac's code */

/* The kit's own functions as the program calls them: a wrapper takes the arguments from c and cleans up after itself. */
typedef void (*GuestCall64)(Cpu64 *c, uint64_t target);
typedef struct KnownCall64 { GuestCall64 call; const char *name; } KnownCall64;
uint64_t bridge_address64(const char *name); /* 0 when the bridge lacks it */
bool bridge_known64(uint64_t address, KnownCall64 *known);
void bridge_start64(void);
const char *guest_last_call64(void);

/* Calls the program with up to 32 arguments: whole numbers, or the bits of floating point ones. The result is in rax or xmm0. */
typedef struct GuestResult64 { uint64_t whole; Xmm number; } GuestResult64;
GuestResult64 guest_callback64(uint64_t address, const uint64_t *arguments, int count);
bool guest_try64(Cpu64 *c, uint64_t address, const uint64_t *arguments, int count, GuestResult64 *result); /* false: an exception went past it */
/* Such a call returns into guest_return_here64, at the number of words that its arguments take. After those lies a pointer to
 * this, so that an exception finds its way past Windows: the state of the program when it called. */
typedef struct Crossing64 {
    const Cpu64 *from;
    bool exact;         /* rip is in there. Otherwise the return address of the Windows call is on the stack */
    uint64_t unwinding; /* the DISPATCHER_CONTEXT, when Windows was calling handlers because a frame ends */
} Crossing64;
extern const char guest_return_here64[64];
extern const Crossing64 *guest_crossing64; /* for the next guest_try64 */

Cpu64 *guest_cpu64(void);
/* interpret64.c: see runtime.h. */
void guest_interpret64(Cpu64 *c, uint64_t start);
bool guest_can_call64(uint64_t address);
bool guest_may_step64(uint64_t address);
bool guest_is_stepping64(uint64_t place);
void guest_start_cpu64(Cpu64 *c, uint64_t stack, uint64_t stack_size, uint32_t thread);
void guest_end_cpu64(Cpu64 *c); /* gives back the thread's block and its variables */
void guest_each_thread64(void (*tell)(Cpu64 *c)); /* in threads64.cpp: those that have not ended */
void guest_watch_memory64(void);
uint64_t guest_load_module64(size_t module); /* its base, or 0 when its DllMain said no */
bool guest_unload_module64(size_t module);
void guest_keep_module64(size_t module); /* FreeLibrary does nothing to it any more */
bool guest_module_started64(size_t module); /* or starting */
bool guest_disable_thread_calls64(size_t module);
void guest_thread_notifications64(bool begins);

/* Pages, in bridge64_memory.cpp. */
enum { STACK_SPARE64 = 0x10000 }; /* below each stack, to notice when one is used up */
void *guest_reserve64(size_t size); /* committed, readable and writable, known to VirtualQuery */
void guest_give_back64(void *place);
void guest_claim64(uint64_t address, size_t size, bool image);
void guest_describe_section64(uint64_t address, size_t size, uint32_t flags);
bool guest_take_guard64(uint64_t address);
bool guest_loosen64(uint64_t address);

GUEST_NORETURN void guest_stop64(const char *format, ...) __attribute__((format(printf, 1, 2)));

#ifdef __cplusplus
}
#endif
#endif
