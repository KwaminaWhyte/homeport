// What was made of a program's shaders, kept on disk: the next start need not turn them into Metal's language again.
// The file only saves time. Whenever it is not exactly what this program wrote on this macOS, it is thrown away and made anew.
#include "d3d12_kept.h"

#include <CommonCrypto/CommonDigest.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const char kit_program_name[];
extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

namespace kit12 {

namespace {
struct Head {
    char what[8];
    uint8_t program[16]; // the build of this program, and with it the version of Homeport that made it
    char macos[32];      // its build
    uint8_t layer[VK_UUID_SIZE]; // MoltenVK and the graphics processor
    uint32_t vendor, device;
    uint64_t size;
    uint8_t sum[CC_SHA256_DIGEST_LENGTH]; // of all that follows
};
constexpr char WHAT[8] = {'k', 'i', 't', '1', '2', 'p', 's', '1'};

void find_build(uint8_t *out)
{
    const auto *header = reinterpret_cast<const mach_header_64 *>(_dyld_get_image_header(0));
    const auto *command = reinterpret_cast<const load_command *>(header + 1);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        if (command->cmd == LC_UUID) memcpy(out, reinterpret_cast<const uuid_command *>(command)->uuid, 16);
        command = reinterpret_cast<const load_command *>(reinterpret_cast<const char *>(command) + command->cmdsize);
    }
}
Head head_for(const VkPhysicalDeviceProperties &gpu)
{
    Head head = {};
    memcpy(head.what, WHAT, sizeof head.what);
    find_build(head.program);
    size_t size = sizeof head.macos - 1;
    sysctlbyname("kern.osversion", head.macos, &size, nullptr, 0);
    memcpy(head.layer, gpu.pipelineCacheUUID, sizeof head.layer);
    head.vendor = gpu.vendorID, head.device = gpu.deviceID;
    return head;
}
bool write_all(int file, const void *data, size_t size)
{
    for (const char *at = static_cast<const char *>(data); size;) {
        const ssize_t done = write(file, at, std::min<size_t>(size, 1u << 30));
        if (done <= 0) return false;
        at += done, size -= (size_t)done;
    }
    return true;
}
void sum_of(const std::vector<uint8_t> &data, uint8_t *out) { CC_SHA256(data.data(), (CC_LONG)data.size(), out); }
} // namespace

Kept::Kept()
{
    const char *home = getenv("HOME");
    if (!home || !*home) return;
    const std::string folder = std::string(home) + "/Library/Application Support/" + kit_program_name;
    mkdir(folder.c_str(), 0700);
    path = folder + "/pipelines-12.bin";
}

Kept::~Kept()
{
    if (!saver.joinable()) return;
    {
        std::lock_guard<std::mutex> lock(mutex);
        over = true;
    }
    changed.notify_one();
    saver.join();
}

std::vector<uint8_t> Kept::read(const VkPhysicalDeviceProperties &gpu)
{
    std::vector<uint8_t> data;
    const Head wanted = head_for(gpu);
    head.assign(reinterpret_cast<const uint8_t *>(&wanted), reinterpret_cast<const uint8_t *>(&wanted + 1));
    FILE *file = path.empty() ? nullptr : fopen(path.c_str(), "rb");
    if (!file) return data;
    Head found = {};
    struct stat info = {};
    const char *wrong = nullptr;
    if (fstat(fileno(file), &info) || !S_ISREG(info.st_mode) || fread(&found, sizeof found, 1, file) != 1) wrong = "it is damaged";
    else if (memcmp(&found, &wanted, offsetof(Head, size))) wrong = "it is from another version";
    else if (found.size > MOST || (uint64_t)info.st_size != sizeof found + found.size) wrong = "it is damaged";
    else {
        data.resize((size_t)found.size);
        uint8_t sum[sizeof found.sum];
        if (fread(data.data(), 1, data.size(), file) != data.size()) wrong = "it cannot be read";
        else if (sum_of(data, sum), memcmp(sum, found.sum, sizeof sum)) wrong = "it is damaged";
    }
    fclose(file);
    if (wrong) data.clear(), drop(wrong);
    else kit_trace("d3d12", "%zu bytes of kept pipelines", data.size());
    on_disk = data.size();
    return data;
}

void Kept::drop(const char *why)
{
    on_disk = 0;
    unlink(path.c_str());
    report("the kept pipelines are made anew, as %s", why);
}

void Kept::watch(VkDevice device, VkPipelineCache cache)
{
    if (path.empty() || !cache) return;
    vulkan = device, from = cache;
    saver = std::thread([this] { save_when_quiet(); });
}

void Kept::added()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        ++count;
    }
    changed.notify_one();
}

// Some seconds after the last new one, so that a program that is loading is left alone, but not later than half a minute after the first.
void Kept::save_when_quiet()
{
    using namespace std::chrono_literals;
    std::unique_lock<std::mutex> lock(mutex);
    while (!over || saved != count) {
        changed.wait(lock, [this] { return over || saved != count; });
        const auto last = std::chrono::steady_clock::now() + 30s;
        for (uint64_t seen = saved; !over && seen != count && std::chrono::steady_clock::now() < last;) seen = count, changed.wait_for(lock, 3s, [&] { return over || seen != count; });
        const uint64_t now = count;
        if (saved == now) break;
        lock.unlock();
        save();
        lock.lock();
        saved = now;
    }
}

void Kept::save()
{
    size_t size = 0;
    if (vkGetPipelineCacheData(vulkan, from, &size, nullptr) || size == on_disk) return;
    if (size > MOST) return std::exchange(told, true) ? void() : drop("they grew too large"); // the next start begins with none
    std::vector<uint8_t> data(size);
    if (vkGetPipelineCacheData(vulkan, from, &size, data.data())) return; // more came meanwhile: they are saved with the next ones
    data.resize(size);
    Head begins;
    memcpy(&begins, head.data(), sizeof begins);
    begins.size = size, sum_of(data, begins.sum);
    // Under another name first, so that a program that ends meanwhile leaves the old one whole.
    const std::string next = path + ".new";
    const int file = ::open(next.c_str(), O_CREAT | O_WRONLY, 0600);
    if (file >= 0 && flock(file, LOCK_EX | LOCK_NB)) return (void)close(file); // the same program runs twice
    bool good = file >= 0 && !ftruncate(file, 0) && write_all(file, &begins, sizeof begins) && write_all(file, data.data(), size) && !rename(next.c_str(), path.c_str());
    if (file >= 0) close(file);
    if (good) return (void)(on_disk = size);
    unlink(next.c_str()); // such as with a full disk: what was there before is still good
    if (!std::exchange(told, true)) report("the pipelines could not be kept on disk");
}

} // namespace kit12
