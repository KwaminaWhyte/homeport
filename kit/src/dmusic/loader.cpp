// DirectMusic's loader and segments. A segment is a MIDI file or a wave here. Files of DirectMusic Producer (.sgt, .sty, .bnd, .dls) are refused,
// and MP3 files as on Windows, where a program then plays them in another way.
#include "dmusic.h"

#include "../window/kit.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>

// The versions before 8 have the same methods in the same places, only fewer.
bool music_interface(REFIID iid, char kind)
{
    static const struct { char kind; GUID iid; } known[] = {
        {'s', IID_IDirectMusicSegment8}, {'p', IID_IDirectMusicPerformance8}, {'l', IID_IDirectMusicLoader8},
        {'s', {0xF96029A2, 0x4282, 0x11D2, {0x87, 0x17, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD}}}, // IDirectMusicSegment
        {'s', {0xD38894D1, 0xC052, 0x11D2, {0x87, 0x2F, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD}}}, // and 2
        {'p', {0x07D43D03, 0x6523, 0x11D2, {0x87, 0x1D, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD}}}, // IDirectMusicPerformance
        {'p', {0x6FC2CAE0, 0xBC78, 0x11D2, {0xAF, 0xA6, 0x00, 0xAA, 0x00, 0x24, 0xD8, 0xB6}}}, // and 2
        {'l', {0x2FFAACA2, 0x5DCA, 0x11D2, {0xAF, 0xA6, 0x00, 0xAA, 0x00, 0x24, 0xD8, 0xB6}}}}; // IDirectMusicLoader
    for (const auto &one : known) {
        if (one.kind == kind && one.iid == iid) return true;
    }
    return false;
}

std::shared_ptr<const Music> read_music(const void *data, size_t size)
{
    auto music = std::make_shared<Music>();
    if (!data || size < 12) return nullptr;
    if ((music->song = midi_song_read(data, size))) return music;
    if (memcmp(data, "RIFF", 4) || memcmp(static_cast<const char *>(data) + 8, "WAVE", 4)) return nullptr;
    const SDL_AudioSpec wanted = {SDL_AUDIO_F32, 2, MIDI_RATE};
    SDL_AudioSpec spec;
    Uint8 *raw = nullptr, *made = nullptr;
    Uint32 bytes = 0;
    int made_bytes = 0;
    if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(data, size), true, &spec, &raw, &bytes)) return nullptr;
    const bool good = SDL_ConvertAudioSamples(&spec, raw, static_cast<int>(bytes), &wanted, &made, &made_bytes) && made_bytes >= 8;
    if (good) music->wave.resize(static_cast<size_t>(made_bytes) / 8 * 2), memcpy(music->wave.data(), made, music->wave.size() * 4);
    SDL_free(raw), SDL_free(made);
    return good ? music : nullptr;
}

STDMETHODIMP Segment::Clone(MUSIC_TIME from, MUSIC_TIME to, IDirectMusicSegment8 **out)
{
    if (!out) return E_POINTER;
    *out = nullptr;
    if (from < 0 || to < from || to > length) return E_INVALIDARG;
    if (from || (to && to != length)) return E_NOTIMPL; // a part of a song
    auto copy = new Segment;
    copy->music = music, copy->length = length, copy->start = start, copy->loop_start = loop_start, copy->loop_end = loop_end, copy->repeats = repeats, copy->resolution = resolution;
    return *out = copy, S_OK;
}
STDMETHODIMP Segment::SetLoopPoints(MUSIC_TIME from, MUSIC_TIME to)
{
    if ((from || to) && (from < 0 || from >= to || to > length)) return E_INVALIDARG;
    return loop_start = from, loop_end = to, S_OK;
}

static Segment *new_segment(std::shared_ptr<const Music> music)
{
    auto segment = new Segment;
    segment->music = std::move(music);
    segment->length = static_cast<MUSIC_TIME>(lround(segment->music->time_of(segment->music->frames())));
    return segment;
}
static HRESULT hand_over(IUnknown *object, REFIID iid, void **out) // and drops the caller's reference
{
    const HRESULT result = object->QueryInterface(iid, out);
    return object->Release(), result;
}

class Loader final : public Counted<IDirectMusicLoader8> {
  public:
    STDMETHODIMP GetObject(LPDMUS_OBJECTDESC about, REFIID iid, LPVOID *out) override
    {
        if (!about || !out) return E_POINTER;
        *out = nullptr;
        if (about->dwSize != sizeof *about || (about->dwValidData & DMUS_OBJ_CLASS && about->guidClass != CLSID_DirectMusicSegment)) return E_INVALIDARG;
        if (about->dwValidData & DMUS_OBJ_MEMORY) {
            if (!about->pbMemData || about->llMemLength <= 0) return E_INVALIDARG;
            auto music = read_music(about->pbMemData, static_cast<size_t>(about->llMemLength));
            return music ? hand_over(new_segment(std::move(music)), iid, out) : E_FAIL;
        }
        // A name alone would have to be known from SetObject or ScanDirectory.
        return about->dwValidData & (DMUS_OBJ_FILENAME | DMUS_OBJ_FULLPATH) ? from_file(about->wszFileName, about->dwValidData & DMUS_OBJ_FULLPATH, iid, out) : DMUS_E_NOT_FOUND;
    }
    STDMETHODIMP SetObject(LPDMUS_OBJECTDESC) override { return E_NOTIMPL; }
    STDMETHODIMP SetSearchDirectory(REFGUID, LPWSTR path, BOOL) override
    {
        if (!path) return E_POINTER;
        const DWORD about = GetFileAttributesW(path);
        if (about == INVALID_FILE_ATTRIBUTES || !(about & FILE_ATTRIBUTE_DIRECTORY)) return E_FAIL;
        return folder_ = letters(path), S_OK; // the same one for each class: there is only one class
    }
    STDMETHODIMP ScanDirectory(REFGUID, LPWSTR, LPWSTR) override { return S_FALSE; } // nothing found
    STDMETHODIMP CacheObject(IUnknown *) override { return S_OK; } // nothing is kept: each file is read when it is asked for
    STDMETHODIMP ReleaseObject(IUnknown *) override { return S_OK; }
    STDMETHODIMP ClearCache(REFGUID) override { return S_OK; }
    STDMETHODIMP EnableCache(REFGUID, BOOL) override { return S_OK; }
    STDMETHODIMP EnumObject(REFGUID, DWORD, LPDMUS_OBJECTDESC) override { return S_FALSE; }
    STDMETHODIMP_(void) CollectGarbage() override {}
    STDMETHODIMP ReleaseObjectByUnknown(IUnknown *) override { return S_OK; }
    STDMETHODIMP LoadObjectFromFile(REFGUID type, REFIID iid, WCHAR *path, void **out) override
    {
        if (!path || !out) return E_POINTER;
        *out = nullptr;
        return type == CLSID_DirectMusicSegment || type == GUID_DirectMusicAllTypes ? from_file(path, false, iid, out) : REGDB_E_CLASSNOTREG;
    }

  private:
    using Letters = std::u16string; // the Mac's std::wstring is for letters of 32 bits
    static Letters letters(const WCHAR *from)
    {
        Letters out;
        while (*from) out += static_cast<char16_t>(*from++);
        return out;
    }
    HRESULT from_file(const WCHAR *name, bool whole, REFIID iid, void **out)
    {
        enum : DWORD { MOST = 256u << 20 };
        const Letters path = letters(name);
        const bool rooted = whole || path.empty() || path[0] == '\\' || path[0] == '/' || (path.size() > 1 && path[1] == ':');
        HANDLE file = INVALID_HANDLE_VALUE;
        if (!rooted && !folder_.empty()) file = open(folder_ + Letters(1, u'\\') + path);
        if (file == INVALID_HANDLE_VALUE) file = open(path);
        if (file == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        const DWORD size = GetFileSize(file, nullptr);
        std::string data(size > MOST ? 0 : size, '\0');
        DWORD got = 0;
        const bool good = size <= MOST && ReadFile(file, &data[0], size, &got, nullptr) && got == size;
        CloseHandle(file);
        auto music = good ? read_music(data.data(), data.size()) : nullptr;
        return music ? hand_over(new_segment(std::move(music)), iid, out) : E_FAIL;
    }
    static HANDLE open(const Letters &path) { return CreateFileW(reinterpret_cast<LPCWSTR>(path.c_str()), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); }
    bool knows(REFIID iid) const override { return music_interface(iid, 'l'); }
    Letters folder_;
};

extern "C" HRESULT kit_make_music_loader(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (type) *type = "IDirectMusicLoader8";
    return outer ? CLASS_E_NOAGGREGATION : hand_over(new Loader, *iid, out);
}
extern "C" HRESULT kit_make_music_segment(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (type) *type = "IDirectMusicSegment8";
    return outer ? CLASS_E_NOAGGREGATION : hand_over(new Segment, *iid, out);
}
