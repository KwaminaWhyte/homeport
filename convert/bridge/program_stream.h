// Streams that a 32-bit program hands to the kit, for pictures.
#pragma once
#include "com_guest.h"

#include <wincodec.h>

#include <algorithm>
#include <atomic>

COM_INTERFACE(IWICStream)

namespace {

// A stream that is not of WIC: one of the program's own, or one in memory from CreateStreamOnHGlobal. Its methods are called in the program.
class ProgramStream final : public IStream {
  public:
    explicit ProgramStream(uint32_t object) : object_(object) { com_guest_call(object_, 1, nullptr, 0); }
    ProgramStream(const ProgramStream &) = delete;
    ProgramStream &operator=(const ProgramStream &) = delete;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override { return out ? *out = nullptr, E_NOINTERFACE : E_POINTER; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE Read(void *data, ULONG bytes, ULONG *read) override
    {
        const Place place(bytes);
        if (!place.at) return E_OUTOFMEMORY;
        const uint32_t arguments[] = {place.at + 8, bytes, place.at};
        const HRESULT result = call(3, arguments, 3);
        const ULONG got = std::min(static_cast<ULONG>(M32(place.at)), bytes);
        if (SUCCEEDED(result)) std::memcpy(data, &M8(place.at + 8), got);
        if (read) *read = SUCCEEDED(result) ? got : 0;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Write(const void *data, ULONG bytes, ULONG *written) override
    {
        const Place place(bytes);
        if (!place.at) return E_OUTOFMEMORY;
        std::memcpy(&M8(place.at + 8), data, bytes);
        const uint32_t arguments[] = {place.at + 8, bytes, place.at};
        const HRESULT result = call(4, arguments, 3);
        if (written) *written = M32(place.at);
        return result;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *position) override
    {
        const Place place(0);
        if (!place.at) return E_OUTOFMEMORY;
        const uint32_t arguments[] = {static_cast<uint32_t>(move.QuadPart), static_cast<uint32_t>(move.QuadPart >> 32), static_cast<uint32_t>(origin), place.at};
        const HRESULT result = call(5, arguments, 4);
        if (position) position->QuadPart = M64(place.at);
        return result;
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER size) override
    {
        const uint32_t arguments[] = {static_cast<uint32_t>(size.QuadPart), static_cast<uint32_t>(size.QuadPart >> 32)};
        return call(6, arguments, 2);
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD flags) override
    {
        const uint32_t arguments[] = {static_cast<uint32_t>(flags)};
        return call(8, arguments, 1);
    }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG *, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Clone(IStream **) override { return E_NOTIMPL; }

  private:
    struct Place { // eight bytes for the answer, then those that are read or written
        explicit Place(uint32_t bytes) : at(guest_alloc(bytes + 8)) { if (at) M64(at) = 0; }
        Place(const Place &) = delete;
        Place &operator=(const Place &) = delete;
        ~Place() { if (at) guest_free(at); }
        uint32_t at;
    };
    ~ProgramStream() { com_guest_call(object_, 2, nullptr, 0); }
    HRESULT call(uint32_t slot, const uint32_t *arguments, int count) const
    {
        uint32_t result = 0;
        return com_guest_call(object_, slot, arguments, count, &result) ? static_cast<HRESULT>(static_cast<int32_t>(result)) : E_FAIL;
    }
    uint32_t object_;
    std::atomic<ULONG> references_{1};
};

class StreamOf { // the stream at an address of the program, for one call
  public:
    explicit StreamOf(uint32_t address)
    {
        if (!address) return;
        const char *type = com_type(address);
        if (type && !std::strcmp(type, "IWICStream")) stream_ = static_cast<IWICStream *>(com_object(address)), stream_->AddRef();
        else if (com_guest_is_object(address)) stream_ = new ProgramStream(address);
    }
    StreamOf(const StreamOf &) = delete;
    StreamOf &operator=(const StreamOf &) = delete;
    ~StreamOf() { if (stream_) stream_->Release(); }
    IStream *get() const { return stream_; }

  private:
    IStream *stream_ = nullptr;
};

} // namespace
