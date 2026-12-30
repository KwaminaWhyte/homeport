// AVI files with MPEG-4 pictures, which macOS decodes but whose files it does not open. See film_avi_darwin.m.
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>

#include "film.h"

@interface FilmAvi : NSObject
- (instancetype)initWithPath:(const char *)path facts:(FilmFacts *)facts; // nil for any other file, or when macOS does not decode it
- (void)startAt:(double)seconds;
- (CVPixelBufferRef)nextPicture:(double *)seconds CF_RETURNS_RETAINED; // NULL after the last one
- (size_t)sound:(void *)out size:(size_t)size;
@end
