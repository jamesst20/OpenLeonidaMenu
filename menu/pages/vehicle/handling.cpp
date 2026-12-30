#include "vehicle/handling.hpp"

#include "common/lowest_is.hpp"
#include "vehicle/handling_data.hpp"

using namespace ol;

namespace {

constexpr int32_t normalPercent = 100;
constexpr int32_t mostWheels = 4;

/* The numbers on the page. */
enum class HandlingValue : uint8_t { Engine, Brakes, Handbrake, Grip, SlideGrip, Mass, Steering };
constexpr int32_t values = static_cast<int32_t>(HandlingValue::Steering) + 1;

/* Where the game keeps a number: one for the vehicle, or one for each wheel. */
struct NumberPlace {
    AddressId section;
    uint32_t wheelList = 0; /* 0 for a number that all wheels share */
    uint32_t wheelSize = 0;
    uint32_t place = 0;
    uint32_t inverse = 0; /* where 1 divided by it is, or 0 */
};

constexpr NumberPlace places[values] = {
    {.section = menu::addresses::handlingEngine, .place = 0x20},
    {.section = menu::addresses::handlingWheels, .place = 0xb4},
    {.section = menu::addresses::handlingWheels, .place = 0xcc},
    {.section = menu::addresses::handlingWheels, .wheelList = 0x1f8, .wheelSize = 0x34, .place = 0x24},
    {.section = menu::addresses::handlingWheels, .wheelList = 0x1f8, .wheelSize = 0x34, .place = 0x28},
    {.section = menu::addresses::handlingBody, .place = 0x8},
    {.section = menu::addresses::handlingWheels, .place = 0x8, .inverse = 0xc},
};

int32_t percents[values];

int32_t &percentOf(HandlingValue value) {
    return percents[static_cast<int32_t>(value)];
}

/* A number that this menu changes, and what it was. */
class ChangedNumber {
  public:
    /* The game writes the numbers again when a part of the vehicle changes: those are the normal ones then. */
    void set(uintptr_t vehicle, const NumberPlace &place, int32_t percent) {
        if (percent == normalPercent && !section_) {
            return;
        }
        const uintptr_t section = HandlingSections::of(vehicle).find(place.section);
        const bool isNew = section != section_;
        for (int32_t wheel = 0; section && wheel < mostWheels; wheel++) {
            const uintptr_t number = addressOf(section, place, wheel);
            if (!number) {
                break;
            }
            const auto now = memory::read<float>(number);
            if (isNew || now != written_[wheel]) {
                normal_[wheel] = now;
            }
            written_[wheel] = normal_[wheel] * static_cast<float>(percent) / static_cast<float>(normalPercent);
            memory::write<float>(number, written_[wheel]);
            if (place.inverse != 0 && written_[wheel] != 0.0F) {
                memory::write<float>(section + place.inverse, 1.0F / written_[wheel]);
            }
        }
        section_ = percent == normalPercent ? 0 : section;
    }

    void forget() { section_ = 0; }

  private:
    static uintptr_t addressOf(uintptr_t section, const NumberPlace &place, int32_t wheel) {
        if (place.wheelList == 0) {
            return wheel == 0 ? section + place.place : 0;
        }
        const uintptr_t list = memory::readPointer(section + place.wheelList);
        const int32_t count = memory::read<uint16_t>(section + place.wheelList + 8);
        return list && wheel < count ? list + (static_cast<uintptr_t>(wheel) * place.wheelSize) + place.place : 0;
    }

    uintptr_t section_ = 0;
    float normal_[mostWheels] = {};
    float written_[mostWheels] = {};
};

/* The top speed that the game allows a vehicle. */
class SpeedCap {
  public:
    void lift(uintptr_t vehicle) {
        constexpr float lifted = 1000.0F;
        constexpr float least = 100.0F; /* anything lower is not a top speed */
        const uintptr_t cap = addressOf(vehicle);
        const float speed = cap ? memory::read<float>(cap) : 0.0F;
        if (vehicle != vehicle_ && speed > least && speed < lifted) {
            normal_ = speed;
            vehicle_ = vehicle;
            memory::write<float>(cap, lifted);
        }
    }

    void putBack(uintptr_t vehicle) {
        const uintptr_t cap = addressOf(vehicle);
        if (cap && vehicle == vehicle_) {
            memory::write<float>(cap, normal_);
        }
        vehicle_ = 0;
    }

  private:
    /* 0 for a vehicle that shares it with others. */
    static uintptr_t addressOf(uintptr_t vehicle) {
        const uintptr_t physics = vehicle ? memory::readPointer(vehicle + menu::values::vehiclePhysics.get()) : 0;
        if (!physics) {
            return 0;
        }
        const uintptr_t own = physics + menu::values::physicsOwnHandling.get();
        return memory::readPointer(physics + 8) == own ? own + menu::values::handlingTopSpeed.get() : 0;
    }

    uintptr_t vehicle_ = 0;
    float normal_ = 0.0F;
};

/* Gives vehicles the wheel handling of another one. */
class HandlingCopy {
  public:
    void take(uintptr_t vehicle) { copied_ = WheelHandling::of(sectionOf(vehicle)); }

    [[nodiscard]] bool isEmpty() const { return !copied_; }
    [[nodiscard]] bool isInUse() const { return section_ != 0; }

    /* False also after the game wrote its own numbers again, as when a part of the vehicle changes. */
    [[nodiscard]] bool isUsedBy(uintptr_t vehicle) const {
        const uintptr_t section = sectionOf(vehicle);
        return section && section == section_ && copied_.isIn(section);
    }

    void giveTo(uintptr_t vehicle) {
        section_ = sectionOf(vehicle);
        normal_ = WheelHandling::of(section_);
        copied_.writeTo(section_);
    }

    void putBack(uintptr_t vehicle) {
        if (section_ && section_ == sectionOf(vehicle)) {
            normal_.writeTo(section_);
        }
        section_ = 0;
    }

  private:
    static uintptr_t sectionOf(uintptr_t vehicle) {
        return HandlingSections::of(vehicle).find(menu::addresses::handlingWheels);
    }

    WheelHandling copied_;
    WheelHandling normal_;
    uintptr_t section_ = 0; /* the one that was changed */
};

ChangedNumber numbers[values];
SpeedCap speedCap;
HandlingCopy handlingCopy;
bool useCopied;
Vehicle current; /* the one that is changed */

int32_t wantedPercent(HandlingValue value) {
    constexpr int32_t driftGrip = 60;
    constexpr int32_t driftSlideGrip = 40;
    if (driftMode && value == HandlingValue::Grip) {
        return driftGrip;
    }
    return driftMode && value == HandlingValue::SlideGrip ? driftSlideGrip : percentOf(value);
}

void restoreNumbers(uintptr_t vehicle) {
    for (int32_t i = 0; i < values; i++) {
        numbers[i].set(vehicle, places[i], normalPercent);
        numbers[i].forget();
    }
}

void restore(const Vehicle &vehicle) {
    const uintptr_t object = vehicle.object();
    restoreNumbers(object);
    handlingCopy.putBack(object); /* after the numbers, which are based on it */
    speedCap.putBack(object);
}

void copyHandling() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
        return;
    }
    restore(current); /* the sliders come on top of it again */
    handlingCopy.take(vehicle.object());
    if (handlingCopy.isEmpty()) {
        showProblem("This vehicle has no handling to copy.");
    } else {
        showHelp("Copied. Get in another vehicle and switch on Use copied handling.");
    }
}

void changeUseCopied() {
    if (useCopied && handlingCopy.isEmpty()) {
        useCopied = false;
        showProblem("Copy the handling of a vehicle first.");
    }
}

int32_t topSpeed; /* percent of the normal one */
bool isTopSpeedChanged;

void applyTopSpeed(const Entity &vehicle, bool on) {
    menu::natives::vehicleTopSpeed.call(vehicle, on ? static_cast<float>(topSpeed - normalPercent) : 0.0F);
}

EntitySwitch topSpeedSwitch(isTopSpeedChanged, applyTopSpeed);

void frame() {
    constexpr uint32_t framesBetween = 15;
    isTopSpeedChanged = topSpeed != normalPercent;
    topSpeedSwitch.update(Player::current().vehicle());
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        return;
    }
    if (vehicle != current) {
        restore(current);
        current = vehicle;
    }
    const uintptr_t object = vehicle.object();
    if (useCopied && !handlingCopy.isUsedBy(object)) {
        restoreNumbers(object);
        handlingCopy.giveTo(object);
    } else if (!useCopied && handlingCopy.isInUse()) {
        restore(vehicle);
    }
    for (int32_t i = 0; i < values; i++) {
        numbers[i].set(object, places[i], wantedPercent(static_cast<HandlingValue>(i)));
    }
    if (noSpeedCap) {
        speedCap.lift(object);
    } else {
        speedCap.putBack(object);
    }
}

void reset() {
    for (int32_t &percent : percents) {
        percent = normalPercent;
    }
    topSpeed = normalPercent;
    driftMode = false;
    useCopied = false;
}

constexpr IntRange strongRange = {.min = 10, .max = 500, .step = 10, .initial = normalPercent};
constexpr IntRange gripRange = {.min = 30, .max = 300, .step = 10, .initial = normalPercent};
constexpr IntRange massRange = {.min = 25, .max = 500, .step = 25, .initial = normalPercent};

constexpr IntRange steeringRange = {.min = 20, .max = 150, .step = 5, .initial = normalPercent};
constexpr IntRange speedRange = {.min = 10, .max = 200, .step = 10, .initial = normalPercent};

constexpr int32_t &engine = percents[static_cast<int32_t>(HandlingValue::Engine)];
constexpr int32_t &brakes = percents[static_cast<int32_t>(HandlingValue::Brakes)];
constexpr int32_t &handbrake = percents[static_cast<int32_t>(HandlingValue::Handbrake)];
constexpr int32_t &grip = percents[static_cast<int32_t>(HandlingValue::Grip)];
constexpr int32_t &slideGrip = percents[static_cast<int32_t>(HandlingValue::SlideGrip)];
constexpr int32_t &mass = percents[static_cast<int32_t>(HandlingValue::Mass)];
constexpr int32_t &steering = percents[static_cast<int32_t>(HandlingValue::Steering)];

const Setting settings[] = {
    {"handling_engine", engine, strongRange},
    {"handling_brakes", brakes, strongRange},
    {"handling_handbrake", handbrake, strongRange},
    {"handling_grip", grip, gripRange},
    {"handling_slide_grip", slideGrip, gripRange},
    {"handling_mass", mass, massRange},
    {"handling_steering", steering, steeringRange},
    {"handling_top_speed", topSpeed, speedRange},
    {"drift_mode", driftMode, false},
    {"no_speed_cap", noSpeedCap, false},
};

constexpr const OffsetId *numberNeeds = needs<handlingNeeds, menu::addresses::handlingEngine,
                                              menu::addresses::handlingWheels, menu::addresses::handlingBody>;

constexpr Item handlingItems[] = {
    Number("Engine power", engine, strongRange, "%")
        .shows(percentOfNormal)
        .needs(numberNeeds)
        .about("How strong the engine is; 100% is normal"),
    Number("Top speed", topSpeed, speedRange, "%")
        .shows(percentOfNormal)
        .needs(needs<menu::natives::vehicleTopSpeed>)
        .about("How fast it can go; 100% is normal"),
    Number("Brakes", brakes, strongRange, "%")
        .shows(percentOfNormal)
        .foundBy("force")
        .needs(numberNeeds)
        .about("How hard the brakes work"),
    Number("Handbrake", handbrake, strongRange, "%")
        .shows(percentOfNormal)
        .needs(numberNeeds)
        .about("How hard the handbrake works"),
    Number("Grip", grip, gripRange, "%")
        .shows(percentOfNormal)
        .needs(numberNeeds)
        .about("How well the tyres hold the road"),
    Number("Slide grip", slideGrip, gripRange, "%")
        .shows(percentOfNormal)
        .needs(numberNeeds)
        .about("How well the tyres hold while the vehicle slides; low is good for drifting"),
    Number("Steering angle", steering, steeringRange, "%")
        .shows(percentOfNormal)
        .foundBy("lock")
        .needs(numberNeeds)
        .about("How far the front wheels can turn"),
    Number("Weight", mass, massRange, "%")
        .shows(percentOfNormal)
        .foundBy("mass")
        .needs(numberNeeds)
        .about("A heavy vehicle pushes others away more easily"),
    Action("Copy this vehicle's handling", copyHandling)
        .needs(numberNeeds)
        .about("Remembers how it drives, to use it in another vehicle"),
    Toggle("Use copied handling", useCopied)
        .onChange(changeUseCopied)
        .needs(numberNeeds)
        .about("Every vehicle you drive gets the grip, brakes and steering you copied"),
    Action("Reset handling", reset).about("All of these back to 100%, and Drift mode off"),
};

} // namespace

bool driftMode;
bool noSpeedCap;

const Feature handlingFeature = {.settings = settings, .frame = frame};

const Rows handlingRows = handlingItems;
