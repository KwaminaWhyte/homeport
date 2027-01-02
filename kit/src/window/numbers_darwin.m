// What the game and the Mac do while the panel is open, from counts that macOS keeps anyway and that any program may read. How busy the
// graphics chip is with everything comes from its entry in the IORegistry, which Apple does not document: when it is gone, it is left out.
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <Metal/Metal.h>

#include "numbers.h"

#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <unistd.h>

enum { MOST_THREADS = 512 };

static int64_t number_of(const char *name)
{
    int64_t value = 0;
    size_t size = sizeof value;
    return sysctlbyname(name, &value, &size, NULL, 0) ? 0 : size == 4 ? *(int32_t *)&value : value;
}

static uint64_t nanoseconds(uint64_t ticks)
{
    static mach_timebase_info_data_t base;
    if (!base.denom) mach_timebase_info(&base);
    return ticks * base.numer / base.denom;
}

static void take_cores(KitNumbers *n)
{
    static uint32_t before[KIT_MOST_CORES][2]; // busy and all
    static mach_port_t host;
    processor_cpu_load_info_t load = NULL;
    mach_msg_type_number_t size = 0;
    natural_t count = 0;
    if (!host) host = mach_host_self();
    n->whole = -1;
    if (host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &count, (processor_info_array_t *)&load, &size)) return;
    uint64_t busy = 0, all = 0;
    n->cores = (int)MIN(count, (natural_t)KIT_MOST_CORES);
    for (int i = 0; i < n->cores; ++i) {
        const uint32_t works = load[i].cpu_ticks[CPU_STATE_USER] + load[i].cpu_ticks[CPU_STATE_SYSTEM] + load[i].cpu_ticks[CPU_STATE_NICE], sum = works + load[i].cpu_ticks[CPU_STATE_IDLE];
        const uint32_t worked = works - before[i][0], passed = sum - before[i][1]; // they wrap
        n->core[i] = passed ? (float)worked / (float)passed : 0;
        busy += worked, all += passed;
        before[i][0] = works, before[i][1] = sum;
    }
    vm_deallocate(mach_task_self(), (vm_address_t)load, size * sizeof(integer_t));
    if (all) n->whole = (float)busy / (float)all;
}

// The thread that worked most since the last time. A game with one that never rests gets no faster from more cores.
static float busiest_thread(uint64_t passed)
{
    static struct { uint64_t id, time; } before[MOST_THREADS], now[MOST_THREADS];
    static int known;
    thread_act_array_t threads = NULL;
    mach_msg_type_number_t count = 0;
    uint64_t most = 0;
    int kept = 0;
    if (task_threads(mach_task_self(), &threads, &count)) return -1;
    for (mach_msg_type_number_t i = 0; i < count; ++i) {
        thread_identifier_info_data_t who;
        thread_extended_info_data_t what;
        mach_msg_type_number_t who_size = THREAD_IDENTIFIER_INFO_COUNT, what_size = THREAD_EXTENDED_INFO_COUNT;
        if (kept < MOST_THREADS && !thread_info(threads[i], THREAD_IDENTIFIER_INFO, (thread_info_t)&who, &who_size) && !thread_info(threads[i], THREAD_EXTENDED_INFO, (thread_info_t)&what, &what_size)) {
            now[kept].id = who.thread_id, now[kept].time = what.pth_user_time + what.pth_system_time; // in nanoseconds
            for (int j = 0; j < known; ++j)
                if (before[j].id == who.thread_id && now[kept].time > before[j].time) most = MAX(most, now[kept].time - before[j].time);
            ++kept;
        }
        mach_port_deallocate(mach_task_self(), threads[i]);
    }
    vm_deallocate(mach_task_self(), (vm_address_t)threads, count * sizeof *threads);
    const bool first = !known;
    memcpy(before, now, (size_t)kept * sizeof *now), known = kept;
    return first || !passed ? -1 : MIN((float)most / (float)passed, 1);
}

static void take_memory(KitNumbers *n)
{
    vm_statistics64_data_t vm;
    mach_msg_type_number_t size = HOST_VM_INFO64_COUNT;
    struct xsw_usage swap;
    size_t swap_size = sizeof swap;
    static mach_port_t host;
    if (!host) host = mach_host_self();
    n->memory = number_of("hw.memsize");
    // What the Activity Monitor calls used: of programs, wired and compressed. The rest is a copy of files, or free.
    n->memory_used = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vm, &size) ? -1
        : ((int64_t)vm.internal_page_count - vm.purgeable_count + vm.wire_count + vm.compressor_page_count) * (int64_t)vm_kernel_page_size;
    n->swap = sysctlbyname("vm.swapusage", &swap, &swap_size, NULL, 0) ? -1 : (int64_t)swap.xsu_used;
    n->pressure = (int)number_of("kern.memorystatus_vm_pressure_level");
}

static void take_graphics(KitNumbers *n, uint64_t passed, uint64_t pictures)
{
    static id<MTLDevice> device;
    static io_service_t chip;
    static int64_t before = -1;
    if (!device) {
        device = MTLCreateSystemDefaultDevice();
        chip = IOServiceGetMatchingService(0, IOServiceMatching("IOAccelerator"));
        if (device) strlcpy(n->graphics, device.name.UTF8String, sizeof n->graphics);
        NSNumber *cores = chip ? CFBridgingRelease(IORegistryEntryCreateCFProperty(chip, CFSTR("gpu-core-count"), NULL, 0)) : nil;
        n->graphics_cores = [cores isKindOfClass:NSNumber.class] ? cores.intValue : 0;
    }
    n->graphics_memory = device ? (int64_t)device.currentAllocatedSize : -1;
    n->graphics_most = device ? (int64_t)device.recommendedMaxWorkingSetSize : -1;
    n->graphics_whole = n->graphics_game = -1, n->graphics_ms = -1;
    NSDictionary *state = !chip ? nil : CFBridgingRelease(IORegistryEntryCreateCFProperty(chip, CFSTR("PerformanceStatistics"), NULL, 0));
    NSNumber *busy = [state isKindOfClass:NSDictionary.class] ? state[@"Device Utilization %"] : nil;
    if ([busy isKindOfClass:NSNumber.class]) n->graphics_whole = busy.floatValue / 100;
    const int64_t now = kit_graphics_worked(true);
    if (now >= 0 && before >= 0 && passed) {
        n->graphics_game = MIN((float)(now - before) / (float)passed, 1);
        if (pictures) n->graphics_ms = (double)(now - before) / 1e6 / (double)pictures;
    }
    before = now;
}

static KitHeat heat(void)
{
    switch (NSProcessInfo.processInfo.thermalState) {
    case NSProcessInfoThermalStateNominal: return KIT_HEAT_NORMAL;
    case NSProcessInfoThermalStateFair: return KIT_HEAT_WARM;
    case NSProcessInfoThermalStateSerious: return KIT_HEAT_HOT;
    case NSProcessInfoThermalStateCritical: return KIT_HEAT_CRITICAL;
    }
    return KIT_HEAT_UNKNOWN;
}

void kit_numbers_take(KitNumbers *n, uint64_t pictures)
{
    static uint64_t at, worked, shown, read, written;
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), passed = at ? now - at : 0;
    @autoreleasepool {
        if (!at) {
            size_t size = sizeof n->processor;
            if (sysctlbyname("machdep.cpu.brand_string", n->processor, &size, NULL, 0)) *n->processor = 0;
            if (number_of("hw.nperflevels") == 2) n->fast = (int)number_of("hw.perflevel0.logicalcpu"), n->slow = (int)number_of("hw.perflevel1.logicalcpu");
        }
        take_cores(n);
        take_memory(n);
        struct rusage_info_v4 use;
        n->game = -1, n->reads = n->writes = -1, n->memory_game = n->read_all = -1;
        if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&use)) {
            const uint64_t works = nanoseconds(use.ri_user_time + use.ri_system_time);
            n->memory_game = (int64_t)use.ri_phys_footprint, n->read_all = (int64_t)use.ri_diskio_bytesread;
            if (passed) {
                if (n->cores) n->game = MIN((float)(works - worked) / (float)passed / (float)n->cores, 1);
                n->reads = (double)(use.ri_diskio_bytesread - read) * 1e9 / (double)passed, n->writes = (double)(use.ri_diskio_byteswritten - written) * 1e9 / (double)passed;
            }
            worked = works, read = use.ri_diskio_bytesread, written = use.ri_diskio_byteswritten;
        }
        n->busiest = busiest_thread(passed);
        take_graphics(n, passed, pictures > shown ? pictures - shown : 0);
        n->heat = heat();
    }
    at = now, shown = pictures;
}
