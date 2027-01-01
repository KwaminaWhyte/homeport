/* DirectMusic: MIDI files and waves as segments, primary ones that take over from each other and secondary ones beside them, repeats, the times,
 * volumes and tempo. What is played is measured for its pitch and its place. */
#include <windows.h>
#include <dmusici.h>
#include "heard.h"

#include <string>

extern "C" const char kit_program_name[] = "directmusic-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static const char output[] = "directmusic.raw";
static IDirectMusicPerformance8 *performance;
static IDirectMusicLoader8 *loader;

static bool near_to(double a, double b, double off)
{
    if (fabs(a - b) <= off) return true;
    return fprintf(stderr, "%f is not near %f\n", a, b), false;
}

/* A quarter note of this height and a quarter's rest, at 120 beats a minute: a second. No reverb, a square wave. */
static std::string song(int note)
{
    const unsigned char all[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 33, 0, 0xff, 0x51, 3, 7, 0xa1, 0x20, 0, 0xc0, 80, 0, 0xb0, 91, 0,
        0, 0x90, (unsigned char)note, 100, 96, 0x80, (unsigned char)note, 0, 96, 0xb0, 91, 0, 0, 0xff, 0x2f, 0};
    std::string out((const char *)all, sizeof all);
    out[21] = (char)(sizeof all - 22);
    return out;
}
static std::string wave(double hz, int frames)
{
    std::string out = "RIFF";
    auto put = [&](unsigned value, int bytes) { for (; bytes--; value >>= 8) out += (char)value; };
    put(36 + (unsigned)frames * 2, 4), out += "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(22050, 4), put(44100, 4), put(2, 2), put(16, 2), out += "data", put((unsigned)frames * 2, 4);
    for (int i = 0; i < frames; ++i) put((unsigned)(unsigned short)lround(8000 * sin(2 * SDL_PI_D * hz * i / 22050)), 2);
    return out;
}
static IDirectMusicSegment8 *load(const std::string &data) /* from memory, as games made with GameMaker do */
{
    DMUS_OBJECTDESC about = {};
    about.dwSize = sizeof about, about.dwValidData = DMUS_OBJ_CLASS | DMUS_OBJ_MEMORY, about.guidClass = CLSID_DirectMusicSegment;
    about.pbMemData = (LPBYTE)data.data(), about.llMemLength = (LONGLONG)data.size();
    IDirectMusicSegment8 *segment = NULL;
    CHECK(loader->GetObject(&about, IID_IDirectMusicSegment8, (void **)&segment) == S_OK && segment);
    CHECK(segment->SetParam(GUID_StandardMIDIFile, 0xffffffff, 0, 0, NULL) == S_OK && segment->Download(performance) == S_OK);
    return segment;
}
static Heard after(int from, int ms)
{
    Sleep((DWORD)ms);
    return heard_since(output, from);
}
static HRESULT play(IDirectMusicSegment8 *segment, DWORD flags = 0, IDirectMusicSegmentState **state = NULL, IDirectMusicAudioPath *path = NULL)
{
    return performance->PlaySegmentEx(segment, NULL, NULL, flags, 0, state, NULL, path);
}

static void test_song(void)
{
    IDirectMusicSegment8 *segment = load(song(69));
    MUSIC_TIME length = 0, seek = 0, now = 0, began = 0;
    DWORD left = 9;
    CHECK(segment->GetLength(&length) == S_OK && length == 2 * DMUS_PPQ);
    CHECK(segment->SetRepeats(1) == S_OK && performance->IsPlaying(segment, NULL) == S_FALSE);
    IDirectMusicSegmentState *state = NULL, *same = NULL;
    IDirectMusicSegment8 *of = NULL;
    int from = heard_frames(output);
    CHECK(play(segment, DMUS_SEGF_DEFAULT, &state) == S_OK && state);
    Heard h = after(from, 700);
    free(h.data);
    CHECK(performance->IsPlaying(segment, NULL) == S_OK && performance->IsPlaying(NULL, state) == S_OK && state->GetRepeats(&left) == S_OK && left == 1);
    CHECK(performance->GetSegmentState(&same, 0) == S_OK && same == state && same->Release() == 1 && state->GetSegment(&of) == S_OK && of == segment && of->Release());
    CHECK(state->GetSeek(&seek) == S_OK && state->GetStartTime(&began) == S_OK && performance->GetTime(NULL, &now) == S_OK && near_to(now - began, seek, 40) && near_to(seek, 0.75 * 2 * DMUS_PPQ, 500));
    REFERENCE_TIME clock = 0, later = 0;
    MUSIC_TIME back = 0;
    CHECK(performance->GetTime(&clock, &now) == S_OK && performance->MusicToReferenceTime(now + 2 * DMUS_PPQ, &later) == S_OK && near_to((double)(later - clock) / 1e7, 1, 0.03));
    CHECK(performance->ReferenceToMusicTime(later, &back) == S_OK && near_to(back - now, 2 * DMUS_PPQ, 50));
    h = after(from, 2000);
    double starts[4] = {};
    CHECK(heard_starts(&h, 250, starts, 4) == 2 && near_to(starts[1] - starts[0], 1, 0.02)); /* the second time around, a second later */
    CHECK(near_to(heard_pitch(&h, starts[0] + 0.1, starts[0] + 0.4), 440, 3) && near_to(heard_pitch(&h, starts[1] + 0.1, starts[1] + 0.4), 440, 3));
    free(h.data);
    CHECK(performance->IsPlaying(segment, NULL) == S_FALSE && performance->GetSegmentState(&same, 0) == DMUS_E_NOT_FOUND);
    CHECK(state->Release() == 0);

    /* From its middle, where there is only the rest, and then round the first half of a note three times. */
    CHECK(segment->SetStartPoint(length) == E_INVALIDARG && segment->SetLoopPoints(9, 9) == E_INVALIDARG && segment->SetStartPoint(DMUS_PPQ + 1) == S_OK && segment->SetRepeats(0) == S_OK);
    from = heard_frames(output);
    CHECK(play(segment) == S_OK);
    h = after(from, 700);
    CHECK(heard_starts(&h, 250, starts, 4) == 0 && performance->IsPlaying(segment, NULL) == S_FALSE);
    free(h.data);
    segment->Release(); /* what rings on may still hold it */
}

static void test_several(void)
{
    IDirectMusicSegment8 *low = load(song(69)), *high = load(song(76)), *beside = load(wave(1000, 6615));
    MUSIC_TIME length = 0;
    CHECK(beside->GetLength(&length) == S_OK && near_to(length, 0.3 * 2 * DMUS_PPQ, 1)); /* music time runs at 120 for a wave */
    low->SetRepeats(DMUS_SEG_REPEAT_INFINITE);

    /* A new primary segment ends the one before. */
    int from = heard_frames(output);
    CHECK(play(low) == S_OK);
    Sleep(250);
    CHECK(play(high) == S_OK && performance->IsPlaying(low, NULL) == S_OK); /* until the new one begins */
    Heard h = after(from, 1500);
    double starts[8] = {};
    const int count = heard_starts(&h, 250, starts, 8);
    CHECK(count >= 1 && near_to(heard_pitch(&h, starts[0] + 0.05, starts[0] + 0.2), 440, 3) && near_to(heard_pitch(&h, starts[0] + 0.45, starts[0] + 0.6), 659.3, 5));
    CHECK(heard_level(&h, 0, starts[0] + 1.05, starts[0] + 1.4) < 100); /* the first would have come around again here */
    free(h.data);
    CHECK(performance->IsPlaying(low, NULL) == S_FALSE);

    /* A queued one waits for the end. */
    low->SetRepeats(0);
    from = heard_frames(output);
    CHECK(play(low) == S_OK && play(high, DMUS_SEGF_QUEUE) == S_OK);
    h = after(from, 2300);
    CHECK(heard_starts(&h, 250, starts, 8) == 2 && near_to(starts[1] - starts[0], 1, 0.03) && near_to(heard_pitch(&h, starts[1] + 0.1, starts[1] + 0.4), 659.3, 5));
    free(h.data);

    /* A secondary one goes along: in the rest of the song, a wave. */
    from = heard_frames(output);
    IDirectMusicSegmentState *state = NULL;
    MUSIC_TIME now = 0;
    CHECK(play(low, 0, &state) == S_OK && performance->GetTime(NULL, &now) == S_OK);
    CHECK(performance->PlaySegment(beside, DMUS_SEGF_SECONDARY, now + 5 * DMUS_PPQ / 4, NULL) == S_OK && performance->IsPlaying(beside, NULL) == S_OK);
    h = after(from, 1300);
    CHECK(heard_starts(&h, 250, starts, 8) == 2 && near_to(starts[1] - starts[0], 0.625, 0.03) && near_to(heard_pitch(&h, starts[1] + 0.05, starts[1] + 0.25), 1000, 5));
    CHECK(heard_level(&h, 0, starts[1] + 0.32, starts[1] + 0.4) < 100);
    free(h.data);
    state->Release();

    /* All stop at once, and one stops later. */
    CHECK(play(low) == S_OK && play(beside, DMUS_SEGF_SECONDARY) == S_OK && performance->Stop(NULL, NULL, 0, 0) == S_OK);
    CHECK(performance->IsPlaying(low, NULL) == S_FALSE && performance->IsPlaying(beside, NULL) == S_FALSE);
    REFERENCE_TIME clock = 0;
    CHECK(play(low) == S_OK && performance->GetTime(&clock, NULL) == S_OK && performance->StopEx(low, clock + 2000000, DMUS_SEGF_REFTIME) == S_OK);
    Sleep(100);
    CHECK(performance->IsPlaying(low, NULL) == S_OK);
    Sleep(250);
    CHECK(performance->IsPlaying(low, NULL) == S_FALSE);
    low->Release(), high->Release(), beside->Release();
    Sleep(300);
}

static void test_volume(void)
{
    IDirectMusicSegment8 *tone = load(wave(500, 44100));
    IDirectMusicAudioPath *path = NULL;
    LONG volume = -600, got = 0;
    float tempo = 2, slow = 0;
    CHECK(performance->CreateStandardAudioPath(DMUS_APATH_DYNAMIC_STEREO, 16, TRUE, &path) == S_OK && path);
    int from = heard_frames(output);
    CHECK(play(tone, 0, NULL, path) == S_OK);
    Sleep(500);
    /* The file grows slower than the clock, on some Macs by a fifth. So where the volume changes is read from the file. */
    const double softer = (double)(heard_frames(output) - from) / HEARD_RATE;
    CHECK(path->SetVolume(-1200, 0) == S_OK);
    Sleep(300);
    const double softest = (double)(heard_frames(output) - from) / HEARD_RATE;
    CHECK(performance->SetGlobalParam(GUID_PerfMasterVolume, &volume, sizeof volume) == S_OK && performance->GetGlobalParam(GUID_PerfMasterVolume, &got, sizeof got) == S_OK && got == volume);
    Heard h = after(from, 600);
    double starts[2] = {};
    CHECK(heard_starts(&h, 250, starts, 2) == 1);
    const double whole = heard_level(&h, 0, starts[0] + 0.05, starts[0] + 0.15);
    CHECK(starts[0] + 0.15 <= softer && softer + 0.15 <= softest);
    CHECK(near_to(whole, 8000 / sqrt(2), 100) && near_to(heard_level(&h, 1, starts[0] + 0.05, starts[0] + 0.15), whole, 5));
    CHECK(near_to(heard_level(&h, 0, softest - 0.1, softest) / whole, 0.251, 0.01) && near_to(heard_level(&h, 0, softest + 0.1, softest + 0.2) / whole, 0.126, 0.01));
    free(h.data);
    volume = 0;
    CHECK(performance->SetGlobalParam(GUID_PerfMasterVolume, &volume, sizeof volume) == S_OK && performance->StopEx(path, 0, 0) == S_OK && performance->IsPlaying(tone, NULL) == S_FALSE);
    path->Release(), tone->Release();

    IDirectMusicSegment8 *song_twice = load(song(69));
    song_twice->SetRepeats(1);
    CHECK(performance->SetGlobalParam(GUID_PerfMasterTempo, &slow, sizeof slow) == E_INVALIDARG && performance->SetGlobalParam(GUID_PerfMasterTempo, &tempo, sizeof tempo) == S_OK);
    from = heard_frames(output);
    CHECK(play(song_twice) == S_OK);
    h = after(from, 1300);
    CHECK(heard_starts(&h, 250, starts, 2) == 2 && near_to(starts[1] - starts[0], 0.5, 0.02) && near_to(heard_pitch(&h, starts[0] + 0.05, starts[0] + 0.2), 440, 3)); /* faster, not higher */
    free(h.data);
    song_twice->Release();
}

static void test_files(void)
{
    const std::string data = song(69), mp3("\xff\xfb\x90\x64\0\0\0\0\0\0\0\0\0\0\0\0", 16);
    FILE *f = fopen("a song.mid", "wb");
    fwrite(data.data(), 1, data.size(), f), fclose(f);
    f = fopen("a song.mp3", "wb");
    fwrite(mp3.data(), 1, mp3.size(), f), fclose(f);
    IDirectMusicSegment8 *segment = NULL;
    WCHAR name[] = {'a', ' ', 's', 'o', 'n', 'g', '.', 'm', 'i', 'd', 0}, other[] = {'a', ' ', 's', 'o', 'n', 'g', '.', 'm', 'p', '3', 0}, none[] = {'n', 'o', 0};
    CHECK(loader->LoadObjectFromFile(CLSID_DirectMusicSegment, IID_IDirectMusicSegment8, name, (void **)&segment) == S_OK && segment && segment->Release() == 0);
    /* An MP3 file must fail: GameMaker's programs then give it to MCI. */
    CHECK(FAILED(loader->LoadObjectFromFile(CLSID_DirectMusicSegment, IID_IDirectMusicSegment8, other, (void **)&segment)) && !segment);
    CHECK(FAILED(loader->LoadObjectFromFile(CLSID_DirectMusicSegment, IID_IDirectMusicSegment8, none, (void **)&segment)) && !segment);
    /* By a name in a description, and from the folder that the program sets. */
    WCHAR folder[] = {'m', 'u', 's', 'i', 'c', 0};
    DMUS_OBJECTDESC about = {};
    about.dwSize = sizeof about, about.dwValidData = DMUS_OBJ_CLASS | DMUS_OBJ_FILENAME, about.guidClass = CLSID_DirectMusicSegment;
    memcpy(about.wszFileName, name, sizeof name);
    CreateDirectoryA("music", NULL);
    CHECK(FAILED(loader->SetSearchDirectory(GUID_DirectMusicAllTypes, none, FALSE)) && MoveFileA("a song.mid", "music\\a song.mid"));
    CHECK(FAILED(loader->GetObject(&about, IID_IDirectMusicSegment8, (void **)&segment)));
    CHECK(loader->SetSearchDirectory(GUID_DirectMusicAllTypes, folder, FALSE) == S_OK && loader->GetObject(&about, IID_IDirectMusicSegment8, (void **)&segment) == S_OK && segment->Release() == 0);
    DeleteFileA("music\\a song.mid"), RemoveDirectoryA("music"), remove("a song.mp3");
}

int main(void)
{
    remove(output);
    SDL_Environment *all = SDL_GetEnvironment();
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DRIVER", "disk", true);
    SDL_SetEnvironmentVariable(all, "SDL_VIDEO_DRIVER", "dummy", true);
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DISK_OUTPUT_FILE", output, true);
    CHECK(CoInitialize(NULL) == S_OK);
    CHECK(CoCreateInstance(CLSID_DirectMusicLoader, NULL, CLSCTX_INPROC, IID_IDirectMusicLoader8, (void **)&loader) == S_OK);
    CHECK(CoCreateInstance(CLSID_DirectMusicPerformance, NULL, CLSCTX_INPROC, IID_IDirectMusicPerformance8, (void **)&performance) == S_OK);
    if (failures) return 1;
    IDirectMusicSegment8 *early = load(song(69));
    CHECK(FAILED(play(early)));
    early->Release();
    IDirectSound *sound = NULL;
    IDirectMusicAudioPath *path = NULL;
    CHECK(performance->InitAudio(NULL, &sound, NULL, DMUS_APATH_DYNAMIC_STEREO, 64, DMUS_AUDIOF_ALL, NULL) == S_OK && sound);
    CHECK(performance->GetDefaultAudioPath(&path) == S_OK && path && path->Release() == 1);
    test_files();
    test_song();
    test_several();
    test_volume();
    IDirectMusicSegment8 *last = load(song(69)); /* it plays while all is taken down */
    CHECK(play(last) == S_OK && performance->CloseDown() == S_OK && performance->Release() == 0 && last->Release() == 0 && loader->Release() == 0);
    if (sound) sound->Release();
    if (!failures) remove(output);
    return failures != 0;
}
