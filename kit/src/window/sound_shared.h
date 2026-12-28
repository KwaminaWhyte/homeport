/* The one SDL playback device PlaySound and waveOut share, so they mix together and tests see one output. */
#ifndef KIT_WINDOW_SOUND_SHARED_H
#define KIT_WINDOW_SOUND_SHARED_H

#include <SDL3/SDL.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens the device the first time; 0 when there is no audio device. */
SDL_AudioDeviceID kit_sound_output(void);

/* Posts a message to a thread through the window layer, as waveOut/waveIn callback threads and MCI use. */
BOOL kit_sound_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);

#ifdef __cplusplus
}
#endif

#endif
