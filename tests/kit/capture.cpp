/* DirectSound records what the disk driver of SDL gives in place of a microphone: a tone of 330 Hz. */
#include <windows.h>
#include <dsound.h>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern "C" const char kit_program_name[] = "capture-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static const char input[] = "capture_test.raw";
enum { RATE = 22050, BYTES = RATE }; /* half a second of 16-bit mono */

static double pitch(const int16_t *at, int frames)
{
    int ups = 0;
    for (int i = 1; i < frames; ++i) ups += at[i - 1] < 0 && at[i] >= 0;
    return double(ups) * RATE / frames;
}
static bool signalled(HANDLE event, DWORD longest = 0) { return WaitForSingleObject(event, longest) == WAIT_OBJECT_0; }

static int devices;
static GUID last_device;
static BOOL CALLBACK each(LPGUID device, LPCSTR name, LPCSTR, LPVOID context)
{
    CHECK(context == &devices && name && *name && (device != nullptr) == (devices > 0));
    if (device) last_device = *device;
    return ++devices, TRUE;
}

static void test_buffer(IDirectSoundCapture *capture)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, RATE, 2 * RATE, 2, 16, 0}, got = {};
    DSCBUFFERDESC desc = {sizeof desc, 0, BYTES, 0, &format, 0, nullptr};
    IDirectSoundCaptureBuffer *buffer = nullptr;
    IDirectSoundCaptureBuffer8 *newer = nullptr;
    IDirectSoundNotify *notify = nullptr;
    DSCCAPS caps = {sizeof caps, 0, 0, 0};
    CHECK(capture->GetCaps(&caps) == DS_OK && caps.dwChannels == 2 && caps.dwFormats & WAVE_FORMAT_2M16);
    format.wBitsPerSample = 13;
    CHECK(capture->CreateCaptureBuffer(&desc, &buffer, nullptr) == DSERR_BADFORMAT && !buffer);
    format.wBitsPerSample = 16, desc.dwBufferBytes = 0;
    CHECK(capture->CreateCaptureBuffer(&desc, &buffer, nullptr) == DSERR_INVALIDPARAM && !buffer);
    desc.dwBufferBytes = BYTES;
    CHECK(capture->CreateCaptureBuffer(&desc, &buffer, nullptr) == DS_OK && buffer);
    if (!buffer) return;
    CHECK(buffer->QueryInterface(IID_IDirectSoundCaptureBuffer8, (void **)&newer) == DS_OK && newer && newer->Release() == 1);
    CHECK(buffer->QueryInterface(IID_IDirectSoundNotify, (void **)&notify) == DS_OK && notify);
    DSCBCAPS size = {sizeof size, 0, 0, 0};
    DWORD status = 9, at = 9, written = 0;
    CHECK(buffer->GetCaps(&size) == DS_OK && size.dwBufferBytes == BYTES && buffer->GetFormat(&got, sizeof got, &written) == DS_OK && written == sizeof got && got.nSamplesPerSec == RATE);
    CHECK(buffer->GetStatus(&status) == DS_OK && !status && buffer->GetCurrentPosition(nullptr, &at) == DS_OK && !at);

    HANDLE events[3];
    DSBPOSITIONNOTIFY places[3] = {{BYTES / 2 - 1, 0}, {BYTES - 1, 0}, {DSBPN_OFFSETSTOP, 0}};
    for (int i = 0; i < 3; ++i) places[i].hEventNotify = events[i] = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    places[0].dwOffset = BYTES;
    CHECK(notify->SetNotificationPositions(3, places) == DSERR_INVALIDPARAM);
    places[0].dwOffset = BYTES / 2 - 1;
    CHECK(notify->SetNotificationPositions(3, places) == DS_OK);

    /* Once through. */
    const DWORD begun = GetTickCount();
    CHECK(buffer->Start(0) == DS_OK && buffer->GetStatus(&status) == DS_OK && status == DSCBSTATUS_CAPTURING && notify->SetNotificationPositions(3, places) == DSERR_INVALIDCALL);
    CHECK(signalled(events[0], 2000) && !signalled(events[2]) && signalled(events[2], 2000) && signalled(events[1]));
    const DWORD took = GetTickCount() - begun;
    CHECK(took > 400 && took < 1000 && buffer->GetStatus(&status) == DS_OK && !status);
    void *first = nullptr, *second = &first;
    DWORD first_bytes = 0, second_bytes = 9;
    CHECK(buffer->Lock(0, 0, &first, &first_bytes, &second, &second_bytes, DSCBLOCK_ENTIREBUFFER) == DS_OK && first_bytes == BYTES && !second && !second_bytes);
    const double heard = pitch(static_cast<int16_t *>(first), BYTES / 2);
    if (std::fabs(heard - 330) > 5) fprintf(stderr, "a tone of %f\n", heard), ++failures;
    CHECK(buffer->Unlock(first, first_bytes, nullptr, 0) == DS_OK);
    CHECK(buffer->Lock(BYTES - 100, 300, &first, &first_bytes, &second, &second_bytes, 0) == DS_OK && first_bytes == 100 && second && second_bytes == 200 && buffer->Unlock(first, 100, second, 200) == DS_OK);
    CHECK(buffer->Lock(BYTES, 2, &first, &first_bytes, &second, &second_bytes, 0) == DSERR_INVALIDPARAM);

    /* Round and round, from the beginning again: read as it comes, nothing may be lost. */
    CHECK(buffer->Start(DSCBSTART_LOOPING) == DS_OK && buffer->Start(DSCBSTART_LOOPING) == DS_OK && buffer->GetStatus(&status) == DS_OK && status == (DSCBSTATUS_CAPTURING | DSCBSTATUS_LOOPING));
    std::vector<int16_t> all;
    DWORD read = 0;
    for (const DWORD from = GetTickCount(); GetTickCount() - from < 1300; Sleep(20)) {
        CHECK(buffer->GetCurrentPosition(nullptr, &at) == DS_OK && at < BYTES);
        const DWORD ready = (at + BYTES - read) % BYTES;
        if (!ready || buffer->Lock(read, ready, &first, &first_bytes, &second, &second_bytes, 0) != DS_OK) continue;
        all.insert(all.end(), static_cast<int16_t *>(first), static_cast<int16_t *>(first) + first_bytes / 2);
        if (second) all.insert(all.end(), static_cast<int16_t *>(second), static_cast<int16_t *>(second) + second_bytes / 2);
        buffer->Unlock(first, first_bytes, second, second_bytes), read = at;
    }
    CHECK(buffer->Stop() == DS_OK && signalled(events[2]) && buffer->GetStatus(&status) == DS_OK && !status);
    const double again = pitch(all.data(), static_cast<int>(all.size()));
    int jumps = 0;
    for (size_t i = 1; i < all.size(); ++i) jumps += std::abs(all[i] - all[i - 1]) > 1500; /* the tone itself moves by less than 950 */
    if (all.size() < RATE || all.size() > RATE * 3 / 2 || std::fabs(again - 330) > 5 || jumps) fprintf(stderr, "%zu samples of %f with %d jumps\n", all.size(), again, jumps), ++failures;
    buffer->GetCurrentPosition(nullptr, &at);
    Sleep(60);
    DWORD later = 0;
    CHECK(buffer->GetCurrentPosition(nullptr, &later) == DS_OK && later == at);

    CHECK(buffer->Start(DSCBSTART_LOOPING) == DS_OK);
    Sleep(50);
    CHECK(notify->Release() == 1 && buffer->Release() == 0); /* while it records */
    for (HANDLE event : events) CloseHandle(event);
}

int main()
{
    FILE *f = fopen(input, "wb"); /* what the microphone hears: 16-bit mono */
    for (int i = 0; i < 44100 * 20; ++i) {
        const int16_t value = static_cast<int16_t>(std::lround(10000 * std::sin(i * 330 * 2 * 3.14159265358979 / 44100)));
        fwrite(&value, 1, 2, f);
    }
    fclose(f);
    SDL_Environment *all = SDL_GetEnvironment();
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DRIVER", "disk", true);
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DISK_OUTPUT_FILE", "/dev/null", true);
    IDirectSoundCapture *capture = nullptr;
    unsetenv("SDL_AUDIO_DISK_INPUT_FILE");
    CHECK(DirectSoundCaptureCreate(nullptr, &capture, nullptr) == DSERR_NODRIVER && !capture && DirectSoundCaptureEnumerateA(each, &devices) == DS_OK && !devices);
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DISK_INPUT_FILE", input, true);
    setenv("SDL_AUDIO_DISK_INPUT_FILE", input, 1);

    CHECK(DirectSoundCaptureEnumerateA(each, &devices) == DS_OK && devices == 2);
    CHECK(DirectSoundCaptureCreate8(&last_device, &capture, nullptr) == DS_OK && capture);
    if (capture) {
        test_buffer(capture);
        CHECK(capture->Initialize(nullptr) == DSERR_ALREADYINITIALIZED && capture->Release() == 0);
    }
    last_device.Data4[7] = 9;
    CHECK(DirectSoundCaptureCreate8(&last_device, &capture, nullptr) == DSERR_NODRIVER && !capture);
    CoInitialize(nullptr);
    CHECK(CoCreateInstance(CLSID_DirectSoundCapture8, nullptr, CLSCTX_INPROC_SERVER, IID_IDirectSoundCapture8, (void **)&capture) == S_OK && capture);
    DSCCAPS caps = {sizeof caps, 0, 0, 0};
    if (capture) CHECK(capture->GetCaps(&caps) == DSERR_UNINITIALIZED && capture->Initialize(nullptr) == DS_OK && capture->GetCaps(&caps) == DS_OK && capture->Release() == 0);
    remove(input);
    return failures ? 1 : 0;
}
