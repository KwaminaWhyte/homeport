// A 32-bit Windows program that writes a little past the piece of a DirectSound buffer it locked, as some sound libraries do.
// In a sound's own memory that does no harm. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
#pragma pack(push, 1)
struct WaveFormat { u16 tag, channels; u32 rate, average; u16 align, bits, extra; };
#pragma pack(pop)
struct BufferDesc { u32 size, flags, bytes, reserved; const WaveFormat *format; };
struct Buffer {
    virtual u32 __stdcall QueryInterface(const void *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    virtual u32 __stdcall GetCaps(void *) = 0;
    virtual u32 __stdcall GetCurrentPosition(u32 *play, u32 *write) = 0;
    virtual u32 __stdcall GetFormat(void *, u32, u32 *) = 0;
    virtual u32 __stdcall GetVolume(int *) = 0;
    virtual u32 __stdcall GetPan(int *) = 0;
    virtual u32 __stdcall GetFrequency(u32 *) = 0;
    virtual u32 __stdcall GetStatus(u32 *) = 0;
    virtual u32 __stdcall Initialize(void *, const BufferDesc *) = 0;
    virtual u32 __stdcall Lock(u32 at, u32 size, u8 **first, u32 *first_size, u8 **second, u32 *second_size, u32 flags) = 0;
    virtual u32 __stdcall Play(u32, u32, u32 flags) = 0;
    virtual u32 __stdcall SetCurrentPosition(u32) = 0;
    virtual u32 __stdcall SetFormat(const WaveFormat *) = 0;
    virtual u32 __stdcall SetVolume(int) = 0;
    virtual u32 __stdcall SetPan(int) = 0;
    virtual u32 __stdcall SetFrequency(u32) = 0;
    virtual u32 __stdcall Stop() = 0;
    virtual u32 __stdcall Unlock(u8 *first, u32 first_size, u8 *second, u32 second_size) = 0;
};
struct Sound {
    virtual u32 __stdcall QueryInterface(const void *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    virtual u32 __stdcall CreateSoundBuffer(const BufferDesc *, Buffer **, void *) = 0;
    virtual u32 __stdcall GetCaps(void *) = 0;
    virtual u32 __stdcall DuplicateSoundBuffer(Buffer *, Buffer **) = 0;
    virtual u32 __stdcall SetCooperativeLevel(HANDLE window, u32 level) = 0;
};
struct Notify {
    virtual u32 __stdcall QueryInterface(const void *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    struct Place { u32 offset; HANDLE event; };
    virtual u32 __stdcall SetNotificationPositions(u32 count, const Place *) = 0;
};
API HANDLE __stdcall GetDesktopWindow();
API HANDLE __stdcall CreateEventA(void *, int by_hand, int set, const char *);
API u32 __stdcall WaitForSingleObject(HANDLE, u32);
API void *__stdcall GetProcAddress(HANDLE, const char *);
API HANDLE __stdcall LoadLibraryA(const char *);
API HANDLE __stdcall GetProcessHeap();
API void *__stdcall HeapAlloc(HANDLE, u32, u32);
API int __stdcall HeapFree(HANDLE, u32, void *);
API u32 __stdcall DirectSoundCreate(const void *device, Sound **, void *);

enum : u32 { SIZE = 0x4000, PIECE = 0x1000 };
static void fill(u8 *to, u32 count, u8 value) { for (u32 i = 0; i < count; ++i) ((volatile u8 *)to)[i] = value; }
static bool all(const u8 *from, u32 count, u8 value)
{
    for (u32 i = 0; i < count; ++i) if (from[i] != value) return false;
    return true;
}

// OpenAL Soft fills a buffer whenever an event says that a part of it has been played. It wants these four functions, or plays nothing.
static void events(Sound *sound, const WaveFormat &format)
{
    HANDLE library = LoadLibraryA("dsound.dll");
    say("what OpenAL looks for", GetProcAddress(library, "DirectSoundCreate") && GetProcAddress(library, "DirectSoundEnumerateW") && GetProcAddress(library, "DirectSoundCaptureCreate")
        && GetProcAddress(library, "DirectSoundCaptureEnumerateW"));
    say("and SDL2", GetProcAddress(library, "DirectSoundCreate8") && GetProcAddress(library, "DirectSoundCaptureCreate8"));
    static const u32 iid[4] = {0xb0210783, 0x11d089cd, 0xa00008af, 0x16cd25c9};
    const BufferDesc desc = {sizeof desc, 0x18100, SIZE, 0, &format};
    Buffer *buffer = nullptr;
    Notify *notify = nullptr;
    say("a buffer with events", !sound->CreateSoundBuffer(&desc, &buffer, nullptr) && !buffer->QueryInterface(iid, (void **)&notify) && notify);
    if (!notify) return;
    HANDLE played = CreateEventA(nullptr, 0, 0, nullptr), stopped = CreateEventA(nullptr, 0, 0, nullptr);
    const Notify::Place places[] = {{PIECE - 1, played}, {2 * PIECE - 1, played}, {0xffffffff, stopped}};
    say("two places and the end", !notify->SetNotificationPositions(3, places) && !buffer->Play(0, 0, 1));
    say("the events come", !WaitForSingleObject(played, 5000) && !WaitForSingleObject(played, 5000) && WaitForSingleObject(stopped, 0) == 258);
    say("and the last one", !buffer->Stop() && !WaitForSingleObject(stopped, 1000));
    say("the two are one object", buffer->Release() == 1 && notify->Release() == 0);
}

// A sound goes on with the program's clock. With a virtual one that is exact, so that the same input gives the same run.
static void by_the_clock(Sound *sound, const WaveFormat &format)
{
    u16 date[8] = {};
    ((void(__stdcall *)(u16 *))GetProcAddress(LoadLibraryA("kernel32.dll"), "GetSystemTime"))(date);
    const bool exact = date[0] == 2000; // the virtual clock begins there
    static const u32 iid[4] = {0xb0210783, 0x11d089cd, 0xa00008af, 0x16cd25c9};
    const u32 tenth = format.rate / 10 * format.align, half = tenth / 2; // bytes in so many seconds, and in half of them
    const BufferDesc desc = {sizeof desc, 0x18100, 2 * tenth, 0, &format};
    Buffer *buffer = nullptr;
    Notify *notify = nullptr;
    u32 before = 0, after = 0;
    if (sound->CreateSoundBuffer(&desc, &buffer, nullptr) || buffer->QueryInterface(iid, (void **)&notify)) return say("a buffer of a fifth of a second", false);
    HANDLE there = CreateEventA(nullptr, 0, 0, nullptr);
    const Notify::Place place = {half, there};
    const u32 start = GetTickCount();
    say("a place after 50 milliseconds", !notify->SetNotificationPositions(1, &place) && !buffer->Play(0, 0, 1) && !WaitForSingleObject(there, 5000));
    const u32 waited = GetTickCount() - start;
    say("it comes in time", exact ? waited >= 50 && waited <= 56 : waited >= 20 && waited < 3000);
    buffer->GetCurrentPosition(&before, nullptr), Sleep(100), buffer->GetCurrentPosition(&after, nullptr);
    say("a tenth of a second later it is a tenth further", !exact || (after + desc.bytes - before) % desc.bytes == tenth);
    notify->Release(), buffer->Release();
}

// A sound is one piece of the program's memory, always at the same place: a program may reckon where it starts, and write where it
// has not locked. Live for Speed takes the first pointer less its offset for the start.
static void one_piece(Sound *sound, Buffer *buffer)
{
    u8 *whole = nullptr, *first = nullptr, *second = nullptr, *part = nullptr;
    u32 sizes[2] = {};
    say("the whole of it", !buffer->Lock(0, 0, &whole, &sizes[0], &second, &sizes[1], 2) && sizes[0] == SIZE && !second && !buffer->Unlock(whole, SIZE, nullptr, 0));
    bool same = true;
    for (u32 at = 0; at < SIZE; at += 1020) {
        same &= !buffer->Lock(at, PIECE, &first, &sizes[0], &second, &sizes[1], 0) && first - at == whole && sizes[0] + sizes[1] == PIECE;
        same &= second == (at + PIECE > SIZE ? whole : nullptr) && !buffer->Unlock(first, sizes[0], second, sizes[1]);
    }
    say("the start lies before every part, and what goes round the end is there", same);
    say("a part is locked", !buffer->Lock(PIECE, PIECE, &part, &sizes[0], nullptr, nullptr, 0) && part == whole + PIECE);
    fill(whole + 2 * PIECE, 256, 7);
    say("and another meanwhile", !buffer->Lock(SIZE - 256, 512, &first, &sizes[0], &second, &sizes[1], 0) && first == whole + SIZE - 256 && second == whole);
    fill(first, 256, 3), fill(second, 256, 4), fill(part, PIECE, 5);
    say("both go", !buffer->Unlock(first, 256, second, 256) && !buffer->Unlock(part, PIECE, nullptr, 0));
    say("each has what was written", all(whole, 256, 4) && all(whole + PIECE, PIECE, 5) && all(whole + SIZE - 256, 256, 3));
    say("and so has a place that was not locked", !buffer->Lock(2 * PIECE, 256, &first, &sizes[0], nullptr, nullptr, 0) && all(first, 256, 7) && !buffer->Unlock(first, 256, nullptr, 0));
    say("a pointer from elsewhere is refused", buffer->Unlock(reinterpret_cast<u8 *>(sizes), 8, nullptr, 0) == 0x80070057);
    Buffer *twin = nullptr;
    say("a duplicate shares it", !sound->DuplicateSoundBuffer(buffer, &twin) && !twin->Lock(PIECE, 256, &first, &sizes[0], nullptr, nullptr, 0) && first == whole + PIECE);
    fill(first, 256, 9);
    say("and it stays when that goes", !twin->Unlock(first, 256, nullptr, 0) && !twin->Release() && all(whole + PIECE, 256, 9));
}

static void let_go(Sound *sound, const BufferDesc &desc)
{
    const HANDLE heap = GetProcessHeap();
    bool good = true;
    for (int i = 0; i < 20; ++i) {
        Buffer *buffer = nullptr;
        good &= !sound->CreateSoundBuffer(&desc, &buffer, nullptr) && !buffer->Play(0, 0, 1);
        Sleep(5);
        good &= !buffer->Release();
        void *room = HeapAlloc(heap, 0, SIZE); // the program may get the same memory at once
        fill(static_cast<u8 *>(room), SIZE, 0x55), HeapFree(heap, 0, room);
    }
    say("buffers let go while they play", good);
}

// With no memory left the buffer is refused, and the program goes on.
static void no_memory(Sound *sound, const WaveFormat &format)
{
    enum : u32 { SOUND = 0x400000, LEAST = 0x80000 };
    static void *taken[4096];
    const BufferDesc desc = {sizeof desc, 0, SOUND, 0, &format};
    const HANDLE heap = GetProcessHeap();
    u32 count = 0;
    for (u32 size = 0x8000000; size >= LEAST; size /= 2) while (count < 4096 && (taken[count] = HeapAlloc(heap, 0, size))) ++count;
    Buffer *buffer = reinterpret_cast<Buffer *>(1);
    say("the memory is all taken", count && count < 4096);
    say_number("  the answer then", sound->CreateSoundBuffer(&desc, &buffer, nullptr));
    say("no buffer", !buffer && sound->CreateSoundBuffer(&desc, &buffer, nullptr) == 0x8007000e);
    while (count) HeapFree(heap, 0, taken[--count]);
    say("and one when there is room again", !sound->CreateSoundBuffer(&desc, &buffer, nullptr) && !buffer->Release());
}

// Heard to its end: noise that is always the same, so that two builds of the kit can be compared by what they play.
static void noise(Sound *sound, const BufferDesc &desc)
{
    Buffer *buffer = nullptr;
    u8 *first = nullptr;
    u32 size = 0, status = 1, value = 1;
    bool good = !sound->CreateSoundBuffer(&desc, &buffer, nullptr) && !buffer->Lock(0, SIZE, &first, &size, nullptr, nullptr, 0);
    for (u32 i = 0; i < SIZE / 2; ++i) value = value * 1103515245 + 12345, reinterpret_cast<u16 *>(first)[i] = u16((value >> 16 & 0x3fff) - 0x2000);
    good &= !buffer->Unlock(first, SIZE, nullptr, 0) && !buffer->Play(0, 0, 0);
    for (int i = 0; i < 200 && status & 1; ++i) Sleep(10), buffer->GetStatus(&status);
    say("a sound plays to its end", good && !(status & 1) && !buffer->Release());
}

extern "C" void start()
{
    Sound *sound = nullptr;
    Buffer *buffer = nullptr;
    const WaveFormat format = {1, 2, 22050, 88200, 4, 16, 0};
    const BufferDesc desc = {sizeof desc, 0, SIZE, 0, &format};
    u32 result = DirectSoundCreate(nullptr, &sound, nullptr);
    if (!result) result = sound->SetCooperativeLevel(GetDesktopWindow(), 1);
    if (!result) result = sound->CreateSoundBuffer(&desc, &buffer, nullptr);
    if (result) say("a sound buffer", false), say_number("  ", result), ExitProcess(failures);
    noise(sound, desc);
    u8 *first = nullptr, *second = nullptr;
    u32 sizes[2] = {};
    bool locked = true;
    for (u32 past = 4; past <= 32; past *= 2) { // zeros, a sample's bytes, and more of them each time
        locked &= !buffer->Lock(PIECE, PIECE, &first, &sizes[0], &second, &sizes[1], 0) && sizes[0] == PIECE && !second;
        fill(first, PIECE, u8(past)), fill(first + PIECE, past, past & 4 ? 0 : 0xff);
        locked &= !buffer->Unlock(first, PIECE, nullptr, 0);
    }
    say("a piece written past its end", locked);
    say("what was written is there", !buffer->Lock(PIECE, PIECE, &first, &sizes[0], &second, &sizes[1], 0) && all(first, PIECE, 32) && !buffer->Unlock(first, sizes[0], second, sizes[1]));

    say("a piece around the end", !buffer->Lock(SIZE - 256, 512, &first, &sizes[0], &second, &sizes[1], 0) && second && sizes[0] == 256 && sizes[1] == 256);
    fill(first, 256 + 8, 1), fill(second, 256 + 8, 2);
    say("both parts written past their ends", !buffer->Unlock(first, 256, second, 256));
    say("the end", !buffer->Lock(SIZE - 256, 256, &first, &sizes[0], &second, &sizes[1], 0) && all(first, 256, 1) && !buffer->Unlock(first, 256, nullptr, 0));
    say("the beginning", !buffer->Lock(0, 256, &first, &sizes[0], &second, &sizes[1], 0) && all(first, 256, 2) && !buffer->Unlock(first, 0, nullptr, 0));

    one_piece(sound, buffer);

    u32 status = 0, play = 0;
    say("it plays", !buffer->Play(0, 0, 1) && !buffer->GetStatus(&status) && status & 1);
    for (int i = 0; i < 100 && !play; ++i) Sleep(20), buffer->GetCurrentPosition(&play, nullptr);
    say("and gets on", play && play < SIZE && !buffer->Stop());
    say("the buffer goes", !buffer->Release());
    events(sound, format);
    by_the_clock(sound, format);
    let_go(sound, desc);
    no_memory(sound, format);
    sound->Release();
    ExitProcess(failures);
}
