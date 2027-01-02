// The panel with the numbers: a view of its own above the views of SDL, Metal and the game, as the label in rate_label_darwin.m. The
// main thread only puts it there. The pictures in it are drawn and handed to the Mac's window server by the thread of the numbers,
// so that a game is not held up by it, nor the panel by a game that does not come round to its messages.
#import <AppKit/AppKit.h>
#import <IOSurface/IOSurfaceRef.h>
#import <QuartzCore/QuartzCore.h>

#include "panel.h"

#include <pthread.h>

enum { COLUMN = 272, GAP = 28, EDGE = 16, AWAY = 8, GRAPH = 64, GRAPH_AT = 46, LINE = 17, BETWEEN = 16, PLOT = COLUMN - 36 /* the rest of the graph is for its marks */ };
#define GREY(part) [NSColor colorWithWhite:1 alpha:part]
#define COLOUR(rgb) [NSColor colorWithSRGBRed:((rgb) >> 16) / 255.0 green:((rgb) >> 8 & 255) / 255.0 blue:((rgb) & 255) / 255.0 alpha:1]

@interface KitPanel : NSView
@end
@implementation KitPanel
- (NSView *)hitTest:(NSPoint)point { (void)point; return nil; }
- (BOOL)isFlipped { return YES; }
@end

static KitPanel *panel;
static CALayer *body, *graph;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct { CGSize size; CGFloat scale; bool on; } room;

// -- Words, bars and arcs -----------------------------------------------------

typedef struct { bool draws; CGFloat x, y; } Pen; // from the top left. Without `draws` it only finds out how far down it gets

static NSFont *font(CGFloat size, bool heavy) // kept, as finding one takes longer than writing with it
{
    static NSFont *kept[40][2];
    NSFont *__strong *const one = &kept[(int)size % 40][heavy];
    if (!*one) *one = [NSFont monospacedDigitSystemFontOfSize:size weight:heavy ? NSFontWeightSemibold : NSFontWeightRegular];
    return *one;
}

static CGFloat words(Pen *p, NSString *text, CGFloat x, CGFloat y, CGFloat size, bool heavy, NSColor *colour, int side) // side: 0 from x on, 1 up to x, 2 around it
{
    if (!p->draws || !text.length) return 0;
    NSAttributedString *out = [[NSAttributedString alloc] initWithString:text attributes:@{NSFontAttributeName: font(size, heavy), NSForegroundColorAttributeName: colour}];
    const CGFloat across = ceil(out.size.width);
    [out drawAtPoint:NSMakePoint(p->x + x - (side == 1 ? across : side == 2 ? across / 2 : 0), p->y + y)];
    return across;
}

static void block(Pen *p, CGFloat x, CGFloat y, CGFloat width, CGFloat height, CGFloat round, NSColor *colour)
{
    if (!p->draws || width <= 0) return;
    [colour setFill];
    round = MIN(round, MIN(width, height) / 2);
    [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(p->x + x, p->y + y, width, height) xRadius:round yRadius:round] fill];
}

static void line(Pen *p, NSString *name, NSString *value, NSColor *colour)
{
    words(p, name, 0, 0, 11, false, GREY(0.6), 0);
    words(p, value, COLUMN, 0, 11, true, colour ?: GREY(0.95), 1);
    p->y += LINE;
}

static NSString *size_words(int across, int down) { return across > 0 && down > 0 ? [NSString stringWithFormat:@"%d x %d", across, down] : @"-"; }

static void title(Pen *p, NSString *name, NSString *more, NSColor *colour)
{
    block(p, 0, 2, 3, 12, 1, colour);
    words(p, name, 9, 0, 12, true, colour, 0);
    words(p, more, COLUMN, 1, 11, false, GREY(0.6), 1);
    p->y += 24;
}

static void gauge(Pen *p, CGFloat x, float share, NSString *name, NSColor *colour)
{
    if (!p->draws) return;
    const NSPoint middle = NSMakePoint(p->x + x + 24, p->y + 24);
    for (int i = 0; i < 2; ++i) {
        const CGFloat part = i ? MAX(MIN(share, 1), 0) : 1;
        if (part <= 0) continue;
        NSBezierPath *arc = [NSBezierPath bezierPath];
        [arc appendBezierPathWithArcWithCenter:middle radius:20 startAngle:135 endAngle:135 + 270 * part clockwise:NO]; // downwards is positive here
        arc.lineWidth = 5, arc.lineCapStyle = NSLineCapStyleRound;
        [i ? colour : GREY(0.14) setStroke];
        [arc stroke];
    }
    words(p, share < 0 ? @"-" : [NSString stringWithFormat:@"%.0f%%", share * 100], x + 24, 16, 11, true, GREY(0.95), 2);
    words(p, name, x + 24, 41, 10, false, GREY(0.6), 2);
}

typedef struct { int64_t size; NSColor *colour; } Part;
static void bar(Pen *p, int64_t all, const Part *parts, int count)
{
    block(p, 0, 0, COLUMN, 8, 2, GREY(0.14));
    CGFloat x = 0;
    for (int i = 0; i < count && all > 0; ++i) {
        const CGFloat wide = MIN((CGFloat)MAX(parts[i].size, 0) / (CGFloat)all * COLUMN, COLUMN - x);
        block(p, x, 0, wide - (wide > 2 ? 1 : 0), 8, 2, parts[i].colour);
        x += wide;
    }
    p->y += 13;
}

static void legend(Pen *p, CGFloat x, CGFloat right, NSString *name, NSString *value, NSColor *colour)
{
    block(p, x, 4, 6, 6, 3, colour);
    words(p, name, x + 11, 0, 11, false, GREY(0.6), 0);
    words(p, value, right, 0, 11, true, GREY(0.95), 1);
}

static NSString *bytes(int64_t size)
{
    if (size < 0) return @"-";
    return size >= 1 << 30 ? [NSString stringWithFormat:@"%.1f GB", (double)size / (1 << 30)] : [NSString stringWithFormat:@"%lld MB", (long long)size >> 20];
}
static NSString *speed(double each_second) { return each_second < 0 ? @"-" : each_second < 50000 ? @"idle" : [NSString stringWithFormat:@"%.1f MB/s", each_second / 1e6]; }
static NSString *count_of(uint64_t count)
{
    NSMutableString *out = [NSMutableString stringWithFormat:@"%llu", (unsigned long long)count];
    for (NSInteger at = (NSInteger)out.length - 3; at > 0; at -= 3) [out insertString:@"," atIndex:(NSUInteger)at];
    return out;
}
static NSString *tenth(double value) { return value > 0 ? [NSString stringWithFormat:@"%.1f", value] : @"-"; }
static NSString *whole(double value) { return value > 0 ? [NSString stringWithFormat:@"%.0f", value] : @"-"; }

// -- The parts of the panel ---------------------------------------------------

#define BLUE COLOUR(0x38bdf8)
#define INDIGO COLOUR(0x818cf8)
#define AMBER COLOUR(0xfbbf24)
#define VIOLET COLOUR(0xa78bfa)
#define PINK COLOUR(0xf472b6)
#define TEAL COLOUR(0x2dd4bf)

static void pictures(Pen *p, const KitNumbers *n)
{
    static NSString *const reasons[] = {nil, @"Your limit", @"Display rate", @"GPU-bound", @"CPU-bound"};
    const KitFrames *f = &n->frames;
    const CGFloat wide = words(p, [NSString stringWithFormat:@"%.0f", f->rate], 0, -5, 32, true, NSColor.whiteColor, 0);
    words(p, @"FPS", wide + 6, 15, 12, true, BLUE, 0);
    words(p, f->now > 0 ? [NSString stringWithFormat:@"%.1f ms", f->now] : @"-", COLUMN, -1, 16, true, GREY(0.95), 1);
    CGFloat left = COLUMN;
    if (n->graphics_ms >= 0) left -= words(p, [NSString stringWithFormat:@"GPU %.1f ms", n->graphics_ms], COLUMN, 20, 11, false, GREY(0.7), 1) + 8;
    if (p->draws && reasons[n->held]) {
        const CGFloat across = ceil([reasons[n->held] sizeWithAttributes:@{NSFontAttributeName: font(10, true)}].width) + 14;
        block(p, left - across, 20, across, 15, 8, [INDIGO colorWithAlphaComponent:0.3]);
        words(p, reasons[n->held], left - across / 2, 21, 10, true, COLOUR(0xc7d2fe), 2);
    }
    p->y += GRAPH_AT + GRAPH + 10; // the graph has a layer of its own
    NSString *const values[] = {tenth(f->mean), whole(f->low1), whole(f->low01), tenth(f->least), tenth(f->most), tenth(f->late)};
    static NSString *const names[] = {@"Avg ms", @"1% low fps", @"0.1% low fps", @"Min ms", @"Max ms", @"99th pct ms"};
    for (int i = 0; i < 6; ++i) {
        words(p, values[i], i % 3 * 94, i / 3 * 33, 13, true, GREY(0.95), 0);
        words(p, names[i], i % 3 * 94, i / 3 * 33 + 16, 10, false, GREY(0.6), 0);
    }
    p->y += 64;
}

static void processor(Pen *p, const KitNumbers *n)
{
    title(p, @"CPU", @(n->processor), INDIGO);
    gauge(p, 0, n->game, @"Game", INDIGO);
    gauge(p, 58, n->whole, @"Mac", AMBER);
    const CGFloat from = 120, each = (COLUMN - from) / MAX(n->cores, 1);
    for (int i = 0; i < n->cores; ++i) {
        block(p, from + i * each, 2, each - 2, 46, 2, GREY(0.1));
        const CGFloat high = MAX(46 * MIN(n->core[i], 1), 1);
        block(p, from + i * each, 48 - high, each - 2, high, 2, [AMBER colorWithAlphaComponent:0.45 + 0.55 * MIN(n->core[i], 1)]);
    }
    p->y += 58;
    line(p, n->fast ? [NSString stringWithFormat:@"%d fast cores, %d efficient", n->fast, n->slow] : n->cores ? [NSString stringWithFormat:@"%d cores", n->cores] : @"",
        n->busiest < 0 ? nil : [NSString stringWithFormat:@"busiest thread %.0f%%", n->busiest * 100], GREY(0.7));
}

static void graphics(Pen *p, const KitNumbers *n)
{
    static NSString *const heats[] = {@"-", @"Normal", @"Warm", @"Hot", @"Critical"};
    title(p, @"GPU", n->graphics_cores ? [NSString stringWithFormat:@"%s, %d cores", n->graphics, n->graphics_cores] : @(n->graphics), VIOLET);
    gauge(p, 0, n->graphics_game, @"Game", VIOLET);
    gauge(p, 58, n->graphics_whole, @"Mac", AMBER);
    const CGFloat y = p->y;
    NSString *const names[] = {@"Game size", @"Shown at", @"Mac's heat"};
    NSString *const values[] = {size_words(n->told_across, n->told_down), size_words(n->across, n->down), heats[n->heat]};
    for (int i = 0; i < 3; ++i) {
        words(p, names[i], 120, i * LINE, 11, false, GREY(0.6), 0);
        words(p, values[i], COLUMN, i * LINE, 11, true, i == 2 && n->heat >= KIT_HEAT_HOT ? AMBER : GREY(0.95), 1);
    }
    p->y = y + 56;
}

static void memory(Pen *p, const KitNumbers *n)
{
    static NSString *const pressures[] = {@"-", @"Normal", @"High", @"-", @"Critical"};
    NSColor *const other = COLOUR(0x9d4b73);
    title(p, @"Memory", nil, PINK);
    // What a game uses counts parts that are compressed by their full size, so the two need not add up to what is in use.
    const int64_t game = MAX(n->memory_game, 0), others = MAX(n->memory_used - game, 0);
    words(p, @"RAM", 0, 0, 12, true, GREY(0.95), 0);
    words(p, [NSString stringWithFormat:@"%@ / %@", bytes(n->memory_used), bytes(n->memory)], COLUMN, 0, 11, false, GREY(0.7), 1);
    p->y += 18;
    bar(p, n->memory, (Part[]){{game, PINK}, {others, other}}, 2);
    legend(p, 0, 118, @"Game", bytes(n->memory_game), PINK);
    legend(p, 136, COLUMN, @"Other", n->memory_used < 0 || n->memory_game < 0 ? @"-" : bytes(others), other);
    p->y += LINE + 4;
    if (n->graphics_memory >= 0) {
        words(p, @"Graphics memory", 0, 0, 12, true, GREY(0.95), 0);
        words(p, [NSString stringWithFormat:@"%@ / %@", bytes(n->graphics_memory), bytes(n->graphics_most)], COLUMN, 0, 11, false, GREY(0.7), 1);
        p->y += 18;
        bar(p, n->graphics_most, (Part[]){{n->graphics_memory, TEAL}}, 1);
    }
    line(p, @"Swapped to disk", bytes(n->swap), nil);
    line(p, @"Memory pressure", pressures[n->pressure >= 0 && n->pressure <= 4 ? n->pressure : 0], n->pressure > 1 ? AMBER : nil);
}

static void loading(Pen *p, const KitNumbers *n)
{
    title(p, @"Loading", nil, PINK);
    line(p, @"Read from disk", speed(n->reads), n->reads < 50000 ? GREY(0.4) : nil);
    line(p, @"Written to disk", speed(n->writes), n->writes < 50000 ? GREY(0.4) : nil);
    line(p, @"Read since the start", bytes(n->read_all), nil);
}

static void direct3d(Pen *p, const KitNumbers *n)
{
    title(p, @"Direct3D", nil, GREY(0.75));
    line(p, @"Pipelines", [NSString stringWithFormat:@"%@ made, %@ to make", count_of(n->counts.pipelines), count_of(n->counts.making)], n->counts.making ? AMBER : nil);
    line(p, @"Draw calls a frame", count_of(n->counts.draws), nil);
    line(p, @"Render passes a frame", count_of(n->counts.passes), nil);
    if (n->counts.dispatches) line(p, @"Compute calls a frame", count_of(n->counts.dispatches), nil);
}

static void foot(Pen *p, const KitNumbers *n)
{
    words(p, [NSString stringWithFormat:@"frame %@, figures from the last %d seconds", count_of(n->frames.all), KIT_FRAMES_SECONDS], 0, 0, 10, false, GREY(0.4), 0);
    p->y += 13;
}

typedef void (*Section)(Pen *, const KitNumbers *);

// Draws what there is room for, from the most wanted on, and answers how large that is.
static CGSize arrange(const KitNumbers *n, CGSize space, bool draws)
{
    const Section all[2][4] = {{pictures, processor, graphics}, {memory, loading, n->counted ? direct3d : foot, n->counted ? foot : NULL}};
    const bool two = space.width >= 2 * (AWAY + EDGE) + 2 * COLUMN + GAP;
    const CGFloat most = space.height - 2 * AWAY - EDGE;
    CGFloat down = 0;
    Pen pen = {false, EDGE, EDGE};
    for (int column = 0; column < 2; ++column) {
        if (column && two) pen = (Pen){false, EDGE + COLUMN + GAP, EDGE};
        for (int i = 0; i < 4 && all[column][i]; ++i) {
            const CGFloat gap = pen.y > EDGE ? BETWEEN : 0;
            Pen next = {false, pen.x, pen.y + gap};
            all[column][i](&next, n);
            if (next.y > most) break;
            if (draws) all[column][i](&(Pen){true, pen.x, pen.y + gap}, n);
            pen = next, down = MAX(down, next.y);
        }
    }
    return CGSizeMake(2 * EDGE + COLUMN + (two ? GAP + COLUMN : 0), down + EDGE);
}

// -- The graph ----------------------------------------------------------------

static void draw_graph(const KitNumbers *n)
{
    float ms[PLOT];
    const int count = kit_frames_recent(ms, PLOT);
    Pen pen = {true, 0, 0}, *p = &pen;
    block(p, 0, 0, COLUMN, GRAPH, 5, GREY(0.07));
    float most = 0;
    for (int i = 0; i < count; ++i) most = MAX(most, ms[i]);
    float top = 10;
    while (top < most * 1.1f && top < 5000) top *= 2;
    CGFloat (^const height)(double) = ^(double value) { return (CGFloat)(GRAPH - 2 - MIN(value / top, 1) * (GRAPH - 6)); };
    if (count > 1) {
        NSBezierPath *path = [NSBezierPath bezierPath];
        const CGFloat from = PLOT - count;
        for (int i = 0; i < count; ++i) {
            const NSPoint at = NSMakePoint(from + i, height(ms[i]));
            if (i) [path lineToPoint:at]; else [path moveToPoint:at];
        }
        NSBezierPath *under = [path copy];
        [under lineToPoint:NSMakePoint(PLOT - 1, GRAPH)], [under lineToPoint:NSMakePoint(from, GRAPH)], [under closePath];
        [[BLUE colorWithAlphaComponent:0.18] setFill], [under fill];
        [BLUE setStroke], path.lineWidth = 1.2, path.lineJoinStyle = NSLineJoinStyleRound, [path stroke];
    }
    const struct { double at; NSString *name; NSColor *colour; } marks[] = {{n->refresh ? 1000.0 / n->refresh : 0, [NSString stringWithFormat:@"%d Hz", n->refresh], GREY(0.5)},
        {n->frames.low1 > 0 ? 1000 / n->frames.low1 : 0, @"1%", AMBER}};
    for (int i = 0; i < 2; ++i) {
        if (marks[i].at <= 0 || marks[i].at > top) continue;
        const CGFloat y = height(marks[i].at), dashes[] = {4, 4};
        NSBezierPath *mark = [NSBezierPath bezierPath];
        [mark moveToPoint:NSMakePoint(4, y)], [mark lineToPoint:NSMakePoint(PLOT - 1, y)];
        [mark setLineDash:dashes count:2 phase:0], mark.lineWidth = 0.8;
        [[marks[i].colour colorWithAlphaComponent:0.6] setStroke], [mark stroke];
        words(p, marks[i].name, COLUMN - 4, MAX(MIN(y - 7, GRAPH - 13), 0), 9, false, marks[i].colour, 1);
    }
    words(p, [NSString stringWithFormat:@"%.0f ms", top], 5, 2, 9, false, GREY(0.5), 0);
}

// -- Showing it ---------------------------------------------------------------

// Memory that the window server reads as it is: an ordinary picture is copied and converted each time, which took three times as long as
// drawing it. Three in turn, so that none is drawn on while it may still be shown.
typedef struct { IOSurfaceRef each[3]; int turn; } Surfaces;

static IOSurfaceRef surface_of(Surfaces *from, size_t across, size_t down, CGColorSpaceRef colours)
{
    from->turn = (from->turn + 1) % 3;
    IOSurfaceRef *const one = &from->each[from->turn];
    if (*one && IOSurfaceGetWidth(*one) == across && IOSurfaceGetHeight(*one) == down) return *one;
    if (*one) CFRelease(*one);
    *one = IOSurfaceCreate((__bridge CFDictionaryRef)@{(id)kIOSurfaceWidth: @(across), (id)kIOSurfaceHeight: @(down), (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @((uint32_t)'BGRA')});
    CFPropertyListRef name = CGColorSpaceCopyPropertyList(colours);
    if (*one && name) IOSurfaceSetValue(*one, kIOSurfaceColorSpace, name);
    if (name) CFRelease(name);
    return *one;
}

static id picture(Surfaces *from, CGSize size, CGFloat scale, void (^draw)(void))
{
    static CGColorSpaceRef colours;
    if (!colours) colours = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    const size_t across = (size_t)ceil(size.width * scale), down = (size_t)ceil(size.height * scale);
    IOSurfaceRef surface = surface_of(from, across, down, colours);
    if (!surface || IOSurfaceLock(surface, 0, NULL)) return nil;
    CGContextRef to = CGBitmapContextCreate(IOSurfaceGetBaseAddress(surface), across, down, 8, IOSurfaceGetBytesPerRow(surface), colours, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    if (to) {
        CGContextClearRect(to, CGRectMake(0, 0, across, down));
        CGContextTranslateCTM(to, 0, size.height * scale), CGContextScaleCTM(to, scale, -scale);
        NSGraphicsContext *before = NSGraphicsContext.currentContext;
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:to flipped:YES];
        draw();
        NSGraphicsContext.currentContext = before;
        CGContextRelease(to);
    }
    IOSurfaceUnlock(surface, 0, NULL);
    return to ? (__bridge id)surface : nil;
}

void kit_panel_draw(const KitNumbers *numbers, bool all)
{
    static Surfaces bodies, graphs;
    pthread_mutex_lock(&lock);
    const CGSize space = room.size;
    const CGFloat scale = room.scale;
    const bool on = room.on;
    pthread_mutex_unlock(&lock);
    if (!on) return;
    @autoreleasepool {
        CGSize size = CGSizeZero;
        id drawn = nil, line_drawn = nil;
        if (numbers) {
            if (all) size = arrange(numbers, space, false), drawn = picture(&bodies, size, scale, ^{ arrange(numbers, space, true); });
            line_drawn = picture(&graphs, CGSizeMake(COLUMN, GRAPH), scale, ^{ draw_graph(numbers); });
        }
        [CATransaction begin];
        CATransaction.disableActions = YES;
        if (drawn) body.frame = CGRectMake(AWAY, AWAY, size.width, size.height), body.contents = drawn, body.contentsScale = scale;
        if (line_drawn) graph.contents = line_drawn, graph.contentsScale = scale;
        body.hidden = !numbers; // nothing old from the last time it was open
        [CATransaction commit];
        [CATransaction flush]; // this thread has no run loop that would do it
    }
}

static void make_panel(void)
{
    panel = [KitPanel new];
    panel.accessibilityElement = NO; // numbers that change twice a second are only in the way of VoiceOver
    panel.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    CALayer *root = [CALayer layer];
    root.geometryFlipped = YES;
    panel.layer = root, panel.wantsLayer = YES;
    body = [CALayer layer], graph = [CALayer layer];
    body.backgroundColor = [NSColor colorWithSRGBRed:0.09 green:0.09 blue:0.11 alpha:0.82].CGColor;
    body.cornerRadius = 10;
    body.hidden = YES;
    graph.frame = CGRectMake(EDGE, EDGE + GRAPH_AT, COLUMN, GRAPH);
    [body addSublayer:graph];
    [root addSublayer:body];
}

bool kit_panel_show(SDL_Window *window, bool on)
{
    NSWindow *in = window ? (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL) : nil;
    NSView *content = in.contentView;
    const CGSize size = content.bounds.size;
    Pen first = {false, EDGE, EDGE};
    pictures(&first, &(KitNumbers){0});
    on = on && content && size.width >= 2 * (AWAY + EDGE) + COLUMN && size.height >= first.y + EDGE + 2 * AWAY;
    pthread_mutex_lock(&lock);
    room.on = on, room.size = size, room.scale = in ? in.backingScaleFactor : 1;
    pthread_mutex_unlock(&lock);
    if (!on) return [panel removeFromSuperview], false;
    @autoreleasepool {
        if (!panel) make_panel();
        // A game that turns to Direct3D or opens another window brings a new view, which would cover this one.
        if (panel.superview != content || content.subviews.lastObject != panel) panel.frame = content.bounds, [content addSubview:panel positioned:NSWindowAbove relativeTo:nil];
    }
    return true;
}
