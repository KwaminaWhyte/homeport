/* Closing a wave device waits for its last callback: programs free what the callback reads as soon as waveOutClose has returned. */
#include <windows.h>
#include <mmsystem.h>

#include <stdatomic.h>
#include <stdio.h>

static atomic_int done, closed;
static void CALLBACK heard(HWAVEOUT out, UINT message, DWORD_PTR value, DWORD_PTR header, DWORD_PTR none)
{
    (void)out, (void)value, (void)header, (void)none;
    Sleep(2);
    if (message == WOM_DONE) ++done;
    if (message == WOM_CLOSE) ++closed;
}

int main(void)
{
    static char silence[4410];
    static WAVEHDR parts[8];
    const WAVEFORMATEX format = {.wFormatTag = WAVE_FORMAT_PCM, .nChannels = 1, .nSamplesPerSec = 22050, .nAvgBytesPerSec = 44100, .nBlockAlign = 2, .wBitsPerSample = 16};
    HWAVEOUT out = NULL;
    if (waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)heard, 0, CALLBACK_FUNCTION)) return puts("no sound here"), 1;
    for (int i = 0; i < 8; ++i) {
        parts[i].lpData = silence, parts[i].dwBufferLength = sizeof silence;
        waveOutPrepareHeader(out, &parts[i], sizeof parts[i]);
        waveOutWrite(out, &parts[i], sizeof parts[i]);
    }
    const MMRESULT failed = waveOutReset(out) | waveOutClose(out);
    const int parts_done = done, times_closed = closed;
    printf("%d parts, closed %d times\n", parts_done, times_closed);
    return failed || parts_done != 8 || times_closed != 1;
}
