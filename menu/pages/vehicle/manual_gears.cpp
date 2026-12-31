#include "vehicle/manual_gears.hpp"

#include "common/tasks.hpp"
#include "vehicle/dashboard.hpp"
#include "vehicle/gadgets.hpp"
#include "vehicle/gearbox.hpp"
#include "vehicle/plane_flight.hpp"

using namespace ol;

/* The game keeps the gear of each vehicle between a lowest and a highest one, so this only sets both to the gear that
 * the player wants. The game does the rest: the clutch, the sound, and how long it takes. */

namespace {

bool isOn;
bool startsInFirst;

/* --- The buttons ---------------------------------------------------------------------------------- */

enum class Shift : int8_t { Down = -1, None = 0, Up = 1 };

/* A short press counts, when it ends. A longer one is for the game, and so is every one while the phone is open. */
class Taps {
  public:
    void forget() { armed_ = 0; }

    Shift read() {
        constexpr uint32_t longest = 10; /* frames of a tap, a third of a second */
        constexpr uint32_t others =
            buttons::r3 | buttons::l3 | buttons::padUp | buttons::padDown | buttons::touchpad; /* for a combination */
        const Input &pad = padInput();
        const uint32_t pressed = pad.pressed & both;
        if (isMenuOpen() || pad.isHeld(others) || pressed == both || isUsingPhone(Player::current())) {
            forget();
            return Shift::None;
        }
        if (pressed != 0) {
            armed_ = pressed;
            since_ = pacedFrames();
        }
        const bool isShort = pacedFrames() - since_ <= longest;
        if (!pad.isHeld(both) || (armed_ != 0 && isShort)) {
            hideButtons(both); /* before one is pressed too, or the game sees its first frame */
        } else if (armed_ != 0) {
            returnButtons(armed_);
        }
        if (armed_ == 0 || pad.isHeld(armed_)) {
            return Shift::None;
        }
        const Shift way = armed_ == buttons::padRight ? Shift::Up : Shift::Down;
        forget();
        return isShort ? way : Shift::None;
    }

  private:
    static constexpr uint32_t both = buttons::padLeft | buttons::padRight;

    uint32_t armed_ = 0; /* the button that went down, or 0 */
    uint32_t since_ = 0;
};

/* --- The gears ------------------------------------------------------------------------------------ */

/* One after the other as in the game, so that both change at once. */
struct Limits {
    int32_t highest;
    int32_t lowest;

    bool operator==(const Limits &) const = default;
};
static_assert(offsetof(GearboxData, lowest) == offsetof(GearboxData, highest) + offsetof(Limits, lowest));

/* The gearbox that the player changes. */
class ManualGearbox {
  public:
    /* Call every frame with the vehicle that they drive, or without one. */
    void update(const Vehicle &vehicle) {
        const uintptr_t object = vehicle.object();
        const Gearbox box = vehicle ? Gearbox::of(vehicle) : Gearbox{};
        if (!box && object != 0 && object == object_ && isStillThere()) {
            return; /* the game is in the middle of a change */
        }
        if (box.place != place_ || object != object_) {
            letGo();
        }
        if (!box || box.isElectric || (place_ == 0 && !take(object, box))) {
            letGo();
            return;
        }
        drive(vehicle, box);
    }

    /* The game changes the gears again. */
    void letGo() {
        if (isStillThere() && limits() == set_) {
            write(own_);
        }
        forget();
    }

    /* The vehicles are gone. */
    void forget() { *this = {}; }

  private:
    [[nodiscard]] uintptr_t limitsPlace() const { return place_ + offsetof(GearboxData, highest); }
    [[nodiscard]] Limits limits() const { return memory::read<Limits>(limitsPlace()); }

    /* The place can belong to another vehicle by now, which has limits of its own. */
    [[nodiscard]] bool isStillThere() const { return place_ != 0 && Gearbox::placeOf(object_) == place_; }

    void write(const Limits &next) {
        if (limits() != next) {
            memory::write<Limits>(limitsPlace(), next);
        }
        set_ = next;
    }

    /* Returns false when the game has something else there. */
    bool take(uintptr_t object, const Gearbox &box) {
        const GearboxData &data = box.data;
        if (data.lowest < 0 || data.lowest > data.firstForwards || data.highest <= data.firstForwards ||
            data.highest >= data.gears) {
            return false;
        }
        place_ = box.place;
        object_ = object;
        own_ = {.highest = data.highest, .lowest = data.lowest};
        set_ = own_;
        gear_ = clamp(data.gear, data.firstForwards, data.highest);
        return true;
    }

    void drive(const Vehicle &vehicle, const Gearbox &box) {
        constexpr float standing = 0.7F; /* metres per second */
        constexpr float slow = 3.0F;
        const GearboxData &data = box.data;
        const bool isBackwards = box.isBackwards();
        /* A good start puts the vehicle into the next gear by itself. */
        if (isSettled_ && data.gear == data.wanted && data.gear > gear_ && data.gear <= own_.highest) {
            gear_ = data.gear;
        }
        const Shift way = taps_.read();
        const float speed = vehicle.speed();
        const bool isGas = padInput().isHeld(buttons::r2);
        if (isBackwards || (startsInFirst && speed < standing && !isGas)) {
            gear_ = data.firstForwards;
        }
        if (way != Shift::None && !isBackwards) {
            shift(vehicle, box, way);
        }
        isSettled_ = data.gear == gear_;
        /* L2 goes backwards once the vehicle stands, and R2 forwards again. The game changes to that gear itself. */
        const bool mayGoBack = isBackwards || (padInput().isHeld(buttons::l2) && !isGas && speed < slow);
        write({.highest = gear_, .lowest = mayGoBack ? own_.lowest : gear_});
    }

    void shift(const Vehicle &vehicle, const Gearbox &box, Shift way) {
        const int32_t next = clamp(gear_ + static_cast<int32_t>(way), box.data.firstForwards, own_.highest);
        if (way == Shift::Up || !isTooFast(vehicle, box, next)) {
            gear_ = next;
        }
    }

    /* A lower gear makes the engine faster. This does not do what would break a real one. */
    static bool isTooFast(const Vehicle &vehicle, const Gearbox &box, int32_t lower) {
        constexpr float most = 1.02F;
        const Dashboard board = Dashboard::of(vehicle, 0.0F, 0.0F);
        return board.hasRevs && board.revs * box.between(lower, box.data.gear) > board.most * most;
    }

    uintptr_t place_ = 0;
    uintptr_t object_ = 0; /* its vehicle */
    Limits own_ = {};      /* what the game had there */
    Limits set_ = {};      /* what this wrote there last */
    int32_t gear_ = 0;     /* that the player wants */
    bool isSettled_ = false;
    Taps taps_;
};

ManualGearbox gearbox;

/* Not while something else drives it. */
Vehicle drivenVehicle() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const bool isDriver = vehicle && player.isAlive() && !Player::isTeleporting() &&
                          menu::natives::pedSeat.call<int32_t>(player) == seats::driver;
    return isDriver && !gadgets::autoDrive && !planeFlight::isFlying() ? vehicle : Vehicle();
}

constexpr auto needed = listOf<gearboxNeeds, menu::natives::pedSeat, Entity::velocityNeeds, taskNeeds>;

void frame() {
    gearbox.update(isOn && areKnown(needs<needed>) ? drivenVehicle() : Vehicle());
}

const Setting settings[] = {
    {"manual_gears", isOn, false},
    {"manual_gears_first", startsInFirst, true},
};

constexpr Events events = {.playEnded = [] { gearbox.forget(); }};

constexpr Item items[] = {
    Toggle("Manual gears", isOn)
        .foundBy("transmission shift gearbox")
        .needs(needs<needed>)
        .about("Tap D-pad right for a higher gear, left for a lower one; holding them does what it always did"),
    Toggle("First gear when you stop", startsInFirst)
        .partOf(isOn)
        .needs(needs<needed>)
        .about("When off, you stay in the gear that you stopped in"),
};

} // namespace

const Rows manualGearsRows = items;
const Feature manualGearsFeature = {
    .settings = settings,
    .init = [] { gearbox.forget(); },
    .frame = frame,
    .events = &events,
};
