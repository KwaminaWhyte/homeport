// AVI files whose pictures are MPEG-4 (XviD, DivX 4 and later), with or without sound. The file is taken apart here, and macOS
// decodes what is in it. Of MPEG-4 it knows the Simple Profile only: a film with B-frames or quarter pixels does not open.
// Microsoft's page "AVI RIFF File Reference" has the format.
#import "film_avi.h"
#import <AudioToolbox/AudioToolbox.h>
#import <VideoToolbox/VideoToolbox.h>

typedef struct Chunk { size_t at; uint32_t size; } Chunk; // of the pictures, in the order of the file

enum { MOST_CONFIG = 4096, AVI_FORMAT = 40, LARGEST = 16384 };

static uint32_t word(const uint8_t *at) { return (uint32_t)at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24; }
static bool is(const uint8_t *at, const char *name) { return !memcmp(at, name, 4); }

@implementation FilmAvi {
    NSData *file;
    NSMutableData *chunks, *wave;     // Chunk; the sound, as one file of its own
    NSData *picture_format, *config;  // BITMAPINFOHEADER and what is behind it; what a decoder has to know first
    uint32_t scale, rate;             // a picture takes scale / rate seconds
    int picture_stream, sound_stream, streams;
    size_t next;                      // of the chunks
    CMVideoFormatDescriptionRef description;
    VTDecompressionSessionRef decoder;
    CVPixelBufferRef decoded;
    AudioFileID sound_file;
    ExtAudioFileRef sound;
}

// -- The file

- (void)header:(const uint8_t *)at size:(size_t)size // of one stream: strh, then strf
{
    int stream = streams++;
    const uint8_t *head = NULL, *format = NULL;
    size_t head_size = 0, format_size = 0;
    for (size_t place = 0; place + 8 <= size;) {
        size_t part = word(at + place + 4);
        if (part > size - place - 8) part = size - place - 8;
        if (is(at + place, "strh")) head = at + place + 8, head_size = part;
        if (is(at + place, "strf")) format = at + place + 8, format_size = part;
        place += 8 + part + (part & 1);
    }
    if (!head || head_size < 28 || !format) return;
    if (is(head, "vids") && picture_stream < 0 && format_size >= AVI_FORMAT) {
        picture_stream = stream, scale = word(head + 20), rate = word(head + 24);
        picture_format = [NSData dataWithBytes:format length:format_size];
    } else if (is(head, "auds") && sound_stream < 0 && format_size >= 16) {
        sound_stream = stream;
        const uint32_t length = (uint32_t)format_size;
        if (format[0] == 0x55 && !format[1]) wave = [NSMutableData data]; // MP3, which is a file as it is
        else {
            wave = [NSMutableData dataWithBytes:"RIFF\0\0\0\0WAVEfmt " length:16];
            [wave appendBytes:&length length:4], [wave appendBytes:format length:format_size];
            if (length & 1) [wave increaseLengthBy:1];
            [wave appendBytes:"data\0\0\0\0" length:8];
        }
    }
}

// Everything of one list. Large files have several RIFF lists, and the pictures may be grouped in lists called rec.
- (void)list:(size_t)at end:(size_t)end depth:(int)depth
{
    const uint8_t *bytes = file.bytes;
    while (at + 8 <= end) {
        const uint8_t *name = bytes + at;
        size_t size = word(name + 4), start = at + 8;
        if (size > end - start) size = end - start; // a file that was cut off
        if ((is(name, "RIFF") || is(name, "LIST")) && size >= 4 && depth < 6) {
            if (is(bytes + start, "strl")) [self header:bytes + start + 4 size:size - 4];
            else [self list:start + 4 end:start + size depth:depth + 1];
        } else if (name[0] >= '0' && name[0] <= '9' && name[1] >= '0' && name[1] <= '9') {
            int stream = (name[0] - '0') * 10 + name[1] - '0';
            const Chunk chunk = {start, (uint32_t)size};
            if (stream == picture_stream && name[2] == 'd') [chunks appendBytes:&chunk length:sizeof chunk];
            if (stream == sound_stream && name[2] == 'w') [wave appendBytes:bytes + start length:size];
        }
        at = start + size + (size & 1);
    }
}

- (size_t)count { return chunks.length / sizeof(Chunk); }
- (Chunk)chunk:(size_t)which { return ((const Chunk *)chunks.bytes)[which]; }

// Where the first picture of a chunk starts: 00 00 01 b6. What comes before it, in the first one, sets up the decoder.
static size_t picture_start(const uint8_t *at, size_t size)
{
    for (size_t i = 0; i + 4 < size; ++i) if (!at[i] && !at[i + 1] && at[i + 2] == 1 && at[i + 3] == 0xb6) return i;
    return size;
}
- (BOOL)isWhole:(size_t)which // a picture that needs no other: its first two bits are 0
{
    Chunk chunk = [self chunk:which];
    const uint8_t *at = (const uint8_t *)file.bytes + chunk.at;
    size_t start = picture_start(at, chunk.size);
    return start < chunk.size && at[start + 4] >> 6 == 0;
}

// -- The pictures

static void take(void *film, void *frame, OSStatus status, VTDecodeInfoFlags flags, CVImageBufferRef image, CMTime at, CMTime length)
{
    (void)frame, (void)status, (void)flags, (void)at, (void)length;
    FilmAvi *self = (__bridge FilmAvi *)film;
    if (self->decoded) CVPixelBufferRelease(self->decoded);
    self->decoded = image ? CVPixelBufferRetain(image) : NULL;
}

// One part of an MPEG-4 elementary stream descriptor (ISO 14496-1): what it is, its length in four bytes, and the rest.
static NSData *descriptor(uint8_t kind, NSData *start, NSData *rest)
{
    NSUInteger size = start.length + rest.length;
    const uint8_t head[] = {kind, 0x80 | (size >> 21 & 0x7f), 0x80 | (size >> 14 & 0x7f), 0x80 | (size >> 7 & 0x7f), size & 0x7f};
    NSMutableData *all = [NSMutableData dataWithBytes:head length:sizeof head];
    [all appendData:start], [all appendData:rest];
    return all;
}

- (BOOL)makeDecoder
{
    const uint8_t *format = picture_format.bytes;
    int32_t width = (int32_t)word(format + 4), height = (int32_t)word(format + 8);
    static const uint8_t stream_start[] = {0, 0, 0}, version[4] = {0}, prediction[] = {2};
    uint8_t decoder_start[13] = {0x20, 0x11}; // MPEG-4 pictures
    NSMutableData *inside = [descriptor(5, config, NSData.data) mutableCopy];
    NSMutableData *stream = [descriptor(4, [NSData dataWithBytes:decoder_start length:sizeof decoder_start], inside) mutableCopy];
    [stream appendData:descriptor(6, [NSData dataWithBytes:prediction length:1], NSData.data)];
    NSMutableData *whole = [NSMutableData dataWithBytes:version length:sizeof version];
    [whole appendData:descriptor(3, [NSData dataWithBytes:stream_start length:sizeof stream_start], stream)];
    NSDictionary *more = @{(id)kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms: @{@"esds": whole}};
    if (width <= 0 || width > LARGEST || !height || abs(height) > LARGEST) return NO;
    if (CMVideoFormatDescriptionCreate(NULL, kCMVideoCodecType_MPEG4Video, width, abs(height), (__bridge CFDictionaryRef)more, &description)) return NO;
    VTDecompressionOutputCallbackRecord answer = {take, (__bridge void *)self};
    NSDictionary *wanted = @{(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)};
    return !VTDecompressionSessionCreate(NULL, description, NULL, (__bridge CFDictionaryRef)wanted, &answer, &decoder);
}

// Decodes one chunk into `decoded`. An empty one, or one that cannot be read, leaves NULL: the picture before it stays.
- (void)decode:(size_t)which
{
    if (decoded) CVPixelBufferRelease(decoded), decoded = NULL;
    Chunk chunk = [self chunk:which];
    if (!chunk.size) return;
    CMBlockBufferRef block = NULL;
    CMSampleBufferRef sample = NULL;
    const size_t size = chunk.size;
    void *bytes = (void *)((uintptr_t)file.bytes + chunk.at); // only read
    if (!CMBlockBufferCreateWithMemoryBlock(NULL, bytes, size, kCFAllocatorNull, NULL, 0, size, 0, &block)
        && !CMSampleBufferCreateReady(NULL, block, description, 1, 0, NULL, 1, &size, &sample))
        VTDecompressionSessionDecodeFrame(decoder, sample, 0, NULL, NULL); // it answers before it returns
    if (sample) CFRelease(sample);
    if (block) CFRelease(block);
}

- (CVPixelBufferRef)nextPicture:(double *)seconds CF_RETURNS_RETAINED
{
    while (next < self.count) {
        size_t which = next++;
        [self decode:which];
        if (!decoded) continue;
        *seconds = (double)which * scale / rate;
        CVPixelBufferRef picture = decoded;
        decoded = NULL;
        return picture;
    }
    return NULL;
}

- (void)startAt:(double)seconds
{
    size_t wanted = seconds > 0 ? (size_t)(seconds * rate / scale + 1e-6) : 0, from;
    if (wanted >= self.count) wanted = self.count - 1;
    for (from = wanted; from && ![self isWhole:from];) --from;
    for (next = from; next < wanted; ++next) [self decode:next]; // each needs the ones before it
    if (sound) ExtAudioFileSeek(sound, (SInt64)(seconds * [self soundRate]));
}

// -- The sound: macOS reads it as a file, which is in memory

- (double)soundRate
{
    AudioStreamBasicDescription kind = {0};
    UInt32 size = sizeof kind;
    ExtAudioFileGetProperty(sound, kExtAudioFileProperty_FileDataFormat, &size, &kind);
    return kind.mSampleRate;
}
static OSStatus read_wave(void *film, SInt64 from, UInt32 wanted, void *out, UInt32 *got)
{
    NSData *wave = ((__bridge FilmAvi *)film)->wave;
    SInt64 left = (SInt64)wave.length - from;
    *got = left <= 0 ? 0 : (UInt32)MIN((SInt64)wanted, left);
    if (*got) memcpy(out, (const uint8_t *)wave.bytes + from, *got);
    return noErr;
}
static SInt64 wave_size(void *film) { return (SInt64)((__bridge FilmAvi *)film)->wave.length; }

- (void)openSound
{
    if (!wave) return;
    uint8_t *start = wave.mutableBytes;
    bool plain = wave.length >= 4 && is(start, "RIFF");
    if (plain) { // now the lengths are known
        uint32_t whole = (uint32_t)wave.length - 8, header = 20 + word(start + 16), data = 0;
        header += header & 1, data = (uint32_t)wave.length - header - 8;
        memcpy(start + 4, &whole, 4), memcpy(start + header + 4, &data, 4);
    }
    if (AudioFileOpenWithCallbacks((__bridge void *)self, read_wave, NULL, wave_size, NULL, plain ? kAudioFileWAVEType : kAudioFileMP3Type, &sound_file)) return;
    const AudioStreamBasicDescription wanted = {FILM_RATE, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
                                                FILM_CHANNELS * 2, 1, FILM_CHANNELS * 2, FILM_CHANNELS, 16, 0};
    if (!ExtAudioFileWrapAudioFileID(sound_file, false, &sound) && !ExtAudioFileSetProperty(sound, kExtAudioFileProperty_ClientDataFormat, sizeof wanted, &wanted)) return;
    if (sound) ExtAudioFileDispose(sound);
    sound = NULL;
}

- (size_t)sound:(void *)out size:(size_t)size
{
    AudioBufferList list = {1, {{FILM_CHANNELS, (UInt32)size, out}}};
    UInt32 frames = (UInt32)(size / (FILM_CHANNELS * 2));
    if (!sound || ExtAudioFileRead(sound, &frames, &list)) return 0;
    return frames * FILM_CHANNELS * 2;
}

// --

- (instancetype)initWithPath:(const char *)path facts:(FilmFacts *)facts
{
    if (!(self = [super init])) return nil;
    picture_stream = sound_stream = -1;
    file = [NSData dataWithContentsOfFile:@(path) options:NSDataReadingMappedIfSafe error:nil];
    const uint8_t *bytes = file.bytes;
    if (file.length < 12 || !is(bytes, "RIFF") || !is(bytes + 8, "AVI ")) return nil;
    chunks = [NSMutableData data];
    [self list:0 end:file.length depth:0];
    if (!picture_format || !scale || !rate || !self.count) return nil;
    char kind[5] = {0};
    memcpy(kind, (const uint8_t *)picture_format.bytes + 16, 4);
    if (![@[@"XVID", @"DIVX", @"DX50", @"FMP4", @"MP4V"] containsObject:(@(kind) ?: @"").uppercaseString]) return nil;
    Chunk first = [self chunk:0];
    size_t before = picture_start(bytes + first.at, first.size);
    if (before && before < first.size) config = [file subdataWithRange:NSMakeRange(first.at, before)];
    else config = [picture_format subdataWithRange:NSMakeRange(AVI_FORMAT, picture_format.length - AVI_FORMAT)];
    if (!config.length || config.length > MOST_CONFIG || ![self makeDecoder]) return nil;
    [self openSound];
    const uint8_t *format = picture_format.bytes;
    *facts = (FilmFacts){(int)word(format + 4), abs((int)word(format + 8)), (double)self.count * scale / rate, (double)scale / rate, true, sound != NULL, 0, true};
    return self;
}

- (void)dealloc
{
    if (decoder) VTDecompressionSessionInvalidate(decoder), CFRelease(decoder);
    if (description) CFRelease(description);
    if (decoded) CVPixelBufferRelease(decoded);
    if (sound) ExtAudioFileDispose(sound);
    if (sound_file) AudioFileClose(sound_file);
}

@end
