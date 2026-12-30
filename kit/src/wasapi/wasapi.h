/* What the devices and the clients of WASAPI share. */
#ifndef KIT_WASAPI_H
#define KIT_WASAPI_H

#include <audioclient.h>
#include <mmdeviceapi.h>

#include <atomic>

namespace wasapi {

enum { PERIODS = 100 }; /* a second: Windows' sound engine takes 10 ms at a time */

struct Mix { int rate, channels; }; /* what the Mac's device plays: in a virtual clock 48000 and 2 */
Mix mix();
bool any_device();
WAVEFORMATEXTENSIBLE mix_format();
WAVEFORMATEX *lasting(const WAVEFORMATEXTENSIBLE &format); /* the program frees it with CoTaskMemFree */

HRESULT make_client(REFIID iid, void **out);

class Counted { /* the count of an object that begins with one reference */
  public:
    ULONG more() { return ++references_; }
    template <class T> static ULONG less(T *object)
    {
        const ULONG left = --object->references_;
        if (!left) delete object;
        return left;
    }

  private:
    std::atomic<ULONG> references_{1};
};
#define COUNTED(Class) \
    STDMETHODIMP_(ULONG) AddRef() override { return more(); } \
    STDMETHODIMP_(ULONG) Release() override { return less(this); }

}

#endif
