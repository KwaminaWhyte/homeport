// DirectMusic's objects: loader.cpp reads files into segments, performance.cpp plays them.
#ifndef KIT_DMUSIC_H
#define KIT_DMUSIC_H

#include "../platform/posix/midi_song.h"

#include <windows.h>
#include <dmusici.h>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

// What a file held: a song, or a wave as stereo at MIDI_RATE. It never changes after it was read.
struct Music {
    MidiSong *song = nullptr;
    std::vector<float> wave;
    ~Music() { midi_song_free(song); }
    double frames() const { return song ? song->frames : static_cast<double>(wave.size() / 2); }
    // A wave has no beats of its own, nor has a song that is timed by film pictures: 120 beats a minute, as DirectMusic has without a tempo.
    double frame_of(double time) const { return beats() ? midi_song_frame_of(song, time * song->division / DMUS_PPQ) : time * MIDI_RATE / (2 * DMUS_PPQ); }
    double time_of(double frame) const { return beats() ? midi_song_tick_of(song, frame) * DMUS_PPQ / song->division : frame * (2 * DMUS_PPQ) / MIDI_RATE; }

  private:
    bool beats() const { return song && song->division && !(song->division & 0x8000); }
};
std::shared_ptr<const Music> read_music(const void *data, size_t size); // null when it is neither

// Counting and QueryInterface for an object with one interface, which may have older ones whose methods are the start of its own.
template <class I> class Counted : public I {
  public:
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = iid == IID_IUnknown || knows(iid) ? this : nullptr;
        return *out ? (AddRef(), S_OK) : E_NOINTERFACE;
    }

  protected:
    virtual ~Counted() = default;
    virtual bool knows(REFIID iid) const = 0;

  private:
    std::atomic<ULONG> references_{1};
};

bool music_interface(REFIID iid, char kind); // s, p, l: segment, performance, loader, of any version

class Segment final : public Counted<IDirectMusicSegment8> {
  public:
    std::shared_ptr<const Music> music; // null: made empty
    MUSIC_TIME length = 0, start = 0, loop_start = 0, loop_end = 0;
    DWORD repeats = 0, resolution = 0;

    STDMETHODIMP GetLength(MUSIC_TIME *out) override { return give(out, length); }
    STDMETHODIMP SetLength(MUSIC_TIME value) override { return value <= 0 ? E_INVALIDARG : (length = value, S_OK); }
    STDMETHODIMP GetRepeats(DWORD *out) override { return give(out, repeats); }
    STDMETHODIMP SetRepeats(DWORD value) override { return repeats = value, S_OK; }
    STDMETHODIMP GetDefaultResolution(DWORD *out) override { return give(out, resolution); }
    STDMETHODIMP SetDefaultResolution(DWORD value) override { return resolution = value, S_OK; }
    STDMETHODIMP GetTrack(REFGUID, DWORD, DWORD, IDirectMusicTrack **out) override { return none(out, DMUS_E_NOT_FOUND); }
    STDMETHODIMP GetTrackGroup(IDirectMusicTrack *, DWORD *) override { return E_NOTIMPL; }
    STDMETHODIMP InsertTrack(IDirectMusicTrack *, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP RemoveTrack(IDirectMusicTrack *) override { return E_NOTIMPL; }
    STDMETHODIMP InitPlay(IDirectMusicSegmentState **out, IDirectMusicPerformance8 *, DWORD) override { return none(out, E_NOTIMPL); }
    STDMETHODIMP GetGraph(IDirectMusicGraph **out) override { return none(out, DMUS_E_NOT_FOUND); }
    STDMETHODIMP SetGraph(IDirectMusicGraph *) override { return E_NOTIMPL; }
    STDMETHODIMP AddNotificationType(REFGUID) override { return E_NOTIMPL; }
    STDMETHODIMP RemoveNotificationType(REFGUID) override { return E_NOTIMPL; }
    STDMETHODIMP GetParam(REFGUID, DWORD, DWORD, MUSIC_TIME, MUSIC_TIME *, void *) override { return E_NOTIMPL; }
    STDMETHODIMP SetParam(REFGUID type, DWORD, DWORD, MUSIC_TIME, void *) override { return type == GUID_StandardMIDIFile ? S_OK : E_NOTIMPL; }
    STDMETHODIMP Clone(MUSIC_TIME from, MUSIC_TIME to, IDirectMusicSegment8 **out) override;
    STDMETHODIMP SetStartPoint(MUSIC_TIME value) override { return value < 0 || value >= length ? E_INVALIDARG : (start = value, S_OK); }
    STDMETHODIMP GetStartPoint(MUSIC_TIME *out) override { return give(out, start); }
    STDMETHODIMP SetLoopPoints(MUSIC_TIME from, MUSIC_TIME to) override;
    STDMETHODIMP GetLoopPoints(MUSIC_TIME *from, MUSIC_TIME *to) override { return from && to ? (*from = loop_start, *to = loop_end, S_OK) : E_POINTER; }
    STDMETHODIMP SetPChannelsUsed(DWORD, DWORD *) override { return S_OK; }
    STDMETHODIMP SetTrackConfig(REFGUID, DWORD, DWORD, DWORD, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP GetAudioPathConfig(IUnknown **out) override { return none(out, DMUS_E_NOT_FOUND); }
    STDMETHODIMP Compose(MUSIC_TIME, IDirectMusicSegment8 *, IDirectMusicSegment8 *, IDirectMusicSegment8 **out) override { return none(out, E_NOTIMPL); }
    STDMETHODIMP Download(IUnknown *) override { return S_OK; } // the synthesizer has every instrument already
    STDMETHODIMP Unload(IUnknown *) override { return S_OK; }

  private:
    template <class T> static HRESULT give(T *out, T value) { return out ? (*out = value, S_OK) : E_POINTER; }
    template <class T> static HRESULT none(T **out, HRESULT result) { return out ? (*out = nullptr, result) : E_POINTER; }
    bool knows(REFIID iid) const override { return music_interface(iid, 's'); }
};

#endif
