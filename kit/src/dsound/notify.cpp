#include "notify.h"
#include "../window/clock.h"

static const DWORD MOST = 100000; /* DSBNOTIFICATIONS_MAX */

static void close_all(std::vector<HANDLE> &events)
{
    for (HANDLE event : events) CloseHandle(event);
    events.clear();
}

SoundMarks::~SoundMarks()
{
    rr_sound_set_marks(sound_, NULL, 0, NULL);
    close_all(events_);
}

STDMETHODIMP SoundMarks::SetNotificationPositions(DWORD count, LPCDSBPOSITIONNOTIFY positions)
{
    if (count > MOST || (count && !positions)) return DSERR_INVALIDPARAM;
    if (rr_sound_playing(sound_, NULL)) return DSERR_INVALIDCALL; /* the buffer must be stopped */
    std::vector<HANDLE> events;
    std::vector<RRMark> marks;
    HRESULT result = DS_OK;
    for (DWORD i = 0; i < count && result == DS_OK; ++i) {
        HANDLE event = NULL;
        const DSBPOSITIONNOTIFY &place = positions[i];
        if ((place.dwOffset != DSBPN_OFFSETSTOP && place.dwOffset >= rr_sound_bytes(sound_)) ||
            !DuplicateHandle(GetCurrentProcess(), place.hEventNotify, GetCurrentProcess(), &event, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            result = DSERR_INVALIDPARAM;
            break;
        }
        events.push_back(event), marks.push_back({place.dwOffset, event});
    }
    if (result == DS_OK && !rr_sound_set_marks(sound_, marks.data(), count, [](void *event) { SetEvent(event); })) result = DSERR_OUTOFMEMORY;
    if (result == DS_OK) events_.swap(events);
    if (result == DS_OK && count) kit_clock_step = 5; /* a thread that waits for a place wakes soon after it */
    close_all(events); /* the old ones, or those of a list that was refused */
    return result;
}
