/* The DLS synthesizer of macOS, asked for its sound directly: it plays into the kit's output, not into a device of its own. */
#include "midi_apple.h"

#include <AudioToolbox/AudioToolbox.h>
#include <stdlib.h>
#include <string.h>

typedef struct Synth { AudioUnit unit; double at; } Synth;

void *midi_apple_open(const char *bank, double rate)
{
    const AudioComponentDescription kind = {kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth, kAudioUnitManufacturer_Apple, 0, 0};
    const AudioStreamBasicDescription format = {rate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved,
                                                4, 1, 4, 2, 32, 0};
    const UInt32 most = MIDI_APPLE_PART;
    AudioComponent component = AudioComponentFindNext(NULL, &kind);
    Synth *synth = calloc(1, sizeof *synth);
    if (!synth || !component || AudioComponentInstanceNew(component, &synth->unit)) return free(synth), NULL;
    OSStatus error = AudioUnitSetProperty(synth->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &format, sizeof format);
    if (!error) error = AudioUnitSetProperty(synth->unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &most, sizeof most);
    if (!error && bank) {
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)bank, (CFIndex)strlen(bank), false);
        error = url ? AudioUnitSetProperty(synth->unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &url, sizeof url) : -1;
        if (url) CFRelease(url);
    }
    if (!error) error = AudioUnitInitialize(synth->unit);
    if (!error) return synth;
    AudioComponentInstanceDispose(synth->unit);
    free(synth);
    return NULL;
}

void midi_apple_close(void *opened)
{
    Synth *synth = opened;
    AudioUnitUninitialize(synth->unit);
    AudioComponentInstanceDispose(synth->unit);
    free(synth);
}

void midi_apple_message(void *synth, uint8_t status, uint8_t first, uint8_t second)
{
    MusicDeviceMIDIEvent(((Synth *)synth)->unit, status, first, second, 0);
}

void midi_apple_exclusive(void *synth, const uint8_t *data, uint32_t bytes)
{
    MusicDeviceSysEx(((Synth *)synth)->unit, data, bytes);
}

bool midi_apple_render(void *opened, float *left, float *right, uint32_t frames)
{
    Synth *synth = opened;
    struct { UInt32 count; AudioBuffer buffers[2]; } list = {2, {{1, frames * 4, left}, {1, frames * 4, right}}};
    const AudioTimeStamp time = {.mSampleTime = synth->at, .mFlags = kAudioTimeStampSampleTimeValid};
    AudioUnitRenderActionFlags flags = 0;
    synth->at += frames;
    return !AudioUnitRender(synth->unit, &flags, &time, 0, frames, (AudioBufferList *)&list);
}
