/* What make_game.py's libgame.dylib gives the runner for 64-bit programs. */
#include "runtime64.h"
#include "guest_files.h"

const char kit_program_name[] = "runner64", kit_start_folder[] = "", guest_layout[] = "";
const unsigned char kit_program_resources[1] = {0};
const size_t kit_program_resources_size = 1;
const GuestModule64 guest_modules64[1] = {{0}};
const GuestImport64 guest_imports64[1] = {{0}};
const GuestLeftOut guest_left_out[1] = {{0, 0}};
const GuestFile guest_files[1] = {{0, 0}};
const GuestLink64 guest_links64[1] = {{0}};
const size_t guest_module_count64 = 0, guest_import_count64 = 0, guest_link_count64 = 0;
const uint64_t guest_stack_size64 = 0;
/* Where each module lies. Converted code reads it all the time, so it belongs to the library, and the runner fills it in from there. */
uint64_t guest_image[GUEST_MODULES] __attribute__((visibility("hidden")));
uint64_t *const guest_image_table = guest_image;
/* Unity Mono games bring their internal-call table in the game's library; others have none. */
int kit_mono_icall_lookup(const char *name) { (void)name; return -1; }
const char *kit_mono_icall_name(int index) { (void)index; return 0; }
void *kit_mono_icall_stub(int index) { (void)index; return 0; }
uint64_t kit_mono_icall_guests[1];
