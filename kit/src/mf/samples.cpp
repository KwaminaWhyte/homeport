/* Buffers, samples and types of Media Foundation. */
#include "mf.h"

#include <cstring>

namespace mf {

namespace {

class Buffer final : public IMFMediaBuffer, public IMF2DBuffer, public Counted {
  public:
    Buffer(BYTE *data, size_t size, LONG pitch) : data_(data), size_(static_cast<DWORD>(size)), pitch_(pitch) { memset(data_, 0, size); }
    ~Buffer() override { kit_mf_host()->give(data_); }
    COUNTED
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IMFMediaBuffer) *out = static_cast<IMFMediaBuffer *>(this);
        else if (iid == IID_IMF2DBuffer && pitch_) *out = static_cast<IMF2DBuffer *>(this);
        else return *out = nullptr, E_NOINTERFACE;
        return more(), S_OK;
    }
    STDMETHODIMP Lock(BYTE **data, DWORD *room, DWORD *length) override
    {
        if (!data) return E_POINTER;
        *data = data_;
        if (room) *room = size_;
        if (length) *length = length_;
        return S_OK;
    }
    STDMETHODIMP Unlock() override { return S_OK; }
    STDMETHODIMP GetCurrentLength(DWORD *length) override { return length ? *length = length_, S_OK : E_POINTER; }
    STDMETHODIMP SetCurrentLength(DWORD length) override { return length > size_ ? E_INVALIDARG : (length_ = length, S_OK); }
    STDMETHODIMP GetMaxLength(DWORD *room) override { return room ? *room = size_, S_OK : E_POINTER; }

    STDMETHODIMP Lock2D(BYTE **first_line, LONG *pitch) override { return *first_line = data_, *pitch = pitch_, S_OK; }
    STDMETHODIMP Unlock2D() override { return S_OK; }
    STDMETHODIMP GetScanline0AndPitch(BYTE **first_line, LONG *pitch) override { return Lock2D(first_line, pitch); }
    STDMETHODIMP IsContiguousFormat(BOOL *contiguous) override { return *contiguous = TRUE, S_OK; }
    STDMETHODIMP GetContiguousLength(DWORD *length) override { return *length = length_, S_OK; }
    STDMETHODIMP ContiguousCopyTo(BYTE *to, DWORD room) override { return room < length_ ? MF_E_BUFFERTOOSMALL : (memcpy(to, data_, length_), S_OK); }
    STDMETHODIMP ContiguousCopyFrom(const BYTE *from, DWORD size) override { return size > size_ ? MF_E_BUFFERTOOSMALL : (memcpy(data_, from, size), length_ = size, S_OK); }

  private:
    BYTE *data_;
    DWORD size_;
    DWORD length_ = 0;
    LONG pitch_;
};

DWORD length_of(IMFMediaBuffer *buffer)
{
    DWORD length = 0;
    call(buffer, 5, &length);
    return length;
}

class Sample final : public Attributes<IMFSample> {
  public:
    std::vector<Held<IMFMediaBuffer>> buffers;
    LONGLONG time = -1, duration = -1;

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (iid != IID_IUnknown && iid != IID_IMFAttributes && iid != IID_IMFSample) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFSample *>(this), more(), S_OK;
    }
    STDMETHODIMP GetSampleFlags(DWORD *flags) override { return *flags = flags_, S_OK; }
    STDMETHODIMP SetSampleFlags(DWORD flags) override { return flags_ = flags, S_OK; }
    STDMETHODIMP GetSampleTime(LONGLONG *out) override { return time < 0 ? MF_E_NO_SAMPLE_TIMESTAMP : (*out = time, S_OK); }
    STDMETHODIMP SetSampleTime(LONGLONG value) override { return time = value, S_OK; }
    STDMETHODIMP GetSampleDuration(LONGLONG *out) override { return duration < 0 ? MF_E_NO_SAMPLE_DURATION : (*out = duration, S_OK); }
    STDMETHODIMP SetSampleDuration(LONGLONG value) override { return duration = value, S_OK; }
    STDMETHODIMP GetBufferCount(DWORD *count) override { return *count = static_cast<DWORD>(buffers.size()), S_OK; }
    STDMETHODIMP GetBufferByIndex(DWORD index, IMFMediaBuffer **buffer) override { return index >= buffers.size() ? E_INVALIDARG : (*buffer = buffers[index].given(), S_OK); }
    STDMETHODIMP ConvertToContiguousBuffer(IMFMediaBuffer **buffer) override
    {
        if (buffers.empty()) return E_UNEXPECTED;
        if (buffers.size() > 1) {
            DWORD length = 0;
            GetTotalLength(&length);
            Held<IMFMediaBuffer> all(make_buffer(length), true);
            if (!all) return E_OUTOFMEMORY;
            if (const HRESULT result = CopyToBuffer(all.get())) return result;
            buffers.assign(1, all);
        }
        return buffer ? *buffer = buffers[0].given(), S_OK : S_OK;
    }
    STDMETHODIMP AddBuffer(IMFMediaBuffer *buffer) override { return buffer ? buffers.emplace_back(buffer), S_OK : E_INVALIDARG; }
    STDMETHODIMP RemoveBufferByIndex(DWORD index) override { return index >= buffers.size() ? E_INVALIDARG : (buffers.erase(buffers.begin() + index), S_OK); }
    STDMETHODIMP RemoveAllBuffers() override { return buffers.clear(), S_OK; }
    STDMETHODIMP GetTotalLength(DWORD *length) override
    {
        *length = 0;
        for (const auto &buffer : buffers) *length += length_of(buffer.get());
        return S_OK;
    }
    STDMETHODIMP CopyToBuffer(IMFMediaBuffer *to) override
    {
        BYTE *out = nullptr;
        DWORD room = 0, all = 0;
        GetTotalLength(&all);
        if (!to) return E_POINTER;
        if (const auto result = static_cast<HRESULT>(call(to, 3, &out, &room, nullptr))) return result;
        if (room >= all) {
            for (const auto &buffer : buffers) {
                BYTE *from = nullptr;
                DWORD length = 0;
                if (call(buffer.get(), 3, &from, nullptr, &length)) continue;
                memcpy(out, from, length), out += length;
                call(buffer.get(), 4);
            }
        }
        call(to, 4);
        return room < all ? MF_E_BUFFERTOOSMALL : static_cast<HRESULT>(call(to, 6, all));
    }

  private:
    DWORD flags_ = 0;
};

class Bare final : public Attributes<IMFAttributes> {
  public:
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (iid != IID_IUnknown && iid != IID_IMFAttributes) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<IMFAttributes *>(this), more(), S_OK;
    }
};

}

STDMETHODIMP MediaType::QueryInterface(REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (iid != IID_IUnknown && iid != IID_IMFAttributes && iid != IID_IMFMediaType) return *out = nullptr, E_NOINTERFACE;
    return *out = static_cast<IMFMediaType *>(this), more(), S_OK;
}

STDMETHODIMP MediaType::IsCompressedFormat(BOOL *compressed)
{
    UINT32 independent = 0;
    GetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, &independent);
    return *compressed = !independent, S_OK;
}

STDMETHODIMP MediaType::IsEqual(IMFMediaType *other, DWORD *flags)
{
    GUID ours = {}, theirs = {};
    BOOL same = FALSE;
    *flags = 0;
    if (!other || GetMajorType(&ours) || call(other, 10, &MF_MT_MAJOR_TYPE, &theirs)) return E_INVALIDARG;
    if (ours == theirs) *flags |= MF_MEDIATYPE_EQUAL_MAJOR_TYPES;
    if (!GetGUID(MF_MT_SUBTYPE, &ours) && !call(other, 10, &MF_MT_SUBTYPE, &theirs) && ours == theirs) *flags |= MF_MEDIATYPE_EQUAL_FORMAT_TYPES;
    Compare(other, MF_ATTRIBUTES_MATCH_ALL_ITEMS, &same);
    if (same) *flags |= MF_MEDIATYPE_EQUAL_FORMAT_DATA | MF_MEDIATYPE_EQUAL_FORMAT_USER_DATA;
    return *flags == 15 ? S_OK : S_FALSE;
}

IMFMediaBuffer *make_buffer(size_t size, LONG pitch)
{
    auto *data = size < 1u << 31 ? static_cast<BYTE *>(kit_mf_host()->take(size ? size : 1)) : nullptr;
    return data ? new Buffer(data, size, pitch) : nullptr;
}

IMFSample *make_sample(IMFMediaBuffer *buffer, LONGLONG time, LONGLONG duration)
{
    auto *sample = new Sample;
    sample->buffers.emplace_back(buffer, true);
    sample->time = time, sample->duration = duration;
    sample->SetUINT32(MFSampleExtension_CleanPoint, TRUE);
    return sample;
}

}

using namespace mf;

HRESULT WINAPI MFCreateAttributes(IMFAttributes **out, UINT32) { return out ? *out = new Bare, S_OK : E_POINTER; }
HRESULT WINAPI MFCreateMediaType(IMFMediaType **out) { return out ? *out = new MediaType, S_OK : E_POINTER; }
HRESULT WINAPI MFCreateSample(IMFSample **out) { return out ? *out = new Sample, S_OK : E_POINTER; }
HRESULT WINAPI MFCreateMemoryBuffer(DWORD size, IMFMediaBuffer **out) { return !out ? E_POINTER : (*out = make_buffer(size)) ? S_OK : E_OUTOFMEMORY; }
HRESULT WINAPI MFCreateAlignedMemoryBuffer(DWORD size, DWORD, IMFMediaBuffer **out) { return MFCreateMemoryBuffer(size, out); } /* the Mac's memory is aligned to 16 bytes */
