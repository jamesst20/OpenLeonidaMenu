#include "misc/radio_options.hpp"

using namespace ol;

bool radioOnFoot;
int32_t everyCarStation;
int32_t radioVolume;

namespace {

/* --- On foot --------------------------------------------------------------------------------- */

/* Goes on with the station of the vehicle that the player gets out of. */
class FootRadio {
  public:
    void update() {
        const StationId now = stationNow();
        last_ = now != 0 ? now : last_;
        const bool isWanted = radioOnFoot && !Player::current().vehicle();
        if (!isWanted) {
            stop();
        } else if (frameNumber() % checkFrames == 0 && !menu::natives::radioHeadphonesOn.call<bool>()) {
            isOn_ |= askHeadphones({.station = last_});
        }
    }

  private:
    static constexpr uint32_t checkFrames = 30;

    void stop() {
        using Power = RadioRequest::Power;
        if (isOn_) {
            askHeadphones({.power = Power::Off, .sound = Power::Off});
            isOn_ = false;
        }
    }

    StationId last_ = 0;
    bool isOn_ = false;
};

/* --- Other vehicles -------------------------------------------------------------------------- */

/* Tunes each vehicle once, so that its driver or the player can still choose another station. */
class StreetRadios {
  public:
    void update() {
        constexpr uint32_t checkFrames = 30;
        if (station() != 0 && frameNumber() % checkFrames == 0) {
            eachNear(EntityKind::Vehicle, reach, [](const Entity &vehicle) { radios().tuneNew(vehicle); });
            tuneMine();
        }
    }

    /* Those that were tuned get the new station, or a different one each when it is switched off. */
    void change() {
        const bool isOff = station() == 0;
        for (const Entity &vehicle : tuned_) {
            if (vehicle && stations().size() > 0) {
                tune(vehicle, isOff ? stations()[randomBelow(stations().size())] : station());
            }
        }
        mine_ = {};
        if (isOff) {
            tuned_.clear();
        } else {
            tuneMine();
        }
    }

    static StreetRadios &radios() {
        static StreetRadios all;
        return all;
    }

  private:
    static constexpr float reach = 150.0F; /* metres */

    static StationId station() {
        const int32_t place = everyCarStation - 1;
        return stations().contains(place) ? stations()[place] : 0;
    }

    /* A radio that is off stays off. */
    static void tune(const Entity &vehicle, StationId station) {
        using Power = RadioRequest::Power;
        const RadioRequest request = {.station = station, .power = Power::AsItIs, .sound = Power::AsItIs};
        menu::natives::radioRequestFor.call(vehicle, &request);
    }

    /* The one that the player sits in only listens to the other request, and not before its radio is on. */
    void tuneMine() {
        const Entity vehicle = Player::current().vehicle();
        if (vehicle != mine_ && (!vehicle || (stationNow() != 0 && askRadio({.station = station()})))) {
            mine_ = vehicle;
        }
    }

    void tuneNew(const Entity &vehicle) {
        if (tuned_.has(vehicle)) {
            return;
        }
        if (tuned_.isFull()) {
            tuned_.remove(0);
        }
        tuned_.add(vehicle);
        tune(vehicle, station());
    }

    FixedList<Entity, 128> tuned_;
    Entity mine_; /* the vehicle of the player, once it is tuned */
};

/* --- Volume ---------------------------------------------------------------------------------- */

/* One of the game's controls for how loud a kind of sound is. */
struct SoundControl {
    float unknown1[2];
    float volume;
    float volumeBefore;
    float target; /* it goes there over some time */
    float unknown2;
    float time;
    uint8_t unknown3[0x70];
    int16_t self;
    int16_t before; /* the next and the last one of the same kind */
    int16_t after;
    int16_t kind;
    uint8_t unknown4[8];
};

static_assert(offsetof(SoundControl, kind) == 0x92, "it must match the game");
static_assert(sizeof(SoundControl) == 0x9c, "it must match the game");

class RadioVolume {
  public:
    void update() {
        if (radioVolume == radioVolumeRange.initial) {
            remove();
        } else if ((control_ || add()) && radioVolume != applied_) {
            apply();
        }
    }

  private:
    [[nodiscard]] static uintptr_t manager() { return memory::readPointer(menu::addresses::soundCategories.get()); }

    /* Tries it only once, because it cannot work later either. */
    bool add() {
        constexpr uint32_t radioKind = textKeyOf("frontend_radio");
        auto *const add = menu::addresses::soundControlAdd.function<SoundControl *(uintptr_t, uint32_t)>();
        if (add && !hasFailed_ && manager() != 0) {
            control_ = add(manager(), radioKind);
            hasFailed_ = !control_;
            applied_ = radioVolumeRange.initial;
        }
        return control_;
    }

    void apply() {
        const float volume = static_cast<float>(radioVolume) / static_cast<float>(radioVolumeRange.max);
        control_->volumeBefore = control_->volume;
        control_->volume = volume;
        control_->target = volume;
        control_->time = 0.0F;
        applied_ = radioVolume;
    }

    void remove() {
        auto *const remove = menu::addresses::soundControlRemove.function<void(uintptr_t, SoundControl *)>();
        if (control_ && remove && manager() != 0) {
            remove(manager(), control_);
            control_ = nullptr;
        }
    }

    SoundControl *control_ = nullptr;
    int32_t applied_ = 0;
    bool hasFailed_ = false;
};

} // namespace

void updateRadioOnFoot() {
    static FootRadio radio;
    if (areKnown(needs<onFootNeeds>)) {
        radio.update();
    }
}

void changeEveryCar() {
    StreetRadios::radios().change();
}

void updateEveryCar() {
    StreetRadios::radios().update();
}

void updateRadioVolume() {
    static RadioVolume volume;
    if (areKnown(needs<volumeNeeds>)) {
        volume.update();
    }
}
