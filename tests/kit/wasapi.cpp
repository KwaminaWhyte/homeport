/* WASAPI: the one device and its names, the client's formats and states, the buffer that the device empties, and its clock. */
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <windows.h>
#include "../../kit/src/window/clock.h"

#include <cstdio>
#include <cstring>
#include <cwchar>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static const GUID NAMES = {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}};
static const GUID NOBODY = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

static void devices(IMMDeviceEnumerator *all, IMMDevice **speakers)
{
    IMMDeviceCollection *some = nullptr;
    IMMDevice *one = nullptr;
    UINT count = 9;
    CHECK(all->EnumAudioEndpoints(eAll, DEVICE_STATE_ACTIVE, &some) == S_OK && some->GetCount(&count) == S_OK && count == 1);
    CHECK(some->Item(0, &one) == S_OK && some->Item(1, speakers) == E_INVALIDARG && !*speakers);
    some->Release();
    CHECK(all->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &some) == S_OK && some->GetCount(&count) == S_OK && !count); /* no microphone */
    some->Release();
    CHECK(all->EnumAudioEndpoints(eAll, 0, &some) == E_INVALIDARG);
    CHECK(all->GetDefaultAudioEndpoint(eCapture, eConsole, speakers) == (HRESULT)0x80070490 && !*speakers);
    CHECK(all->GetDefaultAudioEndpoint(eRender, eConsole, speakers) == S_OK && *speakers);

    LPWSTR id = nullptr;
    IMMDevice *same = nullptr;
    CHECK(one->GetId(&id) == S_OK && id[0] == '{' && all->GetDevice(id, &same) == S_OK && same);
    if (same) same->Release();
    id[3] = 'x';
    CHECK(all->GetDevice(id, &same) == (HRESULT)0x80070490 && !same);
    CoTaskMemFree(id);
    DWORD state = 0;
    IMMEndpoint *end = nullptr;
    EDataFlow flow = eAll;
    CHECK(one->GetState(&state) == S_OK && state == DEVICE_STATE_ACTIVE && one->QueryInterface(IID_IMMEndpoint, (void **)&end) == S_OK && end->GetDataFlow(&flow) == S_OK && flow == eRender);
    if (end) end->Release();

    IPropertyStore *store = nullptr;
    PROPVARIANT value;
    CHECK(one->OpenPropertyStore(1, &store) == E_ACCESSDENIED && one->OpenPropertyStore(0, &store) == S_OK);
    static const WCHAR SPEAKERS[] = {'S', 'p', 'e', 'a', 'k', 'e', 'r', 's', ' ', '('};
    CHECK(store->GetValue({NAMES, 14}, &value) == S_OK && value.vt == 31 && !memcmp(value.pwszVal, SPEAKERS, sizeof SPEAKERS));
    CoTaskMemFree(value.pwszVal);
    CHECK(store->GetValue({NOBODY, 14}, &value) == S_OK && !value.vt);
    store->Release(), one->Release();
}

static UINT32 padding(IAudioClient *client)
{
    UINT32 frames = 0xdead;
    client->GetCurrentPadding(&frames);
    return frames;
}

static void sound(IMMDevice *speakers)
{
    IAudioClient3 *client = nullptr;
    void *none = &none;
    CHECK(speakers->Activate(NOBODY, 1, nullptr, &none) == E_NOINTERFACE && !none);
    CHECK(speakers->Activate(IID_IAudioClient3, 1, nullptr, (void **)&client) == S_OK);
    if (!client) return;
    WAVEFORMATEX *mix = nullptr, *closest = nullptr;
    CHECK(client->GetMixFormat(&mix) == S_OK && mix->nChannels == 2 && mix->wBitsPerSample == 32 && mix->cbSize == 22);
    CHECK(client->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, mix, &closest) == S_OK && !closest);
    WAVEFORMATEX other = {WAVE_FORMAT_PCM, 1, 11025, 22050, 2, 16, 0};
    CHECK(client->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, &other, &closest) == S_FALSE && closest && closest->nSamplesPerSec == mix->nSamplesPerSec);
    CoTaskMemFree(closest);
    CHECK(client->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE, mix, nullptr) == AUDCLNT_E_UNSUPPORTED_FORMAT);

    UINT32 frames = 0, usual = 0, step = 0, least = 0, most = 0;
    IAudioRenderClient *render = nullptr;
    CHECK(client->GetBufferSize(&frames) == AUDCLNT_E_NOT_INITIALIZED && client->Start() == AUDCLNT_E_NOT_INITIALIZED);
    CHECK(client->GetService(IID_IAudioRenderClient, (void **)&render) == AUDCLNT_E_NOT_INITIALIZED);
    CHECK(client->GetSharedModeEnginePeriod(mix, &usual, &step, &least, &most) == S_OK && usual == mix->nSamplesPerSec / 100);
    CHECK(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, &other, nullptr) == AUDCLNT_E_UNSUPPORTED_FORMAT);
    CHECK(client->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, 0, 1000000, 0, mix, nullptr) == AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED);
    CHECK(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 1000000, 0, mix, nullptr) == S_OK);
    CHECK(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, mix, nullptr) == AUDCLNT_E_ALREADY_INITIALIZED);
    CHECK(client->GetBufferSize(&frames) == S_OK && frames >= mix->nSamplesPerSec / 10 && !padding(client));
    CHECK(client->Start() == AUDCLNT_E_EVENTHANDLE_NOT_SET);
    HANDLE event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    CHECK(client->SetEventHandle(event) == S_OK);

    IAudioClock *clock = nullptr;
    ISimpleAudioVolume *volume = nullptr;
    CHECK(client->GetService(IID_IAudioRenderClient, (void **)&render) == S_OK && client->GetService(IID_IAudioClock, (void **)&clock) == S_OK);
    CHECK(client->GetService(IID_ISimpleAudioVolume, (void **)&volume) == S_OK && client->GetService(NOBODY, &none) == E_NOINTERFACE);
    float level = 0;
    CHECK(volume->SetMasterVolume(2, nullptr) == E_INVALIDARG && volume->SetMasterVolume(.5f, nullptr) == S_OK && volume->GetMasterVolume(&level) == S_OK && level == .5f);

    BYTE *data = nullptr, *again = nullptr;
    CHECK(render->GetBuffer(frames + 1, &data) == AUDCLNT_E_BUFFER_TOO_LARGE && render->GetBuffer(frames, &data) == S_OK && data);
    CHECK(render->GetBuffer(1, &again) == AUDCLNT_E_OUT_OF_ORDER && client->Reset() == AUDCLNT_ERR(0x00b) && render->ReleaseBuffer(frames + 1, 0) == AUDCLNT_E_INVALID_SIZE);
    memset(data, 0, (size_t)frames * mix->nBlockAlign);
    CHECK(render->ReleaseBuffer(frames, 0) == S_OK && padding(client) == frames && render->ReleaseBuffer(1, 0) == AUDCLNT_E_OUT_OF_ORDER);
    CHECK(render->GetBuffer(1, &data) == AUDCLNT_E_BUFFER_TOO_LARGE);

    UINT64 rate = 0, place = 9, before = 0, when = 0;
    CHECK(clock->GetFrequency(&rate) == S_OK && rate == mix->nSamplesPerSec && clock->GetPosition(&place, &when) == S_OK && !place && when);
    CHECK(client->Start() == S_OK && client->Start() == AUDCLNT_E_NOT_STOPPED && client->Reset() == AUDCLNT_E_NOT_STOPPED);
    for (int i = 0; i < 100 && padding(client); ++i) { /* the device takes it all, and says so each time */
        CHECK(WaitForSingleObject(event, 2000) == WAIT_OBJECT_0);
        CHECK(clock->GetPosition(&place, nullptr) == S_OK && place >= before && place <= frames);
        before = place;
    }
    CHECK(!padding(client) && WaitForSingleObject(event, 2000) == WAIT_OBJECT_0); /* and goes on without any */
    CHECK(render->GetBuffer(10, &data) == S_OK && render->ReleaseBuffer(10, AUDCLNT_BUFFERFLAGS_SILENT) == S_OK);
    CHECK(client->Stop() == S_OK && client->Stop() == S_FALSE && client->Reset() == S_OK && !padding(client) && clock->GetPosition(&place, nullptr) == S_OK && !place);
    client->Release(); /* its parts keep it */
    CHECK(clock->GetFrequency(&rate) == S_OK && rate == mix->nSamplesPerSec);
    volume->Release(), clock->Release();
    CHECK(render->Release() == 0);

    /* Another rate and one channel, for a program that lets Windows convert, and with no event. */
    IAudioClient *plain = nullptr;
    CHECK(speakers->Activate(IID_IAudioClient, 1, nullptr, (void **)&plain) == S_OK);
    CHECK(plain->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 0, 0, &other, nullptr) == S_OK);
    CHECK(plain->GetBufferSize(&frames) == S_OK && frames >= 220 && plain->SetEventHandle(event) == AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED);
    CHECK(plain->GetService(IID_IAudioRenderClient, (void **)&render) == S_OK && render->GetBuffer(100, &data) == S_OK && render->ReleaseBuffer(100, 2) == S_OK && plain->Start() == S_OK);
    for (int i = 0; i < 200 && padding(plain); ++i) Sleep(10);
    CHECK(!padding(plain));
    render->Release();
    CHECK(plain->Release() == 0);
    CoTaskMemFree(mix), CloseHandle(event);
}

/* A converted program under --clock virtual: 10 ms of sound go for each 10 ms of that clock, always the same. */
static void by_clock(IMMDevice *speakers)
{
    IAudioClient *client = nullptr;
    IAudioRenderClient *render = nullptr;
    WAVEFORMATEX *mix = nullptr;
    BYTE *data = nullptr;
    CHECK(speakers->Activate(IID_IAudioClient, 1, nullptr, (void **)&client) == S_OK && client->GetMixFormat(&mix) == S_OK && mix->nSamplesPerSec == 48000);
    CHECK(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, mix, nullptr) == S_OK && client->GetService(IID_IAudioRenderClient, (void **)&render) == S_OK);
    CHECK(render->GetBuffer(4800, &data) == S_OK && render->ReleaseBuffer(4800, AUDCLNT_BUFFERFLAGS_SILENT) == S_OK && client->Start() == S_OK);
    kit_clock_advance(kit_ticks() + 9);
    CHECK(padding(client) == 4800);
    kit_clock_advance(kit_ticks() + 1);
    CHECK(padding(client) == 4320);
    kit_clock_advance(kit_ticks() + 45);
    CHECK(padding(client) == 2400);
    CHECK(client->Stop() == S_OK);
    kit_clock_advance(kit_ticks() + 100);
    CHECK(padding(client) == 2400);
    render->Release(), CoTaskMemFree(mix);
    CHECK(client->Release() == 0);
}

int main()
{
    IMMDeviceEnumerator *all = nullptr;
    IMMDevice *speakers = nullptr;
    CHECK(CoInitialize(nullptr) == S_OK);
    CHECK(CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_INPROC_SERVER, IID_IMMDeviceEnumerator, (void **)&all) == S_OK);
    if (all) devices(all, &speakers), all->Release();
    if (speakers) {
        sound(speakers);
        kit_clock_virtual(), kit_threads_take_turns = true;
        by_clock(speakers), speakers->Release();
    }
    CoUninitialize();
    if (!failures) puts("ok");
    return failures;
}
