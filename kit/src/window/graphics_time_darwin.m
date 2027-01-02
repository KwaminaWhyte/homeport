// How long the graphics chip has worked for this program, by the times that Metal keeps of each command buffer. Direct3D through
// MoltenVK, the kit's Direct3D 12, OpenGL and SDL all end in Metal inside this program, so one place sees them all: `commit`.
// macOS also counts this itself (AppUsage in the IORegistry), but it loses a tenth to a third of the work, a different part each time.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>

#include "numbers.h"

#include <pthread.h>
#include <stdatomic.h>

static atomic_bool on;
static void (*commit)(id, SEL);
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static double worked, until; // in seconds; `until` is the end of the last work that is in the sum

// Work of two queues can lie over each other, and is counted once.
static void note(double from, double to)
{
    pthread_mutex_lock(&lock);
    if (to > until) worked += to - MAX(from, until), until = to;
    pthread_mutex_unlock(&lock);
}

static void commit_and_note(id<MTLCommandBuffer> self, SEL name)
{
    if (on) [self addCompletedHandler:^(id<MTLCommandBuffer> done) { if (done.GPUStartTime > 0) note(done.GPUStartTime, done.GPUEndTime); }];
    commit(self, name);
}

// Nothing is changed in a program that never opens the panel. Afterwards `commit` stays ours, and asks for nothing while the panel is closed.
static bool stand_in(void)
{
    static bool tried;
    if (tried) return commit;
    tried = true;
    id<MTLCommandBuffer> one = [[MTLCreateSystemDefaultDevice() newCommandQueue] commandBuffer];
    Method method = one ? class_getInstanceMethod(object_getClass(one), @selector(commit)) : NULL;
    if (!method) return false;
    commit = (void (*)(id, SEL))method_getImplementation(method); // before the other one can be called
    atomic_thread_fence(memory_order_seq_cst);
    method_setImplementation(method, (IMP)commit_and_note);
    return true;
}

int64_t kit_graphics_worked(bool go_on)
{
    @autoreleasepool {
        if (go_on && !stand_in()) return -1;
    }
    on = go_on;
    pthread_mutex_lock(&lock);
    const double sum = worked;
    pthread_mutex_unlock(&lock);
    return (int64_t)(sum * 1e9);
}
