// Shared pieces of the bridges to DirectDraw and Direct3D 3 to 7. Each version of an interface is an object of its own with its
// own table, in the kit as well as in the library that adds the 3D, so each is called through its own declaration.
#ifndef BRIDGE_DDRAW_H
#define BRIDGE_DDRAW_H

#include "bridge.h"

#include <ddraw.h>

// An object given to a method as another version than it is, which C programs do with a cast: all versions of an object look
// the same there on Windows. The kit gets the version it asks for. held is that version's reference, for after the call.
IUnknown *com_version(uint32_t address, const char *type, IUnknown **held);

template <class T> struct VersionArgument {
    uint32_t value;
    IUnknown *held = nullptr;
    T *get() { return static_cast<T *>(com_version(value, interface_name<T>(), &held)); }
    void done()
    {
        if (held) held->Release();
    }
};
#define COM_VERSION(T) COM_INTERFACE(T) \
    template <> struct Argument<T *, false> : VersionArgument<T> {}

COM_VERSION(IDirectDraw);
COM_VERSION(IDirectDraw2);
COM_VERSION(IDirectDraw4);
COM_VERSION(IDirectDraw7);
COM_VERSION(IDirectDrawSurface);
COM_VERSION(IDirectDrawSurface2);
COM_VERSION(IDirectDrawSurface3);
COM_VERSION(IDirectDrawSurface4);
COM_VERSION(IDirectDrawSurface7);
COM_INTERFACE(IDirectDrawPalette)
COM_INTERFACE(IDirectDrawClipper)

COM_INTERFACE(IDirectDrawGammaControl)
COM_INTERFACE(IDirectDrawColorControl)

SAME_LAYOUT(DDSCAPS, 4);
SAME_LAYOUT(DDSCAPS2, 16);
SAME_LAYOUT(DDCOLORKEY, 8);
SAME_LAYOUT(DDPIXELFORMAT, 32);
SAME_LAYOUT(DDGAMMARAMP, 1536);
SAME_LAYOUT(DDCOLORCONTROL, 40);

// The 32-bit descriptions: 9 numbers, the address of the pixels, then the rest. The second has 16 more bytes, for cubes,
// managed textures and texture stages. A program may give either size to any version.
enum : uint32_t { DESC_SIZE = 108, DESC2_SIZE = 124, DESC_PIXELS = 36, DESC_REST = 40 };
template <class Desc> struct GuestDesc {
    static constexpr uint32_t SIZE = sizeof(Desc) == sizeof(DDSURFACEDESC2) ? DESC2_SIZE : DESC_SIZE;
    static constexpr size_t REST = offsetof(Desc, lpSurface) + sizeof(void *);
    static_assert(offsetof(Desc, dwReserved) == 32 && sizeof(Desc) - REST >= SIZE - DESC_REST);

    static bool size_is_right(uint32_t at) { return M32(at) == DESC_SIZE || M32(at) == DESC2_SIZE; }
    static void read(uint32_t at, Desc &desc)
    {
        if (!size_is_right(at)) { // the kit answers that it is wrong
            desc.dwSize = 1;
            return;
        }
        uint32_t size = std::min(M32(at) + 0, SIZE);
        std::memcpy(&desc, &M8(at), DESC_PIXELS);
        std::memcpy(reinterpret_cast<char *>(&desc) + REST, &M8(at + DESC_REST), size - DESC_REST);
        desc.lpSurface = desc.dwFlags & DDSD_LPSURFACE && M32(at + DESC_PIXELS) ? pointer(M32(at + DESC_PIXELS)) : nullptr;
        desc.dwSize = sizeof desc;
    }
    static void write(uint32_t at, const Desc &desc) // its size is there already; the address of the pixels stays, unless it can be told
    {
        if (!size_is_right(at)) return;
        uint32_t whole = M32(at), size = std::min(whole, SIZE);
        std::memcpy(&M8(at + 4), &desc.dwFlags, DESC_PIXELS - 4);
        std::memcpy(&M8(at + DESC_REST), reinterpret_cast<const char *>(&desc) + REST, size - DESC_REST);
        if (whole > size) std::memset(&M8(at + size), 0, whole - size);
        if (desc.dwFlags & DDSD_LPSURFACE && in_guest(desc.lpSurface)) M32(at + DESC_PIXELS) = guest_address(desc.lpSurface);
    }
};
template <class Desc> struct DescArgument {
    uint32_t value;
    Desc desc = {};
    Desc *get()
    {
        if (!value) return nullptr;
        GuestDesc<Desc>::read(value, desc);
        return &desc;
    }
    void done()
    {
        if (value) GuestDesc<Desc>::write(value, desc);
    }
};
template <> struct Argument<LPDDSURFACEDESC, false> : DescArgument<DDSURFACEDESC> {};
template <> struct Argument<LPDDSURFACEDESC2, false> : DescArgument<DDSURFACEDESC2> {};

// Texts and GUIDs that callbacks are told of. Programs keep the addresses, so each stays, once.
uint32_t kept_copy(const void *data, size_t size);
template <class Char> uint32_t kept_text(const Char *text)
{
    size_t length = 0; // char_traits would call the Mac's wcslen, which counts characters of 32 bits
    while (text && text[length]) ++length;
    return kept_copy(text, text ? (length + 1) * sizeof(Char) : 0);
}
bool program_names_direct3d(); // whether the program asks for Direct3D 3 to 7
HRESULT ddraw_create_instance(const GUID &clsid, IUnknown *outer, const GUID &iid, void **out); // CoCreateInstance

// A program's callback, for one call that lists something. room is lent to it for what it is told of.
struct Listener {
    uint32_t callback, context, room;
    Listener(uint32_t callback_, uint32_t context_, uint32_t size) : callback(callback_), context(context_), room(size ? guest_alloc(size) : 0) {}
    ~Listener() { guest_free(room); }
    Listener(const Listener &) = delete;
    template <size_t N> HRESULT tell(const uint32_t (&arguments)[N]) const { return static_cast<HRESULT>(guest_callback(callback, arguments, N)); }

    template <class Desc> void describe(const Desc &desc) const
    {
        M32(room) = GuestDesc<Desc>::SIZE, M32(room + DESC_PIXELS) = 0;
        GuestDesc<Desc>::write(room, desc);
    }
    template <class Desc> static HRESULT CALLBACK desc(Desc *found, LPVOID to)
    {
        auto listener = static_cast<const Listener *>(to);
        listener->describe(*found);
        return listener->tell({listener->room, listener->context});
    }
    template <class Surface, class Desc> static HRESULT CALLBACK surface(Surface *found, Desc *desc, LPVOID to)
    {
        auto listener = static_cast<const Listener *>(to);
        listener->describe(*desc);
        return listener->tell({found ? com_number(found, interface_name<Surface>()) : 0, listener->room, listener->context});
    }
};

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}

#endif
