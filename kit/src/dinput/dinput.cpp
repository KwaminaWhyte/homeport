/* DirectInput over the window layer's mouse and keyboard and SDL's joysticks. */
#include "actions.h"
#include "device.h"
#include "effects.h"

#include "../window/clock.h"
#include "../window/kit.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <math.h>

class Device;
/* Never destroyed: a program may let go of its devices while it exits. */
static std::vector<Device *> &acquired = *new std::vector<Device *>;

/* DIPROP_BUFFERSIZE and the others are small numbers dressed up as references to GUIDs. The compiler takes for
 * granted that a GUID never lies at an odd address, so the number has to be read where it cannot look. */
static uintptr_t property_number(REFGUID property)
{
    uintptr_t number = (uintptr_t)&property;
    __asm__("" : "+r"(number));
    return number;
}
static DWORD sequence;

/* DirectInput 3 has shorter forms of these, and says so in their first number. */
template <class T> static HRESULT copy_sized(T *out, T whole)
{
    DWORD size = out->dwSize;
    if (size < sizeof whole.dwSize || size > sizeof whole) return DIERR_INVALIDPARAM;
    whole.dwSize = size;
    memcpy(out, &whole, size);
    return DI_OK;
}

class Device final : public IDirectInputDevice8A {
  public:
    Device(const InputDescription &description, const KitController &controller, const std::shared_ptr<EffectSet> &effects)
        : description_(description), effects_(effects), controller_(controller), objects_(input_objects(description, controller)), places_(objects_.size(), -1),
          values_(objects_.size(), 0), tapped_(objects_.size(), 0), ranges_(objects_.size())
    {
        tell_effects();
        for (size_t i = 0; i < objects_.size(); ++i) {
            if (objects_[i].type & DIDFT_POV) values_[i] = -1;
        }
    }
    ~Device()
    {
        Unacquire();
        effects_->close();
        kit_controller_close(&controller_);
    }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        /* The method lists of the older interfaces are the start of this one's, so one device serves them all. */
        bool known = iid == IID_IDirectInputDevice8A || iid == IID_IDirectInputDevice8W || iid == IID_IDirectInputDevice7A || iid == IID_IDirectInputDevice2A || iid == IID_IDirectInputDeviceA;
        *out = known || iid == IID_IUnknown ? this : NULL;
        return *out ? (AddRef(), DI_OK) : DIERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = --references_;
        if (!left) delete this;
        return left;
    }

    STDMETHODIMP GetCapabilities(LPDIDEVCAPS caps) override
    {
        if (!caps || caps->dwSize < 24) return DIERR_INVALIDPARAM;
        DIDEVCAPS all = {};
        all.dwSize = caps->dwSize, all.dwFlags = DIDC_ATTACHED, all.dwDevType = description_.type;
        if (description_.shakes) all.dwFlags |= DIDC_FORCEFEEDBACK | ENVELOPES | DELAYS, all.dwFFSamplePeriod = all.dwFFMinTimeResolution = 16000;
        for (const InputObject &object : objects_) {
            if (object.type & DIDFT_AXIS) ++all.dwAxes;
            if (object.type & DIDFT_BUTTON) ++all.dwButtons;
            if (object.type & DIDFT_POV) ++all.dwPOVs;
        }
        memcpy(caps, &all, std::min((size_t)caps->dwSize, sizeof all));
        return DI_OK;
    }
    STDMETHODIMP EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID context, DWORD flags) override
    {
        if (!callback) return DIERR_INVALIDPARAM;
        for (const InputObject &object : objects_) {
            if (flags & 0xff && !(object.type & flags & 0xff)) continue;
            if (flags & DIDFT_FFACTUATOR && !(object.type & DIDFT_FFACTUATOR)) continue;
            DIDEVICEOBJECTINSTANCEA instance = describe(object);
            if (callback(&instance, context) == DIENUM_STOP) break;
        }
        return DI_OK;
    }
    STDMETHODIMP GetProperty(REFGUID property, LPDIPROPHEADER value) override
    {
        if (!value) return DIERR_INVALIDPARAM;
        uintptr_t number = property_number(property);
        if (number == 1) ((DIPROPDWORD *)value)->dwData = (DWORD)room_;
        else if (number == 2) ((DIPROPDWORD *)value)->dwData = description_.kind == InputKind::joystick ? DIPROPAXISMODE_ABS : DIPROPAXISMODE_REL;
        else if (number == 4) {
            int index = find(value);
            if (index < 0) return DIERR_OBJECTNOTFOUND;
            ((DIPROPRANGE *)value)->lMin = ranges_[(size_t)index].low, ((DIPROPRANGE *)value)->lMax = ranges_[(size_t)index].high;
        } else if (number == 3) ((DIPROPDWORD *)value)->dwData = 1;
        else if (number == 5 || number == 6) {
            int index = value->dwHow == DIPH_DEVICE ? 0 : find(value);
            if (index < 0 || (size_t)index >= ranges_.size()) return DIERR_OBJECTNOTFOUND;
            ((DIPROPDWORD *)value)->dwData = (DWORD)(number == 5 ? ranges_[(size_t)index].dead : ranges_[(size_t)index].full);
        }
        else if (number == 7) ((DIPROPDWORD *)value)->dwData = effects_->gain;
        else if (number == 9) ((DIPROPDWORD *)value)->dwData = effects_->pusher.centers();
        else if (number == 13 || number == 14) {
            if (value->dwSize != sizeof(DIPROPSTRING)) return DIERR_INVALIDPARAM;
            MultiByteToWideChar(CP_UTF8, 0, description_.name.c_str(), -1, ((DIPROPSTRING *)value)->wsz, MAX_PATH);
        } else if (number == 15 && joystick()) ((DIPROPDWORD *)value)->dwData = (DWORD)description_.place;
        else if (number == 24 && joystick()) ((DIPROPDWORD *)value)->dwData = description_.product.Data1;
        else return DIERR_UNSUPPORTED;
        return DI_OK;
    }
    STDMETHODIMP SetProperty(REFGUID property, LPCDIPROPHEADER value) override
    {
        if (!value) return DIERR_INVALIDPARAM;
        uintptr_t number = property_number(property);
        if (number == 1) return acquired_ ? DIERR_ACQUIRED : (room_ = ((const DIPROPDWORD *)value)->dwData, DI_OK);
        if (number >= 4 && number <= 6) {
            Range asked = {((const DIPROPRANGE *)value)->lMin, number == 4 ? ((const DIPROPRANGE *)value)->lMax : 0, 0, 0};
            int index = value->dwHow == DIPH_DEVICE ? 0 : find(value);
            if (index < 0) return DIERR_OBJECTNOTFOUND;
            /* The first number after the header is the low end, or the zone in parts of 10000. */
            if (number == 4 ? asked.low > asked.high : asked.low < 0 || asked.low > FULL) return DIERR_INVALIDPARAM;
            for (size_t i = 0; i < ranges_.size(); ++i) {
                if (value->dwHow != DIPH_DEVICE && i != (size_t)index) continue;
                if (number == 4) ranges_[i].low = asked.low, ranges_[i].high = asked.high;
                else (number == 5 ? ranges_[i].dead : ranges_[i].full) = asked.low;
            }
            return DI_OK;
        }
        if (number == 7 && description_.shakes) {
            DWORD gain = ((const DIPROPDWORD *)value)->dwData;
            if (gain > DI_FFNOMINALMAX) return DIERR_INVALIDPARAM;
            return effects_->set_gain(gain), DI_OK;
        }
        if (number == 9 && effects_->pusher.is_open()) {
            DWORD on = ((const DIPROPDWORD *)value)->dwData;
            return on > 1 ? DIERR_INVALIDPARAM : (effects_->center(on), DI_OK);
        }
        return number == 2 || number == 9 || number == 10 ? DI_PROPNOEFFECT : DIERR_UNSUPPORTED;
    }

    STDMETHODIMP Acquire() override
    {
        if (acquired_) return S_FALSE;
        if (!formatted_) return DIERR_INVALIDPARAM;
        if (level_ & DISCL_FOREGROUND && !GetFocus()) return DIERR_OTHERAPPHASPRIO;
        acquired_ = true;
        effects_->acquire(level_ & DISCL_EXCLUSIVE);
        events_.clear();
        for (size_t i = 0; i < values_.size(); ++i) {
            if (!(objects_[i].type & DIDFT_POV)) values_[i] = 0;
            tapped_[i] = 0;
        }
        acquired.push_back(this);
        kit_device_input = arrived;
        if (takes_mouse()) kit_mouse_exclusive(true);
        return DI_OK;
    }
    STDMETHODIMP Unacquire() override
    {
        if (!acquired_) return DI_NOEFFECT;
        acquired_ = false;
        effects_->unacquire();
        acquired.erase(std::find(acquired.begin(), acquired.end(), this));
        if (takes_mouse()) kit_mouse_exclusive(false);
        return DI_OK;
    }
    STDMETHODIMP GetDeviceState(DWORD size, LPVOID data) override
    {
        if (!data || size != data_size_) return DIERR_INVALIDPARAM;
        if (!acquired_) return DIERR_NOTACQUIRED;
        HRESULT ready = look();
        if (ready != DI_OK) return ready;
        memset(data, 0, size);
        for (size_t i = 0; i < places_.size(); ++i) {
            if (places_[i] < 0) continue;
            BYTE *at = (BYTE *)data + places_[i];
            /* Pressed and let go again since the last look: it still counts once, as for GetAsyncKeyState. */
            bool tap = tapped_[i] && kit_ticks() + 1 - tapped_[i] <= KIT_TAP_KEPT;
            tapped_[i] = 0;
            if (objects_[i].type & DIDFT_BUTTON) *at = tap ? 0x80 : (BYTE)values_[i];
            else memcpy(at, &values_[i], sizeof(LONG));
            if (objects_[i].type & DIDFT_RELAXIS) values_[i] = 0;
        }
        for (DWORD hat : empty_hats_) memset((BYTE *)data + hat, 0xff, sizeof(DWORD));
        return DI_OK;
    }
    STDMETHODIMP GetDeviceData(DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags) override
    {
        if (!count || size < 16) return DIERR_INVALIDPARAM;
        if (!room_) return DIERR_NOTBUFFERED;
        if (!acquired_) return *count = 0, DIERR_NOTACQUIRED;
        HRESULT ready = look();
        if (ready != DI_OK) return *count = 0, ready;
        DWORD taken = std::min(*count, (DWORD)events_.size());
        for (DWORD i = 0; data && i < taken; ++i) memcpy((BYTE *)data + (size_t)i * size, &events_[i], std::min((size_t)size, sizeof events_[i]));
        if (!(flags & DIGDD_PEEK)) events_.erase(events_.begin(), events_.begin() + taken);
        *count = taken;
        bool lost = overflowed_;
        if (!(flags & DIGDD_PEEK)) overflowed_ = false;
        return lost ? DI_BUFFEROVERFLOW : DI_OK;
    }
    STDMETHODIMP SetDataFormat(LPCDIDATAFORMAT format) override
    {
        if (!format || format->dwSize != sizeof *format || format->dwObjSize != sizeof(DIOBJECTDATAFORMAT)) return DIERR_INVALIDPARAM;
        if (acquired_) return DIERR_ACQUIRED;
        std::vector<int> places(objects_.size(), -1);
        empty_hats_.clear();
        for (DWORD i = 0; i < format->dwNumObjs; ++i) {
            const DIOBJECTDATAFORMAT &wanted = format->rgodf[i];
            size_t at = 0;
            while (at < objects_.size() && !(places[at] < 0 && fits(objects_[at], wanted))) ++at;
            if (at < objects_.size()) places[at] = (int)wanted.dwOfs;
            else if (!(wanted.dwType & DIDFT_OPTIONAL)) return DIERR_INVALIDPARAM;
            else if (wanted.dwType & DIDFT_POV) empty_hats_.push_back(wanted.dwOfs);
        }
        places_ = places;
        app_data_.assign(objects_.size(), 0);
        data_size_ = format->dwDataSize;
        formatted_ = true;
        tell_effects();
        return DI_OK;
    }
    STDMETHODIMP SetEventNotification(HANDLE event) override
    {
        if (acquired_) return DIERR_ACQUIRED;
        event_ = event;
        return DI_OK;
    }
    STDMETHODIMP SetCooperativeLevel(HWND hwnd, DWORD level) override
    {
        bool one_each = !(level & DISCL_EXCLUSIVE) != !(level & DISCL_NONEXCLUSIVE) && !(level & DISCL_FOREGROUND) != !(level & DISCL_BACKGROUND);
        if (!one_each) return DIERR_INVALIDPARAM;
        if (!IsWindow(hwnd) && !(level == (DISCL_NONEXCLUSIVE | DISCL_BACKGROUND) && !hwnd)) return E_HANDLE;
        if (acquired_) return DIERR_ACQUIRED;
        level_ = level;
        return DI_OK;
    }
    STDMETHODIMP GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA info, DWORD object, DWORD how) override
    {
        DIPROPHEADER where = {sizeof where, sizeof where, object, how};
        int index = find(&where);
        if (!info) return DIERR_INVALIDPARAM;
        if (index < 0) return DIERR_OBJECTNOTFOUND;
        return copy_sized(info, describe(objects_[(size_t)index]));
    }
    STDMETHODIMP GetDeviceInfo(LPDIDEVICEINSTANCEA info) override;
    STDMETHODIMP RunControlPanel(HWND, DWORD) override { return DIERR_UNSUPPORTED; }
    STDMETHODIMP Initialize(HINSTANCE, DWORD, REFGUID) override { return DI_OK; }
    STDMETHODIMP CreateEffect(REFGUID guid, LPCDIEFFECT parameters, LPDIRECTINPUTEFFECT *effect, LPUNKNOWN outer) override
    {
        if (!effect) return DIERR_INVALIDPARAM;
        *effect = NULL;
        if (outer) return DIERR_NOAGGREGATION;
        return description_.shakes ? create_effect(effects_, guid, parameters, effect) : DIERR_UNSUPPORTED;
    }
    STDMETHODIMP EnumEffects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD type) override
    {
        return description_.shakes ? enum_effects(callback, context, type, description_.pushes) : DI_OK;
    }
    STDMETHODIMP GetEffectInfo(LPDIEFFECTINFOA info, REFGUID guid) override { return description_.shakes ? effect_info(info, guid, description_.pushes) : DIERR_DEVICENOTREG; }
    STDMETHODIMP GetForceFeedbackState(LPDWORD state) override
    {
        if (!state) return DIERR_INVALIDPARAM;
        if (!description_.shakes) return DIERR_UNSUPPORTED;
        if (!effects_->exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
        *state = effects_->state();
        return DI_OK;
    }
    STDMETHODIMP SendForceFeedbackCommand(DWORD command) override { return description_.shakes ? effects_->command(command) : DIERR_UNSUPPORTED; }
    STDMETHODIMP EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID context, DWORD) override
    {
        return enum_created(*effects_, callback, context);
    }
    STDMETHODIMP Escape(LPDIEFFESCAPE) override { return DIERR_UNSUPPORTED; }
    STDMETHODIMP Poll() override { return acquired_ ? look() : DIERR_NOTACQUIRED; }
    STDMETHODIMP SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) override { return DIERR_UNSUPPORTED; }
    STDMETHODIMP EnumEffectsInFile(LPCSTR name, LPDIENUMEFFECTSINFILECALLBACK callback, LPVOID context, DWORD flags) override
    {
        DWORD axes = 0;
        for (const InputObject &object : objects_) axes += (object.type & (DIDFT_AXIS | DIDFT_FFACTUATOR)) > DIDFT_FFACTUATOR;
        return effects_in_file(name, callback, context, flags, axes);
    }
    STDMETHODIMP WriteEffectToFile(LPCSTR name, DWORD count, LPDIFILEEFFECT effects, DWORD flags) override { return effects_to_file(name, count, effects, flags); }
    STDMETHODIMP BuildActionMap(LPDIACTIONFORMATA format, LPCSTR, DWORD flags) override
    {
        if (!actions_fit(format) || flags > DIDBAM_HWDEFAULTS) return DIERR_INVALIDPARAM;
        return map_actions(description_, controller_.plan, objects_, *format, flags) ? DI_OK : DI_NOEFFECT;
    }
    /* From now on each action has 4 bytes of the state, in their order, and events come with the program's own number for it. */
    STDMETHODIMP SetActionMap(LPDIACTIONFORMATA format, LPCSTR, DWORD) override
    {
        if (!actions_fit(format)) return DIERR_INVALIDPARAM;
        if (acquired_) return DIERR_ACQUIRED;
        std::vector<int> places(objects_.size(), -1);
        bool any = false;
        std::vector<UINT_PTR> own(objects_.size(), 0);
        for (DWORD i = 0; i < format->dwNumActions; ++i) {
            const DIACTIONA &action = format->rgoAction[i];
            if (action.dwHow == DIAH_UNMAPPED || action.dwHow & DIAH_ERROR || !(action.guidInstance == description_.instance)) continue;
            DIPROPHEADER where = {sizeof where, sizeof where, action.dwObjID, DIPH_BYID};
            int index = find(&where);
            if (index < 0) return DIERR_OBJECTNOTFOUND;
            places[(size_t)index] = (int)(i * sizeof(DWORD)), own[(size_t)index] = action.uAppData, any = true;
            if (objects_[(size_t)index].type & DIDFT_ABSAXIS && !(action.dwFlags & DIA_NORANGE) && format->lAxisMin < format->lAxisMax)
                ranges_[(size_t)index].low = format->lAxisMin, ranges_[(size_t)index].high = format->lAxisMax;
        }
        if (!any) return DI_NOEFFECT;
        places_ = places, app_data_ = own, empty_hats_.clear(), data_size_ = format->dwDataSize, room_ = format->dwBufferSize, formatted_ = true;
        tell_effects();
        return DI_OK;
    }
    STDMETHODIMP GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) override { return DIERR_UNSUPPORTED; }

  private:
    enum : LONG { FULL = 10000 };
    struct Range { LONG low = 0, high = 65535, dead = 0, full = FULL; }; /* dead and full: how far from the middle it starts and ends */
    enum : DWORD { ENVELOPES = 0x200 | 0x400 /* DIDC_FFATTACK, DIDC_FFFADE */, DELAYS = 0x8000 /* DIDC_STARTDELAY */ };

    SDL_Joystick *joystick() const { return controller_.joystick; }
    bool takes_mouse() const { return description_.kind == InputKind::mouse && level_ & DISCL_EXCLUSIVE; }

    static bool fits(const InputObject &object, const DIOBJECTDATAFORMAT &wanted)
    {
        if (wanted.pguid && !(object.guid == *wanted.pguid)) return false;
        if (wanted.dwType & 0xff && !(object.type & wanted.dwType & 0xff)) return false;
        DWORD instance = wanted.dwType & DIDFT_INSTANCEMASK;
        return instance == DIDFT_ANYINSTANCE || instance == (object.type & DIDFT_INSTANCEMASK);
    }

    static DIDEVICEOBJECTINSTANCEA describe(const InputObject &object)
    {
        DIDEVICEOBJECTINSTANCEA instance = {};
        instance.dwSize = sizeof instance;
        instance.guidType = object.guid, instance.dwOfs = object.offset, instance.dwType = object.type;
        instance.wUsagePage = object.usage_page, instance.wUsage = object.usage;
        if (object.type & DIDFT_FFACTUATOR) instance.dwFlags = DIDOI_FFACTUATOR, instance.dwFFMaxForce = 10, instance.dwFFForceResolution = 255;
        SDL_strlcpy(instance.tszName, object.name.c_str(), sizeof instance.tszName);
        return instance;
    }

    /* Where the axes with motors are in the program's format, which is how it names them for an effect. */
    void tell_effects()
    {
        ForceAxes where;
        for (size_t i = 0; i < objects_.size(); ++i) {
            if (!(objects_[i].type & DIDFT_AXIS) || !joystick() || objects_[i].source > KIT_AXIS_Y) continue;
            where.object[objects_[i].source] = objects_[i].type;
            if (formatted_) where.offset[objects_[i].source] = (DWORD)places_[i];
        }
        effects_->set_places(where);
    }

    int find(LPCDIPROPHEADER where) const
    {
        for (size_t i = 0; i < objects_.size(); ++i) {
            if (where->dwHow == DIPH_BYID && (objects_[i].type & 0xffffff) == (where->dwObj & 0xffffff)) return (int)i;
            if (where->dwHow == DIPH_BYOFFSET && places_[i] == (int)where->dwObj) return (int)i;
        }
        return -1;
    }

    /* A device for the foreground is lost when the program is not in front. */
    HRESULT look()
    {
        if (level_ & DISCL_FOREGROUND && !GetFocus()) return Unacquire(), DIERR_INPUTLOST;
        if (!joystick()) return kit_pump(), DI_OK;
        SDL_UpdateJoysticks();
        effects_->update();
        if (!SDL_JoystickConnected(joystick())) return Unacquire(), DIERR_INPUTLOST;
        for (size_t i = 0; i < objects_.size(); ++i) {
            const InputObject &object = objects_[i];
            if (object.type & DIDFT_AXIS) set(i, scaled(kit_controller_axis(&controller_, object.source), ranges_[i]));
            else if (object.type & DIDFT_POV) set(i, hat(SDL_GetJoystickHat(joystick(), object.source)));
            else set(i, kit_controller_button(&controller_, object.source) ? 0x80 : 0);
        }
        return DI_OK;
    }

    /* Between the dead zone and the point of saturation the axis goes all the way from its middle to its end. */
    static LONG scaled(int value, const Range &range)
    {
        const double end = SDL_JOYSTICK_AXIS_MAX, dead = range.dead * end / FULL, full = range.full * end / FULL;
        if (range.dead || range.full != FULL) {
            double away = abs(value), part = away <= dead ? 0 : away >= full ? 1 : (away - dead) / (full - dead);
            value = value < 0 ? -(int)lround(part * (end + 1)) : (int)lround(part * end);
        }
        return range.low + (LONG)(((long long)value + 32768) * ((long long)range.high - range.low) / 65535);
    }

    static LONG hat(Uint8 direction)
    {
        static const LONG angles[16] = {-1, 0, 9000, 4500, 18000, -1, 13500, -1, 27000, 31500, -1, -1, 22500, -1, -1, -1};
        return angles[direction & 15];
    }

    void set(size_t index, LONG value)
    {
        bool relative = objects_[index].type & DIDFT_RELAXIS;
        if (relative ? !value : value == values_[index]) return;
        values_[index] = relative ? values_[index] + value : value;
        if (value && objects_[index].type & DIDFT_BUTTON) tapped_[index] = kit_ticks() + 1;
        if (joystick() && objects_[index].type & DIDFT_BUTTON) effects_->button((DWORD)places_[index], objects_[index].type, value != 0);
        if (event_) SetEvent(event_);
        if (!room_ || places_[index] < 0) return;
        if (events_.size() >= room_) {
            overflowed_ = true;
            return;
        }
        events_.push_back({(DWORD)places_[index], (DWORD)value, GetTickCount(), ++sequence, app_data_[index]});
    }

    static void arrived(int keyboard, int source, int value)
    {
        for (Device *device : acquired) {
            if (device->description_.kind != (keyboard ? InputKind::keyboard : InputKind::mouse)) continue;
            for (size_t i = 0; i < device->objects_.size(); ++i) {
                if (device->objects_[i].source == source) device->set(i, value);
            }
        }
    }

    std::atomic<ULONG> references_{1};
    InputDescription description_;
    std::shared_ptr<EffectSet> effects_;
    KitController controller_;
    std::vector<InputObject> objects_;
    std::vector<int> places_; /* where each object goes in the program's own format, or -1 */
    std::vector<LONG> values_;
    std::vector<uint64_t> tapped_; /* when each button went down, plus 1, until GetDeviceState has told of it */
    std::vector<Range> ranges_;
    std::vector<DWORD> empty_hats_;
    std::vector<UINT_PTR> app_data_; /* the program's number for each object's action */
    std::deque<DIDEVICEOBJECTDATA> events_;
    size_t room_ = 0;
    DWORD data_size_ = 0, level_ = 0;
    HANDLE event_ = NULL;
    bool acquired_ = false, formatted_ = false, overflowed_ = false;
};

static DIDEVICEINSTANCEA describe_device(const InputDescription &device)
{
    DIDEVICEINSTANCEA instance = {};
    instance.dwSize = sizeof instance;
    instance.guidInstance = device.instance, instance.guidProduct = device.product;
    if (device.shakes) instance.guidFFDriver = device.product; /* any number but 0 says that it has a driver for effects */
    instance.dwDevType = device.type, instance.wUsagePage = device.usage_page, instance.wUsage = device.usage;
    SDL_strlcpy(instance.tszInstanceName, device.name.c_str(), sizeof instance.tszInstanceName);
    SDL_strlcpy(instance.tszProductName, device.name.c_str(), sizeof instance.tszProductName);
    return instance;
}

STDMETHODIMP Device::GetDeviceInfo(LPDIDEVICEINSTANCEA info)
{
    return info ? copy_sized(info, describe_device(description_)) : DIERR_INVALIDPARAM;
}

class Input final : public IDirectInput8A {
  public:
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        *out = iid == IID_IDirectInput8A || iid == IID_IDirectInput8W || iid == IID_IUnknown ? this : NULL;
        return *out ? (AddRef(), DI_OK) : DIERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP CreateDevice(REFGUID guid, LPDIRECTINPUTDEVICE8A *out, LPUNKNOWN outer) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        *out = NULL;
        if (outer) return DIERR_NOAGGREGATION;
        for (InputDescription &device : input_devices()) {
            if (!(guid == device.instance) && !(guid == GUID_Joystick && device.kind == InputKind::joystick)) continue;
            KitController controller = {};
            auto effects = std::make_shared<EffectSet>();
            if (device.kind == InputKind::joystick) {
                if (!kit_controller_open(&controller, device.joystick)) return DIERR_GENERIC;
                kit_controller_use(&controller);
                if (device.shakes) effects->open(controller.joystick);
                device.pushes = effects->pusher.axes();
            }
            *out = new Device(device, controller, effects);
            return DI_OK;
        }
        return DIERR_DEVICENOTREG;
    }
    STDMETHODIMP EnumDevices(DWORD type, LPDIENUMDEVICESCALLBACKA callback, LPVOID context, DWORD flags) override
    {
        if (!callback) return DIERR_INVALIDPARAM;
        for (const InputDescription &device : input_devices()) {
            DWORD group = device.kind == InputKind::mouse ? DI8DEVCLASS_POINTER : device.kind == InputKind::keyboard ? DI8DEVCLASS_KEYBOARD : DI8DEVCLASS_GAMECTRL;
            if (type != DI8DEVCLASS_ALL && type != group && type != (device.type & 0xff)) continue;
            if (flags & DIEDFL_FORCEFEEDBACK && !device.shakes) continue;
            DIDEVICEINSTANCEA instance = describe_device(device);
            if (callback(&instance, context) == DIENUM_STOP) break;
        }
        return DI_OK;
    }
    STDMETHODIMP GetDeviceStatus(REFGUID guid) override
    {
        for (const InputDescription &device : input_devices()) {
            if (guid == device.instance) return DI_OK;
        }
        return DI_NOTATTACHED;
    }
    STDMETHODIMP RunControlPanel(HWND, DWORD) override { return DIERR_UNSUPPORTED; }
    STDMETHODIMP Initialize(HINSTANCE, DWORD) override { return DI_OK; }
    STDMETHODIMP FindDevice(REFGUID product, LPCSTR name, LPGUID out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        for (const InputDescription &device : input_devices()) {
            if (!(device.product == product) || (name && *name && device.name != name)) continue;
            return *out = device.instance, DI_OK;
        }
        return DIERR_DEVICENOTREG;
    }
    /* The controllers, then the keyboard and the mouse if the program asks for any of their parts. */
    STDMETHODIMP EnumDevicesBySemantics(LPCSTR, LPDIACTIONFORMATA format, LPDIENUMDEVICESBYSEMANTICSCBA callback, LPVOID context, DWORD flags) override
    {
        if (!actions_fit(format) || !callback) return DIERR_INVALIDPARAM;
        std::vector<InputDescription> devices = input_devices();
        std::stable_partition(devices.begin(), devices.end(), [](const InputDescription &device) { return device.kind == InputKind::joystick; });
        devices.erase(std::remove_if(devices.begin(), devices.end(), [&](const InputDescription &device) {
            return !actions_want(*format, device.kind) || (flags & DIEDBSFL_FORCEFEEDBACK && !device.shakes) || (flags & DIEDBSFL_NONGAMINGDEVICES && device.kind == InputKind::joystick);
        }), devices.end());
        for (size_t i = 0; i < devices.size(); ++i) {
            LPDIRECTINPUTDEVICE8A device = NULL;
            if (CreateDevice(devices[i].instance, &device, NULL) != DI_OK) continue;
            std::vector<DIACTIONA> actions(format->rgoAction, format->rgoAction + format->dwNumActions);
            DIACTIONFORMATA trial = *format;
            trial.rgoAction = actions.data();
            DWORD fits = device->BuildActionMap(&trial, NULL, DIDBAM_DEFAULT) == DI_OK ? DIEDBS_MAPPEDPRI1 : 0;
            DIDEVICEINSTANCEA instance = describe_device(devices[i]);
            BOOL more = callback(&instance, device, fits, (DWORD)(devices.size() - i - 1), context);
            device->Release();
            if (more == DIENUM_STOP) break;
        }
        return DI_OK;
    }
    STDMETHODIMP ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK, LPDICONFIGUREDEVICESPARAMSA, DWORD, LPVOID) override { return DIERR_UNSUPPORTED; }

  private:
    std::atomic<ULONG> references_{1};
};

HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD version, REFIID iid, LPVOID *out, LPUNKNOWN outer)
{
    if (!out) return DIERR_INVALIDPARAM;
    *out = NULL;
    if (outer) return DIERR_NOAGGREGATION;
    if (version < 0x0800) return DIERR_BETADIRECTINPUTVERSION;
    Input *input = new Input;
    HRESULT result = input->QueryInterface(iid, out);
    input->Release();
    return result;
}

/* DirectInput 3 to 7. The kinds of device have the same numbers when a program asks for them, but not in what it is told. */
class OldInput final : public IDirectInput7A {
  public:
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        *out = iid == IID_IDirectInputA || iid == IID_IDirectInput2A || iid == IID_IDirectInput7A || iid == IID_IUnknown ? this : NULL;
        return *out ? (AddRef(), DI_OK) : DIERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP CreateDevice(REFGUID guid, LPDIRECTINPUTDEVICEA *out, LPUNKNOWN outer) override
    {
        LPDIRECTINPUTDEVICE8A device = NULL;
        HRESULT result = input_->CreateDevice(guid, out ? &device : NULL, outer);
        if (out) *out = reinterpret_cast<LPDIRECTINPUTDEVICEA>(device);
        return result;
    }
    STDMETHODIMP EnumDevices(DWORD type, LPDIENUMDEVICESCALLBACKA callback, LPVOID context, DWORD flags) override
    {
        Asked asked = {callback, context};
        return callback ? input_->EnumDevices(type & 0xff, tell, &asked, flags) : DIERR_INVALIDPARAM;
    }
    STDMETHODIMP GetDeviceStatus(REFGUID guid) override { return input_->GetDeviceStatus(guid); }
    STDMETHODIMP RunControlPanel(HWND, DWORD) override { return DIERR_UNSUPPORTED; }
    STDMETHODIMP Initialize(HINSTANCE, DWORD) override { return DI_OK; }
    STDMETHODIMP FindDevice(REFGUID product, LPCSTR name, LPGUID out) override { return input_->FindDevice(product, name, out); }
    STDMETHODIMP CreateDeviceEx(REFGUID guid, REFIID iid, LPVOID *out, LPUNKNOWN outer) override
    {
        LPDIRECTINPUTDEVICE8A device = NULL;
        HRESULT result = input_->CreateDevice(guid, out ? &device : NULL, outer);
        if (out) *out = NULL;
        if (!device) return result;
        result = device->QueryInterface(iid, out);
        device->Release();
        return result;
    }

  private:
    struct Asked { LPDIENUMDEVICESCALLBACKA callback; LPVOID context; };
    static BOOL CALLBACK tell(LPCDIDEVICEINSTANCEA found, LPVOID context)
    {
        DIDEVICEINSTANCEA device = *found;
        DWORD kind = device.dwDevType & 0xff;
        device.dwDevType = kind == DI8DEVTYPE_MOUSE ? 0x0102 : kind == DI8DEVTYPE_KEYBOARD ? 0x0403 : kind == DI8DEVTYPE_GAMEPAD ? 0x0404 : kind == DI8DEVTYPE_DRIVING ? 0x0604 : 0x0304;
        device.dwDevType |= found->dwDevType & DIDEVTYPE_HID;
        auto asked = static_cast<const Asked *>(context);
        return asked->callback(&device, asked->context);
    }
    ~OldInput() { input_->Release(); }
    std::atomic<ULONG> references_{1};
    Input *input_ = new Input;
};

HRESULT WINAPI DirectInputCreateEx(HINSTANCE, DWORD version, REFIID iid, LPVOID *out, LPUNKNOWN outer)
{
    if (!out) return DIERR_INVALIDPARAM;
    *out = NULL;
    if (outer) return DIERR_NOAGGREGATION;
    if (version < 0x0300 || version > 0x0700) return version > 0x0700 ? DIERR_OLDDIRECTINPUTVERSION : DIERR_BETADIRECTINPUTVERSION;
    OldInput *input = new OldInput;
    HRESULT result = input->QueryInterface(iid, out);
    input->Release();
    return result;
}
HRESULT WINAPI DirectInputCreateA(HINSTANCE instance, DWORD version, LPDIRECTINPUTA *out, LPUNKNOWN outer)
{
    return DirectInputCreateEx(instance, version, IID_IDirectInputA, (LPVOID *)out, outer);
}
