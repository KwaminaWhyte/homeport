#ifndef KIT_H
#define KIT_H

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <SDL3/SDL.h>
#include "view.h"

#ifdef __cplusplus
extern "C" {
#endif

/* platform/posix/user.c */
void rr95_set_screen_size(int width, int height);
void rr95_set_desktop_size(int width, int height);

/* bitmap.c */
HBITMAP kit_create_bitmap32(int width, int height);
bool kit_bitmap_pixels(HBITMAP bitmap, uint32_t **pixels, int *width, int *height, int *stride);

/* mapping.c: whether anything was drawn on a bitmap since the last call. */
bool gdi_take_drawn(void *bitmap);

/* frame.c */
void kit_erase(HDC dc, const RECT *rect, HBRUSH brush);

extern const char kit_program_name[] __attribute__((weak));

/* window.c: called after drawing on a DC, so a window that owns it is shown again. */
void kit_dc_changed(HDC dc);
bool kit_dib_is_packed(const BITMAPINFO *info); /* rle.c: as runs, BI_RLE8 or BI_RLE4 */
/* A plain one with the same picture, to be freed, and where its rows are; NULL: not to be read. A size of 0 is taken from the header. */
BITMAPINFO *kit_dib_unpacked(const BITMAPINFO *info, const void *bits, size_t size, const void **plain);
void kit_thread_ended(DWORD thread); /* window_tree.c: its windows go */
/* display.c: a full-screen program's screen. `paint` fills it whenever it is shown. */
void kit_display_open(HWND hwnd, int width, int height, void (*paint)(uint32_t *pixels, int stride));
void kit_display_changed(bool now);
void kit_display_close(void);
/* window.c, for Direct3D: it draws on the SDL window itself from now on, and takes the --shot pictures.
 * That ends with the last window it draws on; NULL: never. kit_picture_waiting is true until the picture asked for is taken, and holds back the options after it. */
void kit_give_up_drawing(HWND hwnd);
extern void (*kit_take_picture)(const char *file);
/* For Direct3D 3 to 7, which shares its window with DirectDraw: each picture of Direct3D covers what is drawn from here, until
 * DirectDraw's own screen changes or the last device has gone. A dialog that opens meanwhile shows above it: the view of this
 * renderer is then clear all round the dialog. show puts that view away, or in front. */
struct SDL_Renderer;
void kit_share_drawing(void (*show)(struct SDL_Renderer *renderer, KitView view));
/* For Direct3D 8 and later, whose picture is the whole window after kit_give_up_drawing: dialogs above it show in the same way. */
void kit_dialogs_over_direct(void (*show)(struct SDL_Renderer *renderer, KitView view));
void kit_share_devices(int more);
/* Where Direct3D gets memory it lets the program write to, for a converted program, which cannot reach all of it. NULL: anywhere. */
extern void *(*kit_take_memory)(size_t size);
extern void (*kit_give_memory)(void *memory, size_t size);
extern bool kit_picture_waiting;
bool kit_draws_directly(void);
HWND kit_first_window(void); /* the one the SDL window shows, or NULL */
/* Set by the film player. The first moves films on and returns the ms until the next picture; the second saves the picture
 * of a film that covers what Direct3D drew, and is false when there is none. */
extern Uint64 (*kit_film_step)(void);
extern bool (*kit_film_shot)(const char *file);
/* Set while a window has captured a joystick: sends its messages, and returns the ms until the next look at it. */
extern Uint64 (*kit_joystick_step)(void);
/* Test options: --press <ms>:<key>, --hold <ms>:<key or x,y>:<for ms> (or a comma), --mouse <ms>:<x>,<y>, --click <ms>:<x>,<y>,
 * --right-click and --double-click the same, --wheel <ms>:<notches>, --wheel-across the same to the right, --answer <ms>:<title>=<button> for
 * message boxes with that title from then on, --size <ms>:<w>,<h>, --focus <ms>:<0 or 1> (another program's window comes to the front, or this one does
 * again), --pad <ms>:<in, wheel, out, echo or a control=value such as a=1 or leftx=-32768> (a controller, see test_pad.c),
 * --shot <ms>:<file.png>, --quit <ms>, and --orders <file>: the same steps without -- and time, one in a line ("press Return"), that are
 * written into the file while the program runs. The key "Mouse" is the left button, and "Mouse Right",
 * "Mouse Middle", "Mouse 4" and "Mouse 5" are the others. Returns the arguments used.
 * A hidden run ends with exit code 78 at a message box that asks something; --answer <ms>:<title>=<button> answers it.
 * --answer 0:<title>=<path> chooses a file or folder. Exit code 79: the program was still there 30 seconds after the last --quit. */
int kit_test_option(const char *name, const char *value);
void kit_test_pad(const char *what);

/* input.c: for DirectInput, each change as it happens. A key comes as its DIK_ code and 0x80 or 0, the mouse as a
 * DIMOFS_ code and its movement or button. An exclusive mouse moves nothing on the screen. */
extern void (*kit_device_input)(int keyboard, int code, int value);
void kit_mouse_exclusive(bool on);
void kit_tell(const char *format, ...) __attribute__((format(printf, 1, 2))); /* tell.c: to stderr, and where that was at the start */
void kit_pump(void);
/* effects.cpp: called just before the program ends without tidying up, so that no wheel is left pushing. NULL: nothing pushes. */
extern void (*kit_let_go_of_wheels)(void);
BYTE kit_scan_code(int code);
UINT kit_key_from_scan(UINT scan, bool extended);
enum { KIT_TAP_KEPT = 250 }; /* ms that a tap waits for a program that looks at the keys now and then */

/* trace.c: a line to the file named by KIT_TRACE, off when it is unset. */
void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

#ifdef __cplusplus
}
#endif

#endif
