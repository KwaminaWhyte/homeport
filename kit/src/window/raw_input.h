/* What the keyboard and mouse (input.c) and the message queue (window.c) tell raw input, and ask it. */
#ifndef KIT_RAW_INPUT_H
#define KIT_RAW_INPUT_H

#include <windows.h>
#include <stdbool.h>

void kit_raw_mouse(UINT buttons, int wheel, int across, int down); /* RI_MOUSE_ flags, and movement since the last call */
void kit_raw_key(WORD key, BYTE scan, UINT message);               /* a DIK_ code, and the message that a program would get */
bool kit_raw_reads_mouse(void);
bool kit_raw_keeps_clicks(void);        /* RIDEV_CAPTUREMOUSE */
bool kit_raw_replaces(bool keyboard);   /* RIDEV_NOLEGACY: no other messages from the keyboard, or else the mouse */
void kit_raw_taken(LPARAM handle);      /* the WM_INPUT with this has left the queue */
void kit_raw_forget(HWND hwnd);
HWND kit_raw_told_of(USHORT page, USHORT usage); /* the window that RIDEV_DEVNOTIFY names for this kind, or NULL */

/* raw_pads.c: controllers among the devices */
UINT kit_raw_pads(RAWINPUTDEVICELIST *out); /* at most four */
bool kit_raw_pad(HANDLE device, char *name, size_t size, RID_DEVICE_INFO *info);
void kit_raw_pads_changed(void);
bool kit_xinput_ids(DWORD user, WORD ids[3]); /* xinput.c: the maker, the product and the version of the controller at this place */

#endif
