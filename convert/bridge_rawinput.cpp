// Raw input. A 32-bit program's structures have a shorter header, of 16 bytes, and shorter handles; what follows the
// header is the same. The handle in WM_INPUT is a small number that goes through as it is.
#include "bridge.h"

#include <algorithm>
#include <vector>

static const uint32_t NOT_DONE = 0xffffffffu, DEVICE = 12, LISTED = 8, HEADER = 16;
static const uint32_t LONGER = sizeof(RAWINPUTHEADER) - HEADER;
static_assert(sizeof(RAWINPUTHEADER) == 24 && sizeof(RAWMOUSE) == 24 && sizeof(RAWKEYBOARD) == 16 && sizeof(RAWINPUT) == 48, "as in a 64-bit program");
static_assert(sizeof(RID_DEVICE_INFO) == 32, "the same in both");

static uint32_t refuse(DWORD error)
{
    SetLastError(error);
    return NOT_DONE;
}

static void bridge_RegisterRawInputDevices(Cpu *c)
{
    uint32_t in = argument(c, 0), count = argument(c, 1);
    if (!in || argument(c, 2) != DEVICE || count > 0xffff) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 3);
    }
    std::vector<RAWINPUTDEVICE> devices(count);
    for (RAWINPUTDEVICE &device : devices) {
        device.usUsagePage = M16(in), device.usUsage = M16(in + 2), device.dwFlags = M32(in + 4), device.hwndTarget = take<HWND>(M32(in + 8));
        in += DEVICE;
    }
    finish(c, static_cast<uint32_t>(RegisterRawInputDevices(devices.data(), count, sizeof(RAWINPUTDEVICE))), 3);
}

static void bridge_GetRegisteredRawInputDevices(Cpu *c)
{
    uint32_t out = argument(c, 0), count = argument(c, 1);
    if (!count || argument(c, 2) != DEVICE) return finish(c, refuse(ERROR_INVALID_PARAMETER), 3);
    UINT there = 0;
    GetRegisteredRawInputDevices(nullptr, &there, sizeof(RAWINPUTDEVICE));
    std::vector<RAWINPUTDEVICE> devices(there + 1);
    UINT room = out ? std::min<UINT>(M32(count), there + 1) : 0;
    UINT result = GetRegisteredRawInputDevices(out ? devices.data() : nullptr, &room, sizeof(RAWINPUTDEVICE));
    if (result == NOT_DONE) M32(count) = room;
    for (UINT i = 0; result != NOT_DONE && i < result; ++i, out += DEVICE) {
        M16(out) = devices[i].usUsagePage, M16(out + 2) = devices[i].usUsage;
        M32(out + 4) = devices[i].dwFlags, M32(out + 8) = number_of(devices[i].hwndTarget);
    }
    finish(c, result, 3);
}

// header_only: what RID_HEADER asks for
static void give(uint32_t out, const RAWINPUT &input, bool header_only)
{
    M32(out) = input.header.dwType, M32(out + 4) = input.header.dwSize - LONGER;
    M32(out + 8) = number_of(input.header.hDevice), M32(out + 12) = static_cast<uint32_t>(input.header.wParam);
    if (!header_only) std::memcpy(&M8(out + HEADER), &input.data, input.header.dwSize - sizeof(RAWINPUTHEADER));
}

static void bridge_GetRawInputData(Cpu *c)
{
    auto handle = reinterpret_cast<HRAWINPUT>(static_cast<uintptr_t>(argument(c, 0)));
    uint32_t command = argument(c, 1), out = argument(c, 2), size = argument(c, 3);
    if (!size || argument(c, 4) != HEADER) return finish(c, refuse(ERROR_INVALID_PARAMETER), 5);
    UINT needed = 0;
    if (GetRawInputData(handle, command, nullptr, &needed, sizeof(RAWINPUTHEADER)) == NOT_DONE) return finish(c, NOT_DONE, 5);
    uint32_t shorter = needed - LONGER;
    if (!out) M32(size) = shorter;
    if (!out || M32(size) < shorter) return finish(c, out ? refuse(ERROR_INSUFFICIENT_BUFFER) : 0, 5);
    RAWINPUT input = {};
    GetRawInputData(handle, command, &input, &needed, sizeof(RAWINPUTHEADER));
    give(out, input, command == RID_HEADER);
    finish(c, shorter, 5);
}

// One at a time, so that what does not fit the program's memory stays in the queue. All sizes are whole numbers of 4 bytes.
static void bridge_GetRawInputBuffer(Cpu *c)
{
    uint32_t out = argument(c, 0), size = argument(c, 1);
    if (!size || argument(c, 2) != HEADER) return finish(c, refuse(ERROR_INVALID_PARAMETER), 3);
    uint32_t left = M32(size), count = 0;
    for (;; ++count) {
        UINT needed = 0;
        GetRawInputBuffer(nullptr, &needed, sizeof(RAWINPUTHEADER));
        uint32_t shorter = needed ? needed - LONGER : 0;
        if (!out) M32(size) = shorter;
        if (!out || !needed) break;
        if (shorter > left) {
            if (count) break;
            M32(size) = shorter;
            return finish(c, refuse(ERROR_INSUFFICIENT_BUFFER), 3);
        }
        RAWINPUT input = {};
        GetRawInputBuffer(&input, &needed, sizeof(RAWINPUTHEADER));
        give(out, input, false);
        out += shorter, left -= shorter;
    }
    finish(c, count, 3);
}

static void bridge_DefRawInputProc(Cpu *c) { finish(c, argument(c, 2) == HEADER ? 0 : refuse(ERROR_INVALID_PARAMETER), 3); }

static void bridge_GetRawInputDeviceList(Cpu *c)
{
    uint32_t out = argument(c, 0), count = argument(c, 1);
    if (!count || argument(c, 2) != LISTED) return finish(c, refuse(count ? ERROR_INVALID_PARAMETER : ERROR_NOACCESS), 3);
    RAWINPUTDEVICELIST list[8];
    UINT room = std::min<UINT>(M32(count), 8);
    UINT result = GetRawInputDeviceList(out ? list : nullptr, &room, sizeof list[0]);
    if (!out || result == NOT_DONE) M32(count) = room;
    for (UINT i = 0; result != NOT_DONE && i < result; ++i, out += LISTED) M32(out) = number_of(list[i].hDevice), M32(out + 4) = list[i].dwType;
    finish(c, result, 3);
}

template <auto F> static void device_info(Cpu *c)
{
    finish(c, F(object_of(argument(c, 0)), argument(c, 1), pointer(argument(c, 2)), pointer<UINT>(argument(c, 3))), 4);
}

BRIDGE_TABLE(guest_bridge_rawinput) {
    OWN(RegisterRawInputDevices), OWN(GetRegisteredRawInputDevices), OWN(GetRawInputData), OWN(GetRawInputBuffer), OWN(DefRawInputProc), OWN(GetRawInputDeviceList),
    {"GetRawInputDeviceInfoA", device_info<GetRawInputDeviceInfoA>}, {"GetRawInputDeviceInfoW", device_info<GetRawInputDeviceInfoW>},
    {nullptr, nullptr},
};
