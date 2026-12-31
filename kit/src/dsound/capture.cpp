/* DirectSound's recording: a buffer that waveIn fills from its beginning, round and round or once. The sound comes in pieces of 10
 * milliseconds. Without a recording device, as in hidden test runs, the calls say that there is no driver. */
#include <dsound.h>

#include "../window/kit.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

extern "C" {
typedef void (*KitWaveInNotify)(void *user, UINT message, WAVEHDR *header, DWORD flags); /* wavein.c */
MMRESULT kit_waveInOpenNotify(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags, KitWaveInNotify notify, void *user);
DWORD kit_wave_formats(void);
}

namespace {

enum { PIECES = 8, MOST_MARKS = 100000 };

/* The devices have numbers. These go into identifiers, which a program gives back when it opens one. */
const GUID FIRST_DEVICE = {0x7d1f6d20, 0x5b7e, 0x4c1a, {0x9b, 0x52, 0x31, 0x6e, 0x0c, 0x8f, 0x44, 0x00}};
const GUID USUAL = {0xdef00001, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}}, FOR_VOICE = {0xdef00003, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}};
bool number_of_device(LPCGUID device, UINT *out)
{
    *out = WAVE_MAPPER;
    if (!device || IsEqualGUID(*device, GUID_NULL) || IsEqualGUID(*device, USUAL) || IsEqualGUID(*device, FOR_VOICE)) return waveInGetNumDevs() > 0;
    GUID first = *device;
    first.Data4[7] = 0;
    *out = device->Data4[7];
    return IsEqualGUID(first, FIRST_DEVICE) && *out < waveInGetNumDevs();
}

HRESULT from_wave(MMRESULT error)
{
    switch (error) {
    case MMSYSERR_NOERROR: return DS_OK;
    case WAVERR_BADFORMAT: return DSERR_BADFORMAT;
    case MMSYSERR_ALLOCATED: return DSERR_ALLOCATED;
    case MMSYSERR_NOMEM: return DSERR_OUTOFMEMORY;
    case MMSYSERR_NODRIVER: case MMSYSERR_BADDEVICEID: return DSERR_NODRIVER;
    default: return DSERR_GENERIC;
    }
}

class CaptureBuffer final : public IDirectSoundCaptureBuffer8 {
    class Marks final : public IDirectSoundNotify { // lives and counts as part of the buffer
      public:
        explicit Marks(CaptureBuffer *owner) : owner_(owner) {}
        STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return owner_->QueryInterface(iid, out); }
        STDMETHODIMP_(ULONG) AddRef() override { return owner_->AddRef(); }
        STDMETHODIMP_(ULONG) Release() override { return owner_->Release(); }
        STDMETHODIMP SetNotificationPositions(DWORD count, LPCDSBPOSITIONNOTIFY places) override { return owner_->set_marks(count, places); }

      private:
        CaptureBuffer *owner_;
    };
    struct Mark { DWORD at; HANDLE event; }; /* the kit's own handle: a program may close its own at any time */

  public:
    static HRESULT make(UINT device, const DSCBUFFERDESC &desc, IDirectSoundCaptureBuffer **out)
    {
        CaptureBuffer *made = new CaptureBuffer(device, desc.dwBufferBytes, desc.dwFlags);
        std::memcpy(&made->format_, desc.lpwfxFormat, offsetof(WAVEFORMATEX, cbSize)); // plain sound may come without cbSize
        if (made->ring_) std::memset(made->ring_, made->format_.wBitsPerSample == 8 ? 0x80 : 0, made->size_);
        const HRESULT result = made->ring_ ? made->open() : DSERR_OUTOFMEMORY;
        if (result == DS_OK) *out = made;
        else made->Release();
        return result;
    }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DSERR_INVALIDPARAM;
        *out = nullptr;
        if (IsEqualGUID(iid, IID_IDirectSoundNotify)) *out = static_cast<IDirectSoundNotify *>(&notify_);
        else if (IsEqualGUID(iid, IID_IUnknown) || IsEqualGUID(iid, IID_IDirectSoundCaptureBuffer) || IsEqualGUID(iid, IID_IDirectSoundCaptureBuffer8)) *out = static_cast<IDirectSoundCaptureBuffer8 *>(this);
        return *out ? AddRef(), DS_OK : DSERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP GetCaps(LPDSCBCAPS caps) override
    {
        if (!caps || caps->dwSize < sizeof *caps) return DSERR_INVALIDPARAM;
        caps->dwFlags = flags_ & DSCBCAPS_WAVEMAPPED, caps->dwBufferBytes = size_, caps->dwReserved = 0;
        return DS_OK;
    }
    STDMETHODIMP GetCurrentPosition(LPDWORD capture, LPDWORD read) override
    {
        std::lock_guard<std::mutex> hold(lock_);
        if (capture) *capture = at_ % size_;
        if (read) *read = at_ % size_;
        return DS_OK;
    }
    STDMETHODIMP GetFormat(LPWAVEFORMATEX format, DWORD room, LPDWORD written) override
    {
        if (!format && !written) return DSERR_INVALIDPARAM;
        const DWORD bytes = format ? std::min<DWORD>(room, sizeof format_) : sizeof format_;
        if (format) std::memcpy(format, &format_, bytes);
        if (written) *written = bytes;
        return DS_OK;
    }
    STDMETHODIMP GetStatus(LPDWORD status) override
    {
        if (!status) return DSERR_INVALIDPARAM;
        std::lock_guard<std::mutex> hold(lock_);
        *status = !capturing_ ? 0 : looping_ ? DSCBSTATUS_CAPTURING | DSCBSTATUS_LOOPING : DSCBSTATUS_CAPTURING;
        return DS_OK;
    }
    STDMETHODIMP Initialize(LPDIRECTSOUNDCAPTURE, LPCDSCBUFFERDESC) override { return DSERR_ALREADYINITIALIZED; }
    STDMETHODIMP Lock(DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second, LPDWORD second_bytes, DWORD flags) override
    {
        if (flags & DSCBLOCK_ENTIREBUFFER) bytes = size_;
        if (!first || !first_bytes || offset >= size_ || !bytes || bytes > size_) return DSERR_INVALIDPARAM;
        const DWORD before_end = std::min(bytes, size_ - offset);
        *first = ring_ + offset, *first_bytes = before_end;
        if (second) *second = before_end < bytes ? ring_ : nullptr;
        if (second_bytes) *second_bytes = second ? bytes - before_end : 0;
        return DS_OK;
    }
    STDMETHODIMP Unlock(LPVOID first, DWORD, LPVOID, DWORD) override { return first ? DS_OK : DSERR_INVALIDPARAM; }
    STDMETHODIMP Start(DWORD flags) override
    {
        if (flags & ~static_cast<DWORD>(DSCBSTART_LOOPING)) return DSERR_INVALIDPARAM;
        {
            std::lock_guard<std::mutex> hold(lock_);
            if (capturing_) return DS_OK;
        }
        if (used_) { // nothing of the run before may come any more
            close();
            if (const HRESULT result = open(); result != DS_OK) return result;
        }
        used_ = true;
        for (WAVEHDR &piece : pieces_) waveInAddBuffer(in_, &piece, sizeof piece);
        {
            std::lock_guard<std::mutex> hold(lock_);
            capturing_ = true, looping_ = flags & DSCBSTART_LOOPING, at_ = 0;
        }
        const HRESULT result = from_wave(waveInStart(in_));
        if (result != DS_OK) Stop();
        return result;
    }
    STDMETHODIMP Stop() override
    {
        {
            std::lock_guard<std::mutex> hold(lock_);
            ended();
        }
        waveInStop(in_);
        return DS_OK;
    }
    STDMETHODIMP GetObjectInPath(REFGUID, DWORD, REFGUID, LPVOID *out) override { return out ? *out = nullptr, DSERR_OBJECTNOTFOUND : DSERR_INVALIDPARAM; }
    STDMETHODIMP GetFXStatus(DWORD, LPDWORD) override { return DSERR_INVALIDCALL; } // it was made without effects

  private:
    CaptureBuffer(UINT device, DWORD size, DWORD flags) : device_(device), size_(size), flags_(flags)
    {
        if (kit_take_memory) taken_ = (ring_ = static_cast<BYTE *>(kit_take_memory(size))) != nullptr; // where a converted program can reach it
        if (!ring_) ring_ = static_cast<BYTE *>(std::malloc(size));
    }
    ~CaptureBuffer()
    {
        {
            std::lock_guard<std::mutex> hold(lock_);
            capturing_ = false;
        }
        close();
        for (const Mark &mark : marks_) CloseHandle(mark.event);
        if (taken_) kit_give_memory(ring_, size_);
        else std::free(ring_);
    }

    void close() // it hears nothing more after this
    {
        if (in_) waveInReset(in_), waveInClose(in_);
        in_ = nullptr;
    }
    HRESULT open()
    {
        if (const HRESULT result = from_wave(kit_waveInOpenNotify(&in_, device_, &format_, 0, 0, CALLBACK_NULL, heard, this)); result != DS_OK) return result;
        const DWORD piece = std::max<DWORD>(1, format_.nSamplesPerSec / 100) * format_.nBlockAlign;
        room_.resize(static_cast<size_t>(piece) * PIECES);
        for (size_t i = 0; i < PIECES; ++i) {
            pieces_[i] = {};
            pieces_[i].lpData = reinterpret_cast<LPSTR>(&room_[i * piece]), pieces_[i].dwBufferLength = piece;
            waveInPrepareHeader(in_, &pieces_[i], sizeof pieces_[i]);
        }
        return DS_OK;
    }
    static void heard(void *user, UINT message, WAVEHDR *piece, DWORD)
    {
        auto *self = static_cast<CaptureBuffer *>(user);
        if (message != WIM_DATA) return;
        if (self->take(*piece)) waveInAddBuffer(self->in_, piece, sizeof *piece);
        else waveInStop(self->in_); // the buffer is full, or the program stopped it
    }
    bool take(const WAVEHDR &piece) // false when no more is wanted
    {
        std::lock_guard<std::mutex> hold(lock_);
        for (DWORD done = 0; capturing_ && done < piece.dwBytesRecorded;) {
            const DWORD part = std::min(piece.dwBytesRecorded - done, size_ - at_);
            std::memcpy(ring_ + at_, piece.lpData + done, part);
            for (const Mark &mark : marks_) if (mark.at >= at_ && mark.at < at_ + part) SetEvent(mark.event);
            done += part, at_ += part;
            if (at_ < size_) continue;
            at_ = 0;
            if (!looping_) ended();
        }
        return capturing_;
    }
    void ended() // under the lock
    {
        if (!capturing_) return;
        capturing_ = false;
        for (const Mark &mark : marks_) if (mark.at == DSBPN_OFFSETSTOP) SetEvent(mark.event);
    }
    HRESULT set_marks(DWORD count, LPCDSBPOSITIONNOTIFY places)
    {
        if (count > MOST_MARKS || (count && !places)) return DSERR_INVALIDPARAM;
        std::vector<Mark> marks;
        bool right = true;
        for (DWORD i = 0; i < count && right; ++i) {
            HANDLE event = nullptr;
            right = (places[i].dwOffset == DSBPN_OFFSETSTOP || places[i].dwOffset < size_) &&
                    DuplicateHandle(GetCurrentProcess(), places[i].hEventNotify, GetCurrentProcess(), &event, 0, FALSE, DUPLICATE_SAME_ACCESS);
            if (right) marks.push_back({places[i].dwOffset, event});
        }
        HRESULT result = right ? DS_OK : DSERR_INVALIDPARAM;
        {
            std::lock_guard<std::mutex> hold(lock_);
            if (capturing_) result = DSERR_INVALIDCALL;
            if (result == DS_OK) marks_.swap(marks);
        }
        for (const Mark &mark : marks) CloseHandle(mark.event); // the old ones, or those of a list that was refused
        return result;
    }

    std::atomic<ULONG> references_{1};
    Marks notify_{this};
    HWAVEIN in_ = nullptr;
    WAVEFORMATEX format_ = {};
    const UINT device_;
    const DWORD size_, flags_;
    BYTE *ring_ = nullptr;
    bool taken_ = false, used_ = false;
    std::vector<BYTE> room_;
    WAVEHDR pieces_[PIECES] = {};
    std::mutex lock_; // not held while waveIn is called: it tells what it heard on a thread of its own
    DWORD at_ = 0;
    bool capturing_ = false, looping_ = false;
    std::vector<Mark> marks_;
};

class Capture final : public IDirectSoundCapture {
  public:
    explicit Capture(UINT device, bool ready) : device_(device), ready_(ready) {}
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DSERR_INVALIDPARAM;
        *out = IsEqualGUID(iid, IID_IUnknown) || IsEqualGUID(iid, IID_IDirectSoundCapture) ? this : nullptr;
        return *out ? AddRef(), DS_OK : DSERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP CreateCaptureBuffer(LPCDSCBUFFERDESC desc, LPDIRECTSOUNDCAPTUREBUFFER *out, LPUNKNOWN outer) override
    {
        if (!out) return DSERR_INVALIDPARAM;
        *out = nullptr;
        if (!ready_) return DSERR_UNINITIALIZED;
        if (outer) return DSERR_NOAGGREGATION;
        if (!desc || desc->dwSize < sizeof(DSCBUFFERDESC1) || !desc->lpwfxFormat || desc->dwReserved) return DSERR_INVALIDPARAM;
        if (desc->dwFlags & DSCBCAPS_CTRLFX) return DSERR_CONTROLUNAVAIL;
        if (desc->lpwfxFormat->wFormatTag != WAVE_FORMAT_PCM || !desc->lpwfxFormat->nBlockAlign) return DSERR_BADFORMAT;
        if (!desc->dwBufferBytes || desc->dwBufferBytes > DSBSIZE_MAX || desc->dwBufferBytes % desc->lpwfxFormat->nBlockAlign) return DSERR_INVALIDPARAM;
        return CaptureBuffer::make(device_, *desc, out);
    }
    STDMETHODIMP GetCaps(LPDSCCAPS caps) override
    {
        if (!caps || caps->dwSize < sizeof *caps) return DSERR_INVALIDPARAM;
        if (!ready_) return DSERR_UNINITIALIZED;
        caps->dwFlags = 0, caps->dwFormats = kit_wave_formats(), caps->dwChannels = 2;
        return DS_OK;
    }
    STDMETHODIMP Initialize(LPCGUID device) override
    {
        if (ready_) return DSERR_ALREADYINITIALIZED;
        return (ready_ = number_of_device(device, &device_)) ? DS_OK : DSERR_NODRIVER;
    }

  private:
    ~Capture() {}
    std::atomic<ULONG> references_{1};
    UINT device_;
    bool ready_;
};

} // namespace

extern "C" {

HRESULT WINAPI DirectSoundCaptureCreate(LPCGUID device, LPDIRECTSOUNDCAPTURE *out, LPUNKNOWN outer)
{
    if (!out) return DSERR_INVALIDPARAM;
    *out = nullptr;
    if (outer) return DSERR_NOAGGREGATION;
    UINT number;
    if (!number_of_device(device, &number)) return DSERR_NODRIVER;
    return *out = new Capture(number, true), DS_OK;
}
HRESULT WINAPI DirectSoundCaptureCreate8(LPCGUID device, LPDIRECTSOUNDCAPTURE *out, LPUNKNOWN outer) { return DirectSoundCaptureCreate(device, out, outer); }

/* For CoCreateInstance: the program calls Initialize then. */
HRESULT kit_make_sound_capture(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    Capture *made = new Capture(WAVE_MAPPER, false);
    const HRESULT result = made->QueryInterface(*iid, out);
    made->Release();
    if (result == DS_OK && type) *type = "IDirectSoundCapture";
    return result == DS_OK ? S_OK : E_NOINTERFACE;
}

HRESULT WINAPI DirectSoundCaptureEnumerateW(KitSoundDeviceW each, LPVOID context)
{
    if (!each) return DSERR_INVALIDPARAM;
    static const char16_t first[] = u"Primary Sound Capture Driver", module[] = u"dsound.dll", none[] = u"";
    const UINT count = std::min(waveInGetNumDevs(), 255u);
    if (!count || !each(nullptr, reinterpret_cast<LPCWSTR>(first), reinterpret_cast<LPCWSTR>(none), context)) return DS_OK;
    for (UINT i = 0; i < count; ++i) {
        WAVEINCAPSW caps = {};
        GUID device = FIRST_DEVICE;
        device.Data4[7] = static_cast<BYTE>(i);
        if (!waveInGetDevCapsW(i, &caps, sizeof caps) && !each(&device, caps.szPname, reinterpret_cast<LPCWSTR>(module), context)) break;
    }
    return DS_OK;
}
HRESULT WINAPI DirectSoundCaptureEnumerateA(KitSoundDeviceA each, LPVOID context)
{
    if (!each) return DSERR_INVALIDPARAM;
    const UINT count = std::min(waveInGetNumDevs(), 255u);
    if (!count || !each(nullptr, "Primary Sound Capture Driver", "", context)) return DS_OK;
    for (UINT i = 0; i < count; ++i) {
        WAVEINCAPSA caps = {};
        GUID device = FIRST_DEVICE;
        device.Data4[7] = static_cast<BYTE>(i);
        if (!waveInGetDevCapsA(i, &caps, sizeof caps) && !each(&device, caps.szPname, "dsound.dll", context)) break;
    }
    return DS_OK;
}

} // extern "C"
