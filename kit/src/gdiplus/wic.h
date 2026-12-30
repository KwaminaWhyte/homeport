/* What the parts of the Windows Imaging Component share. */
#ifndef KIT_GDIPLUS_WIC_H
#define KIT_GDIPLUS_WIC_H

#include <wincodec.h>

#include <atomic>
#include <initializer_list>
#include <memory>
#include <vector>

#include "files.h"

/* A way to lay out a pixel. Everything is changed from one to another through blue, green, red, alpha, not multiplied. */
struct WicFormat {
    const GUID *id;
    unsigned bytes;
    int blue, green, red, alpha; /* the place of each, -1 when it has none */
    bool multiplied;             /* the colours are, by alpha */
};
const WicFormat *kit_wic_format(REFGUID id); /* null when the kit does not have it */
void kit_wic_to_plain(const WicFormat &format, const BYTE *from, BYTE *to, size_t pixels);
void kit_wic_from_plain(const WicFormat &format, const BYTE *from, BYTE *to, size_t pixels);
bool kit_wic_read_all(IStream *stream, std::vector<BYTE> &bytes); /* from where the stream is to its end */
HRESULT kit_wic_refuse(const char *what, void **out = nullptr);   /* says once that the kit does not have it */
IWICStream *kit_wic_stream();
HRESULT kit_wic_encoder(REFGUID container, IWICBitmapEncoder **out);

template <class I> class WicObject : public I { /* the three methods that every object has */
  public:
    explicit WicObject(std::initializer_list<const GUID *> known) : known_(known) {}
    WicObject(const WicObject &) = delete;
    WicObject &operator=(const WicObject &) = delete;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        bool has = iid == IID_IUnknown;
        for (const GUID *id : known_) has = has || iid == *id;
        if (!has) return E_NOINTERFACE;
        this->AddRef();
        *out = static_cast<I *>(this);
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }

  protected:
    virtual ~WicObject() = default;

  private:
    std::vector<const GUID *> known_;
    std::atomic<ULONG> references_{1};
};

template <class T> class WicHeld { /* an object of another, kept as long as this lives */
  public:
    WicHeld() = default;
    WicHeld(const WicHeld &) = delete;
    WicHeld &operator=(const WicHeld &) = delete;
    ~WicHeld() { keep(nullptr); }
    void keep(T *it)
    {
        if (it) it->AddRef();
        if (it_) it_->Release();
        it_ = it;
    }
    T *operator->() const { return it_; }
    T *get() const { return it_; }
    explicit operator bool() const { return it_ != nullptr; }

  private:
    T *it_ = nullptr;
};

#endif
