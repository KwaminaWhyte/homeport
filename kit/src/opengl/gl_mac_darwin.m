// Apple's OpenGL, without a window, and the way of its pictures to one. The framework is deprecated, so nothing links with it: a
// macOS that has lost it still starts every game. OpenGL draws into an IOSurface, and Metal scales that into the window's layer.
#define GL_SILENCE_DEPRECATION
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <OpenGL/CGLIOSurface.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#include "gl_mac.h"

#define CGL_FUNCTIONS(X) X(CGLChoosePixelFormat) X(CGLDestroyPixelFormat) X(CGLCreateContext) X(CGLDestroyContext) X(CGLSetCurrentContext) \
    X(CGLGetCurrentContext) X(CGLCopyContext) X(CGLTexImageIOSurface2D)
#define DECLARE(name) __typeof__(&name) name;
static struct { CGL_FUNCTIONS(DECLARE) } cgl;
static void *framework;

bool kit_gl_mac_start(void)
{
    static bool tried, there;
    if (tried) return there;
    tried = true;
    const char *other = getenv("KIT_OPENGL"); // for the tests: a place where there is none
    framework = dlopen(other ? other : "/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY | RTLD_LOCAL);
    if (!framework) return false;
    there = true;
#define FIND(name) there &= (cgl.name = (__typeof__(cgl.name))dlsym(framework, #name)) != NULL;
    CGL_FUNCTIONS(FIND)
    return there;
}

void *kit_gl_mac_function(const char *name) { return kit_gl_mac_start() ? dlsym(framework, name) : NULL; }

void *kit_gl_mac_create(bool core, void *share)
{
    if (!kit_gl_mac_start()) return NULL;
    CGLPixelFormatAttribute wanted[] = {kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)(core ? kCGLOGLPVersion_GL4_Core : kCGLOGLPVersion_Legacy),
                                        kCGLPFAAccelerated, kCGLPFAAllowOfflineRenderers, 0};
    CGLPixelFormatObj format = NULL;
    CGLContextObj context = NULL;
    GLint count = 0;
    if (cgl.CGLChoosePixelFormat(wanted, &format, &count) || !format) {
        wanted[2] = kCGLPFAAllowOfflineRenderers, wanted[3] = 0; // a Mac without a graphics chip, such as a virtual one
        if (cgl.CGLChoosePixelFormat(wanted, &format, &count) || !format) return NULL;
    }
    if (cgl.CGLCreateContext(format, share, &context)) context = NULL;
    cgl.CGLDestroyPixelFormat(format);
    return context;
}

void kit_gl_mac_destroy(void *context) { if (context) cgl.CGLDestroyContext(context); }
bool kit_gl_mac_copy(void *from, void *to, unsigned mask) { return !cgl.CGLCopyContext(from, to, mask); }
void kit_gl_mac_current(void *context) { cgl.CGLSetCurrentContext(context); }

@interface KitSurface : NSObject
@property(nonatomic) IOSurfaceRef memory;
@property(nonatomic) int width, height;
@property(nonatomic) id<MTLTexture> texture;
@end
@implementation KitSurface
- (void)dealloc { if (_memory) CFRelease(_memory); }
@end

static struct {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLRenderPipelineState> draw;
    id<MTLSamplerState> samplers[2];
} metal;

// A rectangle over the whole viewport. OpenGL's first row is the lowest, and so is the lowest here.
static NSString *const SHADERS = @"#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "struct Corner { float4 at [[position]]; float2 place; };\n"
    "vertex Corner corner(uint n [[vertex_id]]) { float2 p(n & 1, n >> 1); return {float4(p * 2 - 1, 0, 1), p}; }\n"
    "struct Levels { uint on; float value[768]; };\n"
    "fragment float4 shade(Corner in [[stage_in]], texture2d<float> picture [[texture(0)]], sampler how [[sampler(0)]], constant Levels &levels [[buffer(0)]])\n"
    "{\n"
    "    float3 c = picture.sample(how, in.place).rgb;\n"
    "    if (levels.on) { uint3 i = uint3(c * 255 + 0.5); c = float3(levels.value[i.r], levels.value[256 + i.g], levels.value[512 + i.b]); }\n"
    "    return float4(c, 1);\n"
    "}\n";
typedef struct Levels { uint32_t on; float value[768]; } Levels;

static bool start_metal(void)
{
    static bool tried;
    if (tried) return metal.draw != nil;
    tried = true;
    NSError *error = nil;
    metal.device = MTLCreateSystemDefaultDevice();
    metal.queue = [metal.device newCommandQueue];
    id<MTLLibrary> library = [metal.device newLibraryWithSource:SHADERS options:nil error:&error];
    MTLRenderPipelineDescriptor *all = [MTLRenderPipelineDescriptor new];
    all.vertexFunction = [library newFunctionWithName:@"corner"];
    all.fragmentFunction = [library newFunctionWithName:@"shade"];
    all.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    if (library) metal.draw = [metal.device newRenderPipelineStateWithDescriptor:all error:&error];
    for (int smooth = 0; smooth < 2; ++smooth) {
        MTLSamplerDescriptor *how = [MTLSamplerDescriptor new];
        how.minFilter = how.magFilter = smooth ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        metal.samplers[smooth] = [metal.device newSamplerStateWithDescriptor:how];
    }
    if (!metal.draw) fprintf(stderr, "opengl: no Metal: %s\n", error.localizedDescription.UTF8String);
    return metal.draw != nil;
}

void *kit_gl_mac_surface(int width, int height)
{
    KitSurface *surface = [KitSurface new];
    surface.width = width, surface.height = height;
    surface.memory = IOSurfaceCreate((__bridge CFDictionaryRef)@{(__bridge id)kIOSurfaceWidth: @(width), (__bridge id)kIOSurfaceHeight: @(height),
        (__bridge id)kIOSurfaceBytesPerElement: @4, (__bridge id)kIOSurfacePixelFormat: @((unsigned)'BGRA')});
    if (!surface.memory) return NULL;
    if (start_metal()) {
        MTLTextureDescriptor *about = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:(NSUInteger)width
                                                                                        height:(NSUInteger)height mipmapped:NO];
        about.usage = MTLTextureUsageShaderRead;
        surface.texture = [metal.device newTextureWithDescriptor:about iosurface:surface.memory plane:0];
    }
    return (void *)CFBridgingRetain(surface);
}
void kit_gl_mac_surface_done(void *surface) { if (surface) CFRelease(surface); }

bool kit_gl_mac_attach(void *place)
{
    KitSurface *surface = (__bridge KitSurface *)place;
    return !cgl.CGLTexImageIOSurface2D(cgl.CGLGetCurrentContext(), GL_TEXTURE_RECTANGLE_ARB, GL_RGBA8, surface.width, surface.height, GL_BGRA,
                                       GL_UNSIGNED_INT_8_8_8_8_REV, surface.memory, 0);
}

static id<MTLCommandBuffer> draw(KitSurface *surface, id<MTLTexture> to, const int area[4], bool smooth, const float *levels)
{
    Levels table = {.on = levels != NULL};
    if (levels) memcpy(table.value, levels, sizeof table.value);
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = to;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
    id<MTLCommandBuffer> work = [metal.queue commandBuffer];
    id<MTLRenderCommandEncoder> all = [work renderCommandEncoderWithDescriptor:pass];
    [all setRenderPipelineState:metal.draw];
    [all setViewport:(MTLViewport){area[0], area[1], area[2] - area[0], area[3] - area[1], 0, 1}];
    [all setFragmentTexture:surface.texture atIndex:0];
    [all setFragmentSamplerState:metal.samplers[smooth] atIndex:0];
    [all setFragmentBytes:&table length:sizeof table atIndex:0];
    [all drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    [all endEncoding];
    return work;
}

void kit_gl_mac_show(void *place, void *from, int width, int height, const int area[4], bool smooth, const float *levels, bool wait)
{
    @autoreleasepool {
        CAMetalLayer *layer = (__bridge CAMetalLayer *)place;
        KitSurface *surface = (__bridge KitSurface *)from;
        if (!surface.texture || width <= 0 || height <= 0 || area[2] <= area[0] || area[3] <= area[1]) return;
        if (layer.device != metal.device) layer.device = metal.device, layer.pixelFormat = MTLPixelFormatBGRA8Unorm, layer.opaque = YES;
        if (layer.displaySyncEnabled != wait) layer.displaySyncEnabled = wait;
        if (layer.drawableSize.width != width || layer.drawableSize.height != height) layer.drawableSize = CGSizeMake(width, height);
        id<CAMetalDrawable> next = [layer nextDrawable];
        if (!next) return;
        id<MTLCommandBuffer> work = draw(surface, next.texture, area, smooth, levels);
        [work presentDrawable:next];
        [work commit];
    }
}

bool kit_gl_mac_picture(void *from, int width, int height, const float *levels, uint32_t *out)
{
    @autoreleasepool {
        KitSurface *surface = (__bridge KitSurface *)from;
        if (!surface.texture) return false;
        MTLTextureDescriptor *about = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:(NSUInteger)width
                                                                                        height:(NSUInteger)height mipmapped:NO];
        about.usage = MTLTextureUsageRenderTarget;
        about.storageMode = MTLStorageModeShared;
        id<MTLTexture> to = [metal.device newTextureWithDescriptor:about];
        id<MTLCommandBuffer> work = draw(surface, to, (const int[]){0, 0, width, height}, false, levels);
        [work commit];
        [work waitUntilCompleted];
        if (work.status != MTLCommandBufferStatusCompleted) return false;
        [to getBytes:out bytesPerRow:(NSUInteger)width * 4 fromRegion:MTLRegionMake2D(0, 0, (NSUInteger)width, (NSUInteger)height) mipmapLevel:0];
        return true;
    }
}
