// What macOS says about this program, held against work that the test does itself: a thread that never rests, memory that is taken,
// a file that is read, and drawing whose time Metal tells too. Nothing here can be exact on a Mac that does other things as well.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "../../kit/src/window/numbers.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); tell(&n); return 1; } } while (0)

static atomic_bool enough;
static void *work(void *unused) { while (!enough) {} return unused; }

static void tell(const KitNumbers *n)
{
    printf("%s, %d cores (%d and %d): game %.3f, all %.3f, busiest %.3f\n%s, %d cores: game %.3f, all %.3f, %.3f ms; %lld of %lld MB\n"
           "memory %lld of %lld MB, game %lld, swap %lld, pressure %d, heat %d; read %lld MB, %.1f MB/s\n", n->processor, n->cores, n->fast, n->slow, n->game, n->whole,
        n->busiest, n->graphics, n->graphics_cores, n->graphics_game, n->graphics_whole, n->graphics_ms, n->graphics_memory >> 20, n->graphics_most >> 20,
        n->memory_used >> 20, n->memory >> 20, n->memory_game >> 20, n->swap >> 20, n->pressure, n->heat, n->read_all >> 20, n->reads / 1e6);
}

int main(void)
{
    @autoreleasepool {
        static KitNumbers n;
        kit_numbers_take(&n, 0);
        CHECK(n.processor[0] && n.cores == (int)NSProcessInfo.processInfo.processorCount && n.fast + n.slow <= n.cores);
        CHECK(n.memory == (int64_t)NSProcessInfo.processInfo.physicalMemory && n.memory_used > n.memory / 50 && n.memory_used < n.memory);
        CHECK(n.game == -1 && n.busiest == -1 && n.reads == -1 && n.graphics_ms == -1); // nothing to compare with yet
        CHECK(n.memory_game > 1 << 20 && n.pressure >= 1 && n.heat != KIT_HEAT_UNKNOWN);

        // One thread that never rests, and 100 MB that are written to.
        const int64_t memory = n.memory_game, large = 100 << 20;
        pthread_t thread;
        CHECK(!pthread_create(&thread, NULL, work, NULL));
        kit_numbers_take(&n, 0); // the thread is known from here
        volatile char *block = malloc(large); // volatile: the compiler leaves out what nobody reads
        for (int64_t i = 0; i < large; i += 4096) block[i] = (char)(i >> 12);
        usleep(800000);
        kit_numbers_take(&n, 0);
        enough = true;
        pthread_join(thread, NULL);
        CHECK(n.busiest > 0.5f && n.busiest <= 1);
        CHECK(n.game > 0.5f / n.cores && n.game < 2.0f / n.cores && n.whole > 0 && n.whole <= 1);
        CHECK(n.memory_game > memory + large * 9 / 10);
        free((void *)block);
        usleep(200000);
        kit_numbers_take(&n, 0);
        CHECK(n.busiest >= 0 && n.busiest < 0.3f); // it has ended

        // 32 MB from the disk itself and not from the Mac's copy in memory.
        char name[] = "/tmp/kit-numbers-XXXXXX";
        const int file = mkstemp(name), part = 1 << 20;
        unlink(name);
        fcntl(file, F_NOCACHE, 1);
        char *bytes = valloc(part);
        memset(bytes, 7, part);
        for (int i = 0; i < 32; ++i) if (write(file, bytes, part) != part) return printf("no room in /tmp\n"), 1;
        fsync(file), lseek(file, 0, SEEK_SET);
        kit_numbers_take(&n, 0);
        const int64_t read_before = n.read_all;
        while (read(file, bytes, part) > 0) {}
        kit_numbers_take(&n, 0);
        CHECK(n.read_all - read_before >= 30 << 20 && n.reads > 0);

        // Drawing, here sums, in ten "pictures".
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) return printf("no Metal here: the graphics were not looked at\n"), 0;
        id<MTLLibrary> code = [device newLibraryWithSource:@"kernel void sums(device float *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { float x = a[i]; for (int j = 0; j < 3000; ++j) x = metal::sin(x + j); a[i] = x; }" options:nil error:nil];
        id<MTLComputePipelineState> sums = [device newComputePipelineStateWithFunction:[code newFunctionWithName:@"sums"] error:nil];
        kit_numbers_take(&n, 0);
        const int64_t graphics = n.graphics_memory;
        id<MTLBuffer> buffer = [device newBufferWithLength:64 << 20 options:0];
        id<MTLCommandQueue> queue = [device newCommandQueue];
        double told = 0;
        for (int i = 0; i < 10; ++i) {
            id<MTLCommandBuffer> commands = [queue commandBuffer];
            id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
            [encoder setComputePipelineState:sums], [encoder setBuffer:buffer offset:0 atIndex:0];
            [encoder dispatchThreads:MTLSizeMake(1 << 20, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
            [encoder endEncoding], [commands commit], [commands waitUntilCompleted];
            told += (commands.GPUEndTime - commands.GPUStartTime) * 1000;
        }
        kit_numbers_take(&n, 10);
        CHECK(n.graphics[0] && n.graphics_memory >= graphics + (64 << 20) && n.graphics_most > n.graphics_memory);
        printf("graphics: %.2f ms a picture, Metal says %.2f\n", n.graphics_ms, told / 10);
        CHECK(n.graphics_ms > told / 10 * 0.99 && n.graphics_ms < told / 10 * 1.01);
        CHECK(n.graphics_game > 0 && n.graphics_game <= 1 && n.graphics_whole >= 0 && n.graphics_whole <= 1);

        // Two queues at once are not counted twice, and nothing is counted while nobody asks.
        const int64_t before = kit_graphics_worked(true);
        const double start = NSProcessInfo.processInfo.systemUptime;
        id<MTLCommandBuffer> both[2];
        id<MTLBuffer> other[2] = {buffer, [device newBufferWithLength:64 << 20 options:0]};
        for (int pass = 0; pass < 3; ++pass) {
            if (pass == 2) kit_graphics_worked(false);
            for (int i = 0; i < 2; ++i) {
                both[i] = [[device newCommandQueue] commandBuffer];
                id<MTLComputeCommandEncoder> encoder = [both[i] computeCommandEncoder];
                [encoder setComputePipelineState:sums], [encoder setBuffer:other[i] offset:0 atIndex:0];
                [encoder dispatchThreads:MTLSizeMake(1 << 20, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
                [encoder endEncoding], [both[i] commit];
            }
            [both[0] waitUntilCompleted], [both[1] waitUntilCompleted];
            static int64_t after;
            if (pass == 1) after = kit_graphics_worked(true);
            if (pass == 1) CHECK(after > before && (double)(after - before) < (NSProcessInfo.processInfo.systemUptime - start) * 1e9);
            if (pass == 2) CHECK(kit_graphics_worked(false) == after);
        }
        tell(&n);
    }
    return 0;
}
