/* A buffer's IDirectSoundNotify: events that are set when the play cursor comes to places in the buffer. */
#ifndef KIT_DSOUND_NOTIFY_H
#define KIT_DSOUND_NOTIFY_H

#include <dsound.h>

#include "mixer.h"

#include <vector>

/* It lives and counts as part of the buffer. */
class SoundMarks final : public IDirectSoundNotify {
  public:
    SoundMarks(IUnknown *owner, RRSound *sound) : owner_(owner), sound_(sound) {}
    ~SoundMarks();
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return owner_->QueryInterface(iid, out); }
    STDMETHODIMP_(ULONG) AddRef() override { return owner_->AddRef(); }
    STDMETHODIMP_(ULONG) Release() override { return owner_->Release(); }
    STDMETHODIMP SetNotificationPositions(DWORD count, LPCDSBPOSITIONNOTIFY positions) override;

  private:
    IUnknown *owner_;
    RRSound *sound_;
    std::vector<HANDLE> events_; /* the kit's own handles for them: a program may close its own at any time */
};

#endif
