// Films read by macOS: MPEG-1, MPEG-4, QuickTime and whatever else AVFoundation opens. Pictures and sound have a reader each,
// so that neither waits for the other. film_avi_darwin.m reads the AVI files that it does not open.
#import <AVFoundation/AVFoundation.h>
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include "film.h"
#include "film_avi.h"

@interface FilmReader : NSObject {
@public
    AVURLAsset *asset;
    AVAssetTrack *seen, *heard;
    AVAssetReader *pictures, *sounds;
    AVAssetReaderOutput *picture_output, *sound_output;
    CVPixelBufferRef now, next;
    double next_time;
    CMSampleBufferRef sound;
    size_t sound_used;
    NSString *alias; // see readable_name
    FilmAvi *avi;    // in place of the two readers
    BOOL planes;     // pictures as NV12
}
@end

@implementation FilmReader

- (CVPixelBufferRef)readPicture CF_RETURNS_RETAINED
{
    if (avi) return [avi nextPicture:&next_time];
    for (;;) {
        CMSampleBufferRef sample = [picture_output copyNextSampleBuffer];
        if (!sample) return NULL;
        CVPixelBufferRef buffer = (CVPixelBufferRef)CVPixelBufferRetain(CMSampleBufferGetImageBuffer(sample));
        next_time = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample));
        CFRelease(sample);
        if (buffer) return buffer;
    }
}

- (void)drop
{
    if (now) CVPixelBufferUnlockBaseAddress(now, kCVPixelBufferLock_ReadOnly), CVPixelBufferRelease(now);
    if (next) CVPixelBufferRelease(next);
    if (sound) CFRelease(sound);
    now = next = NULL, sound = NULL, sound_used = 0;
    [pictures cancelReading], [sounds cancelReading];
    pictures = sounds = nil, picture_output = sound_output = nil;
}

- (AVAssetReader *)readerFor:(AVAssetTrack *)track settings:(NSDictionary *)settings from:(double)seconds output:(AVAssetReaderOutput *__strong *)output
{
    if (!track) return nil;
    AVAssetReader *reader = [AVAssetReader assetReaderWithAsset:asset error:nil];
    AVAssetReaderTrackOutput *track_output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:settings];
    if (![reader canAddOutput:track_output]) return nil;
    [reader addOutput:track_output];
    if (seconds > 0) reader.timeRange = CMTimeRangeMake(CMTimeMakeWithSeconds(seconds, 90000), kCMTimePositiveInfinity);
    if (![reader startReading]) return nil;
    *output = track_output;
    return reader;
}

- (BOOL)startAt:(double)seconds
{
    [self drop];
    if (avi) return [avi startAt:seconds], next = [self readPicture], next != NULL;
    pictures = [self readerFor:seen settings:@{(id)kCVPixelBufferPixelFormatTypeKey: @(planes ? kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange : kCVPixelFormatType_32BGRA)} from:seconds output:&picture_output];
    sounds = [self readerFor:heard settings:@{AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @(FILM_RATE), AVNumberOfChannelsKey: @(FILM_CHANNELS),
                                              AVLinearPCMBitDepthKey: @16, AVLinearPCMIsFloatKey: @NO, AVLinearPCMIsBigEndianKey: @NO, AVLinearPCMIsNonInterleaved: @NO}
                         from:seconds output:&sound_output];
    if (pictures) next = [self readPicture];
    return next || sounds;
}

- (void)dealloc
{
    [self drop];
    if (alias) unlink(alias.fileSystemRepresentation);
}

@end

// macOS tells the kind of a film by the end of its name, and games give theirs names of their own. A film that begins as an MPEG
// stream and is not called one is opened by a link with a name that says so, which goes with the reader.
static NSString *readable_name(const char *path, NSString *__strong *alias)
{
    static const unsigned char program_stream[] = {0, 0, 1, 0xba}, picture_stream[] = {0, 0, 1, 0xb3};
    unsigned char start[4] = {0};
    NSString *name = @(path), *kind = name.pathExtension.lowercaseString;
    FILE *file = fopen(path, "rb");
    size_t got = file ? fread(start, 1, sizeof start, file) : 0;
    if (file) fclose(file);
    if (got < sizeof start || (memcmp(start, program_stream, 4) && memcmp(start, picture_stream, 4))) return name;
    if ([@[@"mpg", @"mpeg", @"m1v", @"m2v", @"vob"] containsObject:kind]) return name;
    NSString *link = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"film-%@.mpg", NSUUID.UUID.UUIDString]];
    char whole[PATH_MAX]; // the link is in another folder
    if (!realpath(path, whole) || symlink(whole, link.fileSystemRepresentation)) return name;
    return *alias = link;
}

static FilmReader *reader_of(Film *film) { return (__bridge FilmReader *)(void *)film; }

Film *film_open(const char *path, FilmFacts *facts)
{
    @autoreleasepool {
        FilmReader *reader = [FilmReader new];
        reader->avi = [[FilmAvi alloc] initWithPath:path facts:facts];
        if (reader->avi) return [reader startAt:0] ? (Film *)(void *)CFBridgingRetain(reader) : NULL;
        reader->asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:readable_name(path, &reader->alias)] options:nil];
        // Asked for in the background and waited for here, as a program that opens a film waits too.
        dispatch_semaphore_t loaded = dispatch_semaphore_create(0);
        __block NSArray<AVAssetTrack *> *seen = nil, *heard = nil;
        [reader->asset loadTracksWithMediaType:AVMediaTypeVideo completionHandler:^(NSArray<AVAssetTrack *> *tracks, NSError *error) {
            (void)error, seen = tracks, dispatch_semaphore_signal(loaded);
        }];
        [reader->asset loadTracksWithMediaType:AVMediaTypeAudio completionHandler:^(NSArray<AVAssetTrack *> *tracks, NSError *error) {
            (void)error, heard = tracks, dispatch_semaphore_signal(loaded);
        }];
        dispatch_semaphore_wait(loaded, DISPATCH_TIME_FOREVER), dispatch_semaphore_wait(loaded, DISPATCH_TIME_FOREVER);
        reader->seen = seen.firstObject, reader->heard = heard.firstObject;
        if ((!reader->seen && !reader->heard) || ![reader startAt:0]) return NULL;
        *facts = (FilmFacts){.picture = reader->next != NULL, .sound = reader->sounds != nil};
        if (reader->next) facts->width = (int)CVPixelBufferGetWidth(reader->next), facts->height = (int)CVPixelBufferGetHeight(reader->next);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations" // these are loaded with the tracks
        facts->seconds = CMTimeGetSeconds(reader->asset.duration);
        facts->picture_seconds = reader->seen.nominalFrameRate > 0 ? 1 / (double)reader->seen.nominalFrameRate : 0;
        CMFormatDescriptionRef form = (__bridge CMFormatDescriptionRef)reader->seen.formatDescriptions.firstObject;
#pragma clang diagnostic pop
        if (form) {
            CFTypeRef matrix = CMFormatDescriptionGetExtension(form, kCMFormatDescriptionExtension_YCbCrMatrix);
            facts->picture_kind = CFSwapInt32HostToBig(CMFormatDescriptionGetMediaSubType(form));
            facts->old_colors = matrix ? CFEqual(matrix, kCMFormatDescriptionYCbCrMatrix_ITU_R_601_4) : facts->height < 720;
        }
        if (!(facts->seconds > 0)) facts->seconds = 0;
        return (Film *)(void *)CFBridgingRetain(reader);
    }
}

void film_close(Film *film)
{
    if (film) CFRelease((CFTypeRef)(void *)film);
}

bool film_seek(Film *film, double seconds)
{
    @autoreleasepool { return [reader_of(film) startAt:seconds]; }
}

bool film_in_planes(Film *film)
{
    @autoreleasepool {
        FilmReader *reader = reader_of(film);
        if (reader->avi || !reader->seen) return false;
        reader->planes = YES;
        return [reader startAt:0] && reader->next && CVPixelBufferGetPlaneCount(reader->next) == 2;
    }
}

bool film_picture(Film *film, double seconds, FilmPicture *out)
{
    @autoreleasepool {
        FilmReader *reader = reader_of(film);
        bool newer = false;
        while (reader->next && reader->next_time <= seconds) {
            if (reader->now) CVPixelBufferUnlockBaseAddress(reader->now, kCVPixelBufferLock_ReadOnly), CVPixelBufferRelease(reader->now);
            reader->now = reader->next, newer = true;
            CVPixelBufferLockBaseAddress(reader->now, kCVPixelBufferLock_ReadOnly);
            reader->next = [reader readPicture];
        }
        if (reader->now && CVPixelBufferGetPlaneCount(reader->now) == 2) {
            *out = (FilmPicture){CVPixelBufferGetBaseAddressOfPlane(reader->now, 0), (int)CVPixelBufferGetWidth(reader->now),
                                 (int)CVPixelBufferGetHeight(reader->now), (int)CVPixelBufferGetBytesPerRowOfPlane(reader->now, 0),
                                 CVPixelBufferGetBaseAddressOfPlane(reader->now, 1), (int)CVPixelBufferGetBytesPerRowOfPlane(reader->now, 1)};
        } else if (reader->now) {
            *out = (FilmPicture){CVPixelBufferGetBaseAddress(reader->now), (int)CVPixelBufferGetWidth(reader->now),
                                 (int)CVPixelBufferGetHeight(reader->now), (int)CVPixelBufferGetBytesPerRow(reader->now), NULL, 0};
        }
        return newer;
    }
}

double film_next_picture(Film *film)
{
    FilmReader *reader = reader_of(film);
    return reader->next ? reader->next_time : -1;
}

size_t film_sound(Film *film, void *out, size_t size)
{
    @autoreleasepool {
        FilmReader *reader = reader_of(film);
        if (reader->avi) return [reader->avi sound:out size:size];
        size_t done = 0;
        while (done < size) {
            if (!reader->sound) reader->sound = [reader->sound_output copyNextSampleBuffer], reader->sound_used = 0;
            if (!reader->sound) break;
            CMBlockBufferRef block = CMSampleBufferGetDataBuffer(reader->sound);
            size_t length = block ? CMBlockBufferGetDataLength(block) : 0, part = MIN(length - reader->sound_used, size - done);
            if (part) CMBlockBufferCopyDataBytes(block, reader->sound_used, part, (char *)out + done);
            reader->sound_used += part, done += part;
            if (reader->sound_used >= length) CFRelease(reader->sound), reader->sound = NULL;
        }
        return done;
    }
}

void film_show(void *window, const FilmPicture *picture, double left, double top, double width, double height)
{
    static CALayer *layer;
    if (!picture && !layer) return;
    CGImageRef image = NULL;
    if (picture) {
        CFDataRef data = CFDataCreate(NULL, picture->pixels, (CFIndex)picture->stride * picture->height);
        CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
        CGColorSpaceRef colors = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        image = CGImageCreate((size_t)picture->width, (size_t)picture->height, 8, 32, (size_t)picture->stride, colors,
                              kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaNoneSkipFirst, provider, NULL, true, kCGRenderingIntentDefault);
        CGColorSpaceRelease(colors), CGDataProviderRelease(provider), CFRelease(data);
    }
    void (^show)(void) = ^{
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        NSView *view = ((__bridge NSWindow *)window).contentView;
        if (!image || !view) [layer removeFromSuperlayer], layer = nil;
        else {
            view.wantsLayer = YES;
            if (!layer) layer = [CALayer layer], layer.backgroundColor = CGColorGetConstantColor(kCGColorBlack), layer.zPosition = 1000;
            if (layer.superlayer != view.layer) [view.layer addSublayer:layer];
            CGSize all = view.layer.bounds.size;
            double y = view.layer.geometryFlipped ? top : 1 - top - height;
            layer.frame = CGRectMake(left * all.width, y * all.height, width * all.width, height * all.height);
            layer.contents = (__bridge id)image;
        }
        [CATransaction commit];
        CGImageRelease(image);
    };
    if (NSThread.isMainThread) show();
    else dispatch_async(dispatch_get_main_queue(), show);
}
