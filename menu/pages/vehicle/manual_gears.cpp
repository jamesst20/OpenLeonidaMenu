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
bool isLower; /* than in the last frame, by the player */
int32_t shiftButtons;
constexpr const char *shiftButtonNames[] = {"D-pad Left and Right", "L1 and R1", nullptr};

/* --- The buttons ---------------------------------------------------------------------------------- */

enum class Shift : int8_t { Down = -1, None = 0, Up = 1 };

struct Pair {
    uint32_t down;
    uint32_t up;
};
constexpr Pair pairs[] = {
    {.down = buttons::padLeft, .up = buttons::padRight},
    {.down = buttons::l1, .up = buttons::r1},
};
static_assert(count(shiftButtonNames) == count(pairs) + 1, "every pair needs a name");

/* A short press counts, when it ends. A longer one is for the game, and so is every one while the phone is open. */
class Taps {
  public:
    /* The game gets a button back that the player still holds. */
    void stop() {
        armed_ = 0;
        hide(0);
    }

    Shift read() {
        constexpr uint32_t longest = 10; /* frames of a tap, a third of a second */
        constexpr uint32_t combination = buttons::r3 | buttons::l3 | buttons::padUp | buttons::padDown |
                                         buttons::padLeft | buttons::padRight | buttons::touchpad;
        const Pair &pair = pairs[shiftButtons];
        const uint32_t both = pair.down | pair.up;
        const Input &pad = padInput();
        const uint32_t pressed = pad.pressed & both;
        if (isMenuOpen()) {
            keepHidden(openMenuButtons());
        }
        if (isMenuOpen() || pad.isHeld(combination & ~both) || pressed == both || isUsingPhone(Player::current())) {
            stop();
            return Shift::None;
        }
        armed_ &= both; /* the player may have chosen the other pair since */
        if (pressed != 0) {
            armed_ = pressed;
            since_ = pacedFrames();
        }
        const bool isShort = pacedFrames() - since_ <= longest;
        const uint32_t ofGame = pad.held & ~(isShort ? armed_ : 0);
        hide(both & ~ofGame); /* before one is pressed too, or the game sees its first frame */
        if (armed_ == 0 || pad.isHeld(armed_)) {
            return Shift::None;
        }
        /* The quick wheel takes a button away without the player letting go of it. */
        const bool isLetGo = ((pad.released | pad.pressed) & armed_) != 0;
        const Shift way = armed_ == pair.up ? Shift::Up : Shift::Down;
        armed_ = 0;
        return isLetGo && isShort ? way : Shift::None;
    }

  private:
    /* Those that were hidden before go back to the game, for as long as the player holds them. */
    void hide(uint32_t buttons) {
        returned_ = (returned_ | hidden_) & padInput().held & ~buttons;
        hidden_ = buttons;
        hideButtons(hidden_);
        returnButtons(returned_);
    }

    /* The game does not get these back, or it sees the press that opened the menu. */
    void keepHidden(uint32_t buttons) {
        hidden_ &= ~buttons;
        returned_ &= ~buttons;
    }

    uint32_t armed_ = 0; /* the button that went down, or 0 */
    uint32_t since_ = 0;
    uint32_t hidden_ = 0;
    uint32_t returned_ = 0;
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
        taps_.stop();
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
            isLower = next < gear_;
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

constexpr auto needed = listOf<gearboxNeeds, manualGears::drivenNeeds, Entity::velocityNeeds, taskNeeds>;

void frame() {
    isLower = false;
    gearbox.update(isOn && areKnown(needs<needed>) ? manualGears::drivenVehicle() : Vehicle());
}

const Setting settings[] = {
    {"manual_gears", isOn, false},
    {"manual_gears_buttons", shiftButtons, shiftButtonNames, 0},
    {"manual_gears_first", startsInFirst, true},
};

constexpr Events events = {.playEnded = [] { gearbox.forget(); }};

constexpr Item items[] = {
    Toggle("Manual gears", isOn)
        .foundBy("transmission shift gearbox")
        .needs(needs<needed>)
        .about("Tap a button for a higher or a lower gear; holding it does what it always did"),
    Choice("Shift with", shiftButtons, shiftButtonNames)
        .partOf(isOn)
        .needs(needs<needed>)
        .about("Right or R1 shifts up. With L1 and R1, hold R1 to shoot and L1 for the inventory"),
    Toggle("First gear when you stop", startsInFirst)
        .partOf(isOn)
        .needs(needs<needed>)
        .about("When off, you stay in the gear that you stopped in"),
};

} // namespace

Vehicle manualGears::drivenVehicle() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const bool isDriver = vehicle && player.isAlive() && !Player::isTeleporting() &&
                          menu::natives::pedSeat.call<int32_t>(player) == seats::driver;
    return isDriver && !gadgets::autoDrive && !planeFlight::isFlying() ? vehicle : Vehicle();
}

bool manualGears::wentDown() {
    return isLower;
}

const Rows manualGearsRows = items;
const Feature manualGearsFeature = {
    .settings = settings,
    .init = [] { gearbox.forget(); },
    .frame = frame,
    .events = &events,
};
