#include "actions.h"

#include <algorithm>

/* An action's number says what it is: the kind of game (or the keyboard or mouse) in the top 8 bits, an axis, button or hat in bits 9
 * and 10, and for an axis which one it would like best from bit 15 up. The lowest 8 bits tell the actions of a game apart. */
enum : DWORD { KEYBOARD = 0x81, MOUSE = 0x82, ANY_GAME = 0xff, KIND = 0x600, AXIS = 0x200, BUTTON = 0x400, HAT = 0x600 };
static DWORD game_of(DWORD semantic) { return semantic >> 24; }
static int wish_of(DWORD semantic) { return (int)(semantic >> 15 & 31); }

/* The axes that will do for each wish, the best first. */
static std::vector<int> choices(int wish, const KitAxisPlan &plan, DWORD type)
{
    enum { X = 1, Y, Z, R, U, V, GAS, BRAKE, CLUTCH, SLIDER };
    bool pad = (type & 0xff) == DI8DEVTYPE_GAMEPAD;
    switch (wish) {
    case X: return {KIT_AXIS_X};
    case Y: return plan.wheel && plan.pedals > 1 ? std::vector<int>{} : std::vector<int>{KIT_AXIS_Y}; /* gas and brake in one */
    case Z: return {KIT_AXIS_Z};
    case R: return {KIT_AXIS_RZ};
    case U: return {KIT_AXIS_RX};
    case V: return {KIT_AXIS_RY};
    case GAS: /* the right trigger of a pad, a stick's throttle */
        if (plan.wheel) return {KIT_AXIS_Y};
        return pad ? std::vector<int>{KIT_AXIS_RY} : std::vector<int>{KIT_AXIS_SLIDER, KIT_AXIS_Z};
    case BRAKE:
        if (plan.wheel) return {KIT_AXIS_RZ};
        return pad ? std::vector<int>{KIT_AXIS_RX} : std::vector<int>{KIT_AXIS_SLIDER2};
    case CLUTCH: return plan.wheel ? std::vector<int>{KIT_AXIS_SLIDER, KIT_AXIS_Z} : std::vector<int>{};
    case SLIDER: return {KIT_AXIS_SLIDER, KIT_AXIS_SLIDER2};
    default: return {};
    }
}

bool actions_fit(const DIACTIONFORMATA *format)
{
    return format && format->dwSize == sizeof *format && format->dwActionSize == sizeof(DIACTIONA) && format->rgoAction && format->dwNumActions
        && format->dwDataSize == format->dwNumActions * sizeof(DWORD);
}

bool actions_want(const DIACTIONFORMATA &format, InputKind kind)
{
    for (DWORD i = 0; i < format.dwNumActions; ++i) {
        DWORD game = game_of(format.rgoAction[i].dwSemantic);
        if (kind == InputKind::joystick ? game != KEYBOARD && game != MOUSE : game == (kind == InputKind::keyboard ? KEYBOARD : MOUSE)) return true;
    }
    return false;
}

int map_actions(const InputDescription &device, const KitAxisPlan &plan, const std::vector<InputObject> &objects, DIACTIONFORMATA &format, DWORD flags)
{
    std::vector<bool> used(objects.size(), false);
    int count = 0;
    auto by_id = [&](DWORD id) {
        return (size_t)(std::find_if(objects.begin(), objects.end(), [&](const InputObject &object) { return (object.type & 0xffffff) == (id & 0xffffff); }) - objects.begin());
    };
    auto give = [&](DIACTIONA &action, size_t object, DWORD how) {
        action.guidInstance = device.instance, action.dwObjID = objects[object].type, action.dwHow = how;
        used[object] = true, ++count;
    };
    /* What the program chose itself comes first, then what it left open. Pausing and menus take the buttons that are left. */
    enum { CHOSEN, PLAY, REST, ROUNDS };
    std::vector<bool> done(format.dwNumActions, false);
    for (int round = 0; round < ROUNDS; ++round) {
        for (DWORD i = 0; i < format.dwNumActions; ++i) {
            DIACTIONA &action = format.rgoAction[i];
            DWORD game = game_of(action.dwSemantic), kind = action.dwSemantic & KIND, low = action.dwSemantic & 0xff;
            if (done[i]) continue;
            if (round == CHOSEN) {
                if (action.dwFlags & DIA_APPNOMAP) done[i] = true;
                if (action.dwFlags & DIA_APPMAPPED) {
                    size_t object = action.guidInstance == device.instance ? by_id(action.dwObjID) : objects.size();
                    if (object < objects.size()) give(action, object, DIAH_APPREQUESTED);
                    done[i] = true;
                } else if (flags & DIDBAM_PRESERVE && action.dwHow != DIAH_UNMAPPED) done[i] = true;
                else action.guidInstance = GUID{}, action.dwObjID = 0, action.dwHow = DIAH_UNMAPPED;
                continue;
            }
            if (device.kind != InputKind::joystick) {
                /* Keys and the parts of the mouse are asked for by their own numbers. */
                if (game != (device.kind == InputKind::keyboard ? KEYBOARD : MOUSE)) continue;
                for (size_t n = 0; n < objects.size(); ++n) {
                    bool axis = objects[n].type & DIDFT_AXIS;
                    if (used[n] || objects[n].source != (int)low || axis != (kind == AXIS)) continue;
                    give(action, n, DIAH_HWDEFAULT);
                    break;
                }
                done[i] = true;
                continue;
            }
            /* E0 to F7 are for devices without the axis, such as a button to steer left. */
            bool link = kind == BUTTON && low >= 0xe0 && low <= 0xf7, late = kind == BUTTON && low >= 0xf8;
            if ((game != game_of(format.dwGenre) && game != ANY_GAME) || link || (late && round == PLAY)) continue;
            size_t object = objects.size();
            if (kind == AXIS) {
                for (int axis : choices(wish_of(action.dwSemantic), plan, device.type)) {
                    for (size_t n = 0; n < objects.size() && object == objects.size(); ++n) {
                        if (!used[n] && objects[n].type & DIDFT_AXIS && objects[n].source == axis) object = n;
                    }
                }
            } else {
                DWORD wanted = kind == HAT ? DIDFT_POV : DIDFT_BUTTON;
                for (object = 0; object < objects.size() && (used[object] || !(objects[object].type & wanted)); ++object) {}
            }
            if (object < objects.size()) give(action, object, DIAH_HWDEFAULT);
            done[i] = true;
        }
    }
    return count;
}
