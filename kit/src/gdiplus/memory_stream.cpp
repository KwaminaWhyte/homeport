/* A stream over bytes in memory. */
#include <shlwapi.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

struct StreamBytes {
    std::mutex mutex;
    std::vector<BYTE> bytes;
};
static const GUID SEQUENTIAL = {0x0c733a30, 0x2a1c, 0x11ce, {0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d}};
static const GUID STREAM = {0x0000000c, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const HRESULT INVALID_FUNCTION = (HRESULT)0x80030001, INVALID_POINTER = (HRESULT)0x80030009, MEDIUM_FULL = (HRESULT)0x80030070; /* STG_E_... */

class MemoryStream final : public IStream {
  public:
    MemoryStream(std::shared_ptr<StreamBytes> bytes, uint64_t place) : all_(std::move(bytes)), place_(place) {}
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool known = iid == STREAM || iid == SEQUENTIAL || iid == IID_IUnknown;
        *out = known ? static_cast<IStream *>(this) : nullptr;
        return known ? (AddRef(), S_OK) : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP Read(void *data, ULONG bytes, ULONG *read) override
    {
        if (read) *read = 0;
        if (!data) return INVALID_POINTER;
        std::lock_guard<std::mutex> hold(all_->mutex);
        const uint64_t size = all_->bytes.size(), left = place_ < size ? size - place_ : 0;
        const ULONG got = (ULONG)std::min<uint64_t>(left, bytes);
        if (got) memcpy(data, all_->bytes.data() + place_, got);
        place_ += got;
        if (read) *read = got;
        return got == bytes ? S_OK : S_FALSE;
    }
    STDMETHODIMP Write(const void *data, ULONG bytes, ULONG *written) override
    {
        if (written) *written = 0;
        if (!data) return INVALID_POINTER;
        std::lock_guard<std::mutex> hold(all_->mutex);
        if (place_ + bytes > 0xffffffffu) return MEDIUM_FULL;
        if (place_ + bytes > all_->bytes.size()) all_->bytes.resize((size_t)(place_ + bytes));
        if (bytes) memcpy(all_->bytes.data() + place_, data, bytes);
        place_ += bytes;
        if (written) *written = bytes;
        return S_OK;
    }
    STDMETHODIMP Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *position) override
    {
        std::lock_guard<std::mutex> hold(all_->mutex);
        if (origin > STREAM_SEEK_END) return INVALID_FUNCTION;
        const int64_t from = origin == STREAM_SEEK_SET ? 0 : origin == STREAM_SEEK_CUR ? (int64_t)place_ : (int64_t)all_->bytes.size(), to = from + move.QuadPart;
        if (to < 0 || to > 0xffffffffll) return INVALID_FUNCTION;
        place_ = (uint64_t)to;
        if (position) position->QuadPart = place_;
        return S_OK;
    }
    STDMETHODIMP SetSize(ULARGE_INTEGER size) override
    {
        std::lock_guard<std::mutex> hold(all_->mutex);
        if (size.QuadPart > 0xffffffffu) return INVALID_FUNCTION;
        all_->bytes.resize((size_t)size.QuadPart);
        return S_OK;
    }
    STDMETHODIMP CopyTo(IStream *to, ULARGE_INTEGER bytes, ULARGE_INTEGER *read, ULARGE_INTEGER *written) override
    {
        if (read) read->QuadPart = 0;
        if (written) written->QuadPart = 0;
        if (!to) return INVALID_POINTER;
        std::vector<BYTE> copy;
        {
            std::lock_guard<std::mutex> hold(all_->mutex);
            const uint64_t size = all_->bytes.size(), left = place_ < size ? size - place_ : 0, count = std::min<uint64_t>(left, bytes.QuadPart);
            if (count) copy.assign(all_->bytes.begin() + (ptrdiff_t)place_, all_->bytes.begin() + (ptrdiff_t)(place_ + count));
            place_ += count;
        }
        ULONG done = 0;
        const HRESULT result = copy.empty() ? S_OK : to->Write(copy.data(), (ULONG)copy.size(), &done);
        if (read) read->QuadPart = copy.size();
        if (written) written->QuadPart = done;
        return result;
    }
    STDMETHODIMP Commit(DWORD) override { return S_OK; }
    STDMETHODIMP Revert() override { return S_OK; }
    STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return INVALID_FUNCTION; }
    STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return INVALID_FUNCTION; }
    STDMETHODIMP Stat(STATSTG *stat, DWORD) override
    {
        if (!stat) return INVALID_POINTER;
        std::lock_guard<std::mutex> hold(all_->mutex);
        *stat = {};
        stat->type = 2; /* STGTY_STREAM */
        stat->cbSize.QuadPart = all_->bytes.size();
        stat->grfMode = 2; /* STGM_READWRITE */
        return S_OK;
    }
    STDMETHODIMP Clone(IStream **copy) override
    {
        if (!copy) return INVALID_POINTER;
        std::lock_guard<std::mutex> hold(all_->mutex);
        *copy = new MemoryStream(all_, place_);
        return S_OK;
    }

  private:
    std::atomic<ULONG> references_{1};
    std::shared_ptr<StreamBytes> all_;
    uint64_t place_;
};

IStream *WINAPI SHCreateMemStream(const BYTE *data, UINT bytes)
{
    if (!data && bytes) return nullptr;
    auto all = std::make_shared<StreamBytes>();
    if (bytes) all->bytes.assign(data, data + bytes);
    return new MemoryStream(all, 0);
}
