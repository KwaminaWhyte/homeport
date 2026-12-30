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

/* A converted program's sound under --clock virtual: it is as far as that clock, no device is opened, and nobody hears it. Then the same
 * input gives the same run. Said once in the log when a sound file was asked for, as that stays empty. */
bool kit_sound_by_clock(void);
void kit_sound_unheard(void);
void kit_sound_up_to_now(void); /* before a position is read or a part is added */

/* What is put in the stream, or its callback gives, is played from now on: by the device, or by the clock. */
bool kit_sound_there(void);
bool kit_sound_play(SDL_AudioStream *stream);
void kit_sound_end(SDL_AudioStream *stream); /* for each stream that was made to be played; NULL is nothing */

/* Posts a message to a thread through the window layer, as waveOut/waveIn callback threads and MCI use. */
BOOL kit_sound_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);

#ifdef __cplusplus
}
#endif

#endif
