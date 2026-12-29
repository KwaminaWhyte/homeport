// Direct3D 3 to 7 have no library of their own: a program asks DirectDraw for them by an identifier. One that does not is a
// 2D game, and nothing of the 3D is started for it. survey.py decides the same way, before a conversion.
#include "bridge_ddraw.h"

extern "C" const unsigned char kit_program_resources[]; // the program's file
extern "C" const size_t kit_program_resources_size;

struct File {
    const unsigned char *data;
    size_t size;

    template <class T> T number(size_t at) const
    {
        T found = 0;
        if (at + sizeof found <= size) std::memcpy(&found, data + at, sizeof found);
        return found;
    }
    size_t find(const void *what, size_t bytes, size_t from = 0) const // or size
    {
        const void *found = from < size ? memmem(data + from, size - from, what, bytes) : nullptr;
        return found ? static_cast<size_t>(static_cast<const unsigned char *>(found) - data) : size;
    }
    uint32_t address(size_t offset) const // that the file's own code has for a place in it
    {
        size_t pe = number<uint32_t>(0x3c), section = pe + 24 + number<uint16_t>(pe + 20);
        for (unsigned i = number<uint16_t>(pe + 6); i; --i, section += 40) {
            size_t start = number<uint32_t>(section + 20), length = number<uint32_t>(section + 16);
            if (offset >= start && offset < start + length)
                return static_cast<uint32_t>(offset - start) + number<uint32_t>(section + 12) + number<uint32_t>(pe + 52);
        }
        return 0;
    }
    bool names_direct3d() const
    {
        static const char *const versions[] = {"IDirect3D", "IDirect3D2", "IDirect3D3", "IDirect3D7"};
        // Microsoft's library of identifiers may have come in whole. No program asks for a light by its identifier, so where
        // that is there, only identifiers that the program points to count.
        const bool whole = find(com_type_iid("IDirect3DLight"), sizeof(GUID)) != size;
        for (const char *version : versions) {
            const GUID *iid = com_type_iid(version);
            for (size_t at = find(iid, sizeof *iid); at != size; at = find(iid, sizeof *iid, at + 1)) {
                uint32_t place = address(at);
                if (!whole || (place && find(&place, sizeof place) != size)) return true;
            }
        }
        return false;
    }
};

bool program_names_direct3d()
{
    if (File{kit_program_resources, kit_program_resources_size}.names_direct3d()) return true;
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (File{guest_modules[i].data, guest_modules[i].size}.names_direct3d()) return true;
    }
    return false;
}
