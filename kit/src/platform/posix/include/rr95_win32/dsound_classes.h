/* The DirectSound interfaces as C++ sees them: the same methods in the same order as the C tables. */
#ifndef RR95_WIN32_DSOUND_CLASSES_H
#define RR95_WIN32_DSOUND_CLASSES_H

struct IDirectSound : public IUnknown {
    STDMETHOD(CreateSoundBuffer)(LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER *buffer, LPUNKNOWN outer) PURE;
    STDMETHOD(GetCaps)(LPDSCAPS caps) PURE;
    STDMETHOD(DuplicateSoundBuffer)(LPDIRECTSOUNDBUFFER original, LPDIRECTSOUNDBUFFER *duplicate) PURE;
    STDMETHOD(SetCooperativeLevel)(HWND hwnd, DWORD level) PURE;
    STDMETHOD(Compact)() PURE;
    STDMETHOD(GetSpeakerConfig)(LPDWORD config) PURE;
    STDMETHOD(SetSpeakerConfig)(DWORD config) PURE;
    STDMETHOD(Initialize)(LPCGUID guid) PURE;
};

struct IDirectSoundBuffer : public IUnknown {
    STDMETHOD(GetCaps)(LPDSBCAPS caps) PURE;
    STDMETHOD(GetCurrentPosition)(LPDWORD play, LPDWORD write) PURE;
    STDMETHOD(GetFormat)(LPWAVEFORMATEX format, DWORD size, LPDWORD written) PURE;
    STDMETHOD(GetVolume)(LPLONG volume) PURE;
    STDMETHOD(GetPan)(LPLONG pan) PURE;
    STDMETHOD(GetFrequency)(LPDWORD frequency) PURE;
    STDMETHOD(GetStatus)(LPDWORD status) PURE;
    STDMETHOD(Initialize)(LPDIRECTSOUND sound, LPCDSBUFFERDESC desc) PURE;
    STDMETHOD(Lock)(DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second,
                    LPDWORD second_bytes, DWORD flags) PURE;
    STDMETHOD(Play)(DWORD reserved, DWORD priority, DWORD flags) PURE;
    STDMETHOD(SetCurrentPosition)(DWORD position) PURE;
    STDMETHOD(SetFormat)(LPCWAVEFORMATEX format) PURE;
    STDMETHOD(SetVolume)(LONG volume) PURE;
    STDMETHOD(SetPan)(LONG pan) PURE;
    STDMETHOD(SetFrequency)(DWORD frequency) PURE;
    STDMETHOD(Stop)() PURE;
    STDMETHOD(Unlock)(LPVOID first, DWORD first_bytes, LPVOID second, DWORD second_bytes) PURE;
    STDMETHOD(Restore)() PURE;
};

#endif
