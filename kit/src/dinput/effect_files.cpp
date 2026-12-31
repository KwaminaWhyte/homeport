/* Files of effects (.ffe), as Microsoft's Force Editor writes them. The layout was read off files that a free game brings (Allegiance, MIT
 * licence): "RIFF", a size that is always 0, "FORC", a GUID, and then a LIST of the kind "efct" for each effect with
 *   a name of 64 bytes, DIEFFECT as a 32-bit program has it, the GUID of its kind, the number 1,
 *   and a "data" chunk for each of its addresses that is not 0, in this order: axes, direction, envelope, the numbers of its kind. */
#include "effects.h"

#include "../window/kit.h"

#include <math.h>
#include <string.h>

enum : uint32_t { NAME = 64, NUMBERS = 14, HEAD = 4 + NAME + NUMBERS * 4 + 16 + 4, MOST_AXES = 32, MOST_BYTES = 16 << 20 };
static const GUID FORCES = {0x197e775c, 0x34ba, 0x11d3, {0xab, 0xd5, 0x00, 0xc0, 0x4f, 0x8e, 0xc6, 0x27}};

static uint32_t number_at(const std::string &from, size_t at)
{
    uint32_t value;
    memcpy(&value, from.data() + at, 4);
    return value;
}
static void add(std::string &to, const void *from, size_t size) { to.append((const char *)from, size); }
static void add_number(std::string &to, uint32_t value) { add(to, &value, 4); }

static HRESULT read_all(LPCSTR name, std::string &out)
{
    HANDLE file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    const DWORD size = GetFileSize(file, NULL);
    DWORD got = 0;
    out.resize(size > MOST_BYTES ? 0 : size);
    const bool good = size <= MOST_BYTES && ReadFile(file, &out[0], size, &got, NULL) && got == size;
    CloseHandle(file);
    return good ? DI_OK : DIERR_INVALIDPARAM;
}

/* An effect with the room that its addresses point to. */
struct Loaded {
    DIFILEEFFECT about = {};
    DIEFFECT effect = {};
    std::string parts[4]; /* axes, direction, envelope, numbers of its kind */

    bool read(const std::string &all, size_t at, size_t end)
    {
        const size_t start = at + 4 + NAME, chunks = at + HEAD;
        if (chunks > end) return false;
        uint32_t n[NUMBERS];
        memcpy(n, all.data() + start, sizeof n);
        if (n[0] != sizeof n && n[0] != sizeof n - 4) return false;
        about.dwSize = sizeof about, about.lpDiEffect = &effect;
        memcpy(about.szFriendlyName, all.data() + at + 4, NAME);
        memcpy(&about.GuidEffect, all.data() + start + sizeof n, 16);
        effect.dwSize = sizeof effect, effect.dwFlags = n[1], effect.dwDuration = n[2], effect.dwSamplePeriod = n[3], effect.dwGain = n[4];
        effect.dwTriggerButton = n[5], effect.dwTriggerRepeatInterval = n[6], effect.cAxes = n[7], effect.cbTypeSpecificParams = n[11];
        effect.dwStartDelay = n[0] == sizeof n ? n[13] : 0;
        const uint32_t there[4] = {n[8], n[9], n[10], n[12]};
        const size_t sizes[4] = {effect.cAxes * 4, effect.cAxes * 4, sizeof(DIENVELOPE), effect.cbTypeSpecificParams};
        if (effect.cAxes > MOST_AXES) return false;
        size_t place = chunks;
        for (int i = 0; i < 4; ++i) {
            if (!there[i]) continue;
            if (place + 8 > end || memcmp(all.data() + place, "data", 4) || number_at(all, place + 4) != sizes[i] || sizes[i] > end - place - 8) return false;
            parts[i] = all.substr(place + 8, sizes[i]);
            place += 8 + sizes[i] + (sizes[i] & 1);
        }
        return point(), true;
    }
    void point(void)
    {
        effect.rgdwAxes = parts[0].empty() ? NULL : (LPDWORD)(void *)&parts[0][0], effect.rglDirection = parts[1].empty() ? NULL : (LPLONG)(void *)&parts[1][0];
        effect.lpEnvelope = parts[2].empty() ? NULL : (LPDIENVELOPE)(void *)&parts[2][0], effect.lpvTypeSpecificParams = parts[3].empty() ? NULL : &parts[3][0];
    }
    /* For a device that pushes along one axis alone, X: the direction is what is left of it there. */
    void fit(DWORD axes)
    {
        if (axes != 1 || effect.cAxes < 2 || !effect.rgdwAxes || !effect.rglDirection) return;
        const int from = effect.dwFlags & DIEFF_OBJECTOFFSETS && effect.rgdwAxes[0] != DIJOFS_X && effect.rgdwAxes[1] == DIJOFS_X ? 1 : 0;
        LONG way = effect.rglDirection[from];
        if (effect.dwFlags & (DIEFF_POLAR | DIEFF_SPHERICAL)) {
            const double angle = effect.rglDirection[0] * M_PI / 18000;
            way = lround(10000 * (effect.dwFlags & DIEFF_POLAR ? (from ? -cos(angle) : sin(angle)) : from ? sin(angle) : cos(angle)));
            effect.dwFlags = (effect.dwFlags & ~(DWORD)(DIEFF_POLAR | DIEFF_SPHERICAL)) | DIEFF_CARTESIAN;
        }
        if (effect.cbTypeSpecificParams == effect.cAxes * sizeof(DICONDITION) && effect.lpvTypeSpecificParams) {
            DICONDITION *const sides = (DICONDITION *)effect.lpvTypeSpecificParams;
            sides[0] = sides[from], effect.cbTypeSpecificParams = sizeof *sides;
        }
        effect.rgdwAxes[0] = effect.rgdwAxes[from], effect.rglDirection[0] = way ? way : 1; /* along the other axis alone: better here than not at all */
        effect.cAxes = 1;
    }
};

/* Every GUID that dinput.h has for an effect, 13541C20 to 2B, among them the custom force, which the kit does not play. */
static bool standard(REFGUID guid)
{
    GUID first = GUID_ConstantForce;
    const DWORD number = guid.Data1 - first.Data1;
    first.Data1 = guid.Data1;
    return number <= 11 && first == guid;
}

HRESULT effects_in_file(LPCSTR name, LPDIENUMEFFECTSINFILECALLBACK callback, LPVOID context, DWORD flags, DWORD axes)
{
    std::string all;
    if (!name || !callback || flags & ~(DWORD)(DIFEF_INCLUDENONSTANDARD | DIFEF_MODIFYIFNEEDED)) return DIERR_INVALIDPARAM;
    const HRESULT result = read_all(name, all);
    if (FAILED(result)) return result;
    if (all.size() < 28 || memcmp(all.data(), "RIFF", 4) || memcmp(all.data() + 8, "FORC", 4) || memcmp(all.data() + 12, &FORCES, 16)) return DIERR_INVALIDPARAM;
    std::vector<std::unique_ptr<Loaded>> effects;
    for (size_t at = 28; at + 8 <= all.size();) {
        const size_t size = number_at(all, at + 4), start = at + 8;
        if (size > all.size() - start) return DIERR_INVALIDPARAM;
        if (size >= 4 && !memcmp(all.data() + at, "LIST", 4) && !memcmp(all.data() + start, "efct", 4)) {
            effects.push_back(std::make_unique<Loaded>());
            if (!effects.back()->read(all, start, start + size)) return DIERR_INVALIDPARAM;
        }
        at = start + size + (size & 1);
    }
    for (auto &effect : effects) {
        if (!standard(effect->about.GuidEffect) && !(flags & DIFEF_INCLUDENONSTANDARD)) continue;
        if (flags & DIFEF_MODIFYIFNEEDED) effect->fit(axes);
        if (callback(&effect->about, context) == DIENUM_STOP) break;
    }
    return DI_OK;
}

HRESULT effects_to_file(LPCSTR name, DWORD count, const DIFILEEFFECT *effects, DWORD flags)
{
    if (!name || !count || !effects || flags & ~(DWORD)DIFEF_INCLUDENONSTANDARD) return DIERR_INVALIDPARAM;
    std::string all = "RIFF";
    add_number(all, 0);
    add(all, "FORC", 4), add(all, &FORCES, 16);
    for (DWORD i = 0; i < count; ++i) {
        const DIFILEEFFECT &about = effects[i];
        const DIEFFECT *e = about.lpDiEffect;
        if (about.dwSize != sizeof about || !e || e->dwSize < FIELD_OFFSET(DIEFFECT, dwStartDelay) || e->cAxes > MOST_AXES) return DIERR_INVALIDPARAM;
        if (!standard(about.GuidEffect) && !(flags & DIFEF_INCLUDENONSTANDARD)) continue;
        const void *const from[4] = {e->cAxes ? e->rgdwAxes : NULL, e->cAxes ? e->rglDirection : NULL, e->lpEnvelope, e->cbTypeSpecificParams ? e->lpvTypeSpecificParams : NULL};
        const DWORD sizes[4] = {e->cAxes * 4, e->cAxes * 4, sizeof(DIENVELOPE), e->cbTypeSpecificParams};
        const DWORD marks[4] = {DIEP_AXES, DIEP_DIRECTION, DIEP_ENVELOPE, DIEP_TYPESPECIFICPARAMS}; /* what the editor's files have for the addresses */
        DWORD there[4];
        for (int part = 0; part < 4; ++part) there[part] = from[part] ? marks[part] : 0;
        const DWORD numbers[NUMBERS] = {NUMBERS * 4, e->dwFlags, e->dwDuration, e->dwSamplePeriod, e->dwGain, e->dwTriggerButton, e->dwTriggerRepeatInterval, e->cAxes,
            there[0], there[1], there[2], there[3] ? e->cbTypeSpecificParams : 0, there[3], e->dwSize >= sizeof *e ? e->dwStartDelay : 0};
        char title[NAME] = {};
        memcpy(title, about.szFriendlyName, strnlen(about.szFriendlyName, NAME - 1));
        std::string one = "efct";
        add(one, title, NAME), add(one, numbers, sizeof numbers), add(one, &about.GuidEffect, 16), add_number(one, 1);
        for (int part = 0; part < 4; ++part) {
            if (!from[part]) continue;
            one += "data", add_number(one, sizes[part]), add(one, from[part], sizes[part]);
            if (sizes[part] & 1) one += '\0';
        }
        all += "LIST", add_number(all, (uint32_t)one.size()), all += one;
    }
    HANDLE file = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    DWORD put = 0;
    const BOOL good = WriteFile(file, all.data(), (DWORD)all.size(), &put, NULL) && put == all.size();
    CloseHandle(file);
    return good ? DI_OK : E_FAIL;
}
