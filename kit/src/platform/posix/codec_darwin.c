/* GSM 6.10 and MP3, decoded by macOS. */
#include "codec.h"

#include <AudioToolbox/AudioToolbox.h>
#include <stdlib.h>

struct Codec {
    AudioConverterRef converter;
    AudioStreamBasicDescription from, to;
    unsigned channels;
    const uint8_t *packet; /* the one that is fed; NULL once it was taken */
    size_t bytes;
    AudioStreamPacketDescription description;
};

enum { NO_MORE = 'wait' }; /* of our own: the converter keeps what it has and goes on with the next packet */

Codec *codec_open(CodecKind kind, unsigned rate, unsigned channels)
{
    AudioStreamBasicDescription from = {.mSampleRate = rate, .mChannelsPerFrame = channels};
    const AudioStreamBasicDescription to = {rate, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
                                            channels * 2, 1, channels * 2, channels, 16, 0};
    if (kind == CODEC_GSM) from.mFormatID = kAudioFormatMicrosoftGSM, from.mBytesPerPacket = 65, from.mFramesPerPacket = 320;
    else from.mFormatID = kAudioFormatMPEGLayer3, from.mFramesPerPacket = rate >= 32000 ? 1152 : 576;
    Codec *codec = calloc(1, sizeof *codec);
    if (!codec) return NULL;
    codec->channels = channels, codec->from = from, codec->to = to;
    if (AudioConverterNew(&from, &to, &codec->converter)) return free(codec), NULL;
    return codec;
}

void codec_close(Codec *codec)
{
    if (!codec) return;
    AudioConverterDispose(codec->converter);
    free(codec);
}

void codec_reset(Codec *codec) /* AudioConverterReset leaves GSM's sound as it was */
{
    AudioConverterRef made;
    if (AudioConverterNew(&codec->from, &codec->to, &made)) return;
    AudioConverterDispose(codec->converter);
    codec->converter = made;
}

static OSStatus feed(AudioConverterRef converter, UInt32 *packets, AudioBufferList *data, AudioStreamPacketDescription **description, void *user)
{
    (void)converter;
    Codec *codec = user;
    if (!codec->packet) return *packets = 0, NO_MORE;
    *packets = 1;
    data->mBuffers[0].mData = (void *)(uintptr_t)codec->packet; /* only read */
    data->mBuffers[0].mDataByteSize = (UInt32)codec->bytes;
    data->mBuffers[0].mNumberChannels = codec->channels;
    codec->description = (AudioStreamPacketDescription){0, 0, (UInt32)codec->bytes};
    if (description) *description = &codec->description;
    codec->packet = NULL;
    return noErr;
}

int codec_decode(Codec *codec, const uint8_t *packet, size_t bytes, int16_t *out)
{
    AudioBufferList list = {1, {{codec->channels, CODEC_MOST_FRAMES * codec->channels * 2, out}}};
    UInt32 frames = CODEC_MOST_FRAMES;
    codec->packet = packet, codec->bytes = bytes;
    const OSStatus result = AudioConverterFillComplexBuffer(codec->converter, feed, codec, &frames, &list, NULL);
    codec->packet = NULL;
    return result && result != NO_MORE ? -1 : (int)frames;
}
