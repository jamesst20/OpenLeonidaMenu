#include "vehicle/car_weapons.hpp"
#include "vehicle/carry.hpp"
#include "vehicle/crowd.hpp"
#include "vehicle/devices.hpp"
#include "vehicle/gadgets.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/stunts.hpp"
#include "vehicle/tyre_smoke.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

bool frozen;
bool burning;
int32_t transparency;

void applyFreeze(const Entity &vehicle, bool on) {
    vehicle.setFrozen(on);
}

/* Holds a vehicle where it is. With a driver in it, the game's own freeze does nothing. */
class Standstill {
  public:
    void update(const Entity &vehicle) {
        constexpr float drift = 0.02F; /* metres that nobody sees */
        constexpr float jump = 1.0F;   /* a teleport, and not the engine */
        if (!frozen || !vehicle) {
            vehicle_ = {};
            return;
        }
        const float moved = vehicle.distanceTo(place_);
        if (vehicle != vehicle_ || moved > jump) {
            vehicle_ = vehicle;
            place_ = vehicle.position();
        } else if (moved > drift) {
            vehicle.setPosition(place_);
        }
        vehicle.setVelocity({});
        vehicle.setSpin(0.0F, 0.0F, 0.0F);
    }

  private:
    Entity vehicle_;
    Vec3 place_;
};

Standstill standstill;

void applyFire(const Entity &vehicle, bool on) {
    if (!on) {
        menu::natives::entityStopBurning.call(vehicle, 0.0F, 0, 0);
    } else if (!menu::natives::entityBurning.call<bool>(vehicle)) {
        menu::natives::entityBurn.call(vehicle, 1.0F, 0, 0);
    }
}

/* The game moves a passenger to the wheel after a while. The player stays until they get out or take the wheel. */
class SeatHold {
  public:
    /* The player may still be held from when the menu was loaded before. */
    static void reset() { isOn_ = true; }

    static void set(const Player &player, int32_t seat) {
        isOn_ = seat != seats::driver;
        player.setStaysInSeat(isOn_);
    }

    /* Else they would also stay a passenger of the next car that they get in on that side. */
    static void update(const Player &player) {
        if (isOn_ && natives::pedSetFlag.isKnown() && !player.vehicle()) {
            isOn_ = false;
            player.setStaysInSeat(false);
        }
    }

  private:
    static inline bool isOn_ = false;
};

constexpr const char *transparencyNames[] = {"Off", "25 %", "50 %", "75 %", "Invisible", nullptr};

void applyTransparency(const Entity &vehicle, bool on) {
    constexpr int32_t opacities[] = {255, 90, 75, 40, 0}; /* vehicles stay solid above 100 */
    static_assert(count(transparencyNames) == count(opacities) + 1, "one name for each opacity");
    if (on) {
        menu::natives::entitySetAlpha.call(vehicle, opacities[transparency], 0);
    } else {
        menu::natives::entityResetAlpha.call(vehicle);
    }
}

bool isSeeThrough;

EntitySwitch switches[] = {
    {frozen, applyFreeze},
    {burning, applyFire},
    {isSeeThrough, applyTransparency},
};

void frame() {
    const Vehicle vehicle = Player::current().lastVehicle();
    SeatHold::update(Player::current());
    stunts::update();
    gadgets::update();
    carWeapons::update();
    carry::update();
    isSeeThrough = transparency != 0;
    standstill.update(vehicle);
    for (EntitySwitch &each : switches) {
        each.update(vehicle);
    }
}

void changeTransparency() {
    if (transparency != 0) {
        applyTransparency(Player::current().lastVehicle(), true);
    }
}

/* Counted from the driver, who has 0. The vehicle is empty when the player is in none. */
struct Seating {
    Player player = Player::current();
    Vehicle vehicle = player.vehicle();
    int32_t count = vehicle.seatCount();
    int32_t current = menu::natives::pedSeat.call<int32_t>(player) - seats::driver;

    [[nodiscard]] bool isFree(int32_t seat) const { return seat < count && vehicle.isSeatFree(seat + seats::driver); }

    void take(int32_t seat) const {
        SeatHold::set(player, seat + seats::driver);
        player.enter(vehicle, seat + seats::driver);
    }
};

/* Says so when the player is in no vehicle, or when it has no free seat to move to. */
template <bool (*move)(const Seating &seating)> void changeSeat() {
    const Seating seating;
    if (!seating.vehicle) {
        showProblem("Get in a vehicle first.");
    } else if (!move(seating)) {
        showProblem("There is no free seat.");
    }
}

bool takeNextSeat(const Seating &seating) {
    for (int32_t i = 1; i < seating.count; i++) {
        const int32_t seat = (seating.current + i) % seating.count;
        if (seating.isFree(seat)) {
            seating.take(seat);
            return true;
        }
    }
    return false;
}

/* The seats lie in pairs, side by side. */
bool climbOver(const Seating &seating) {
    const int32_t beside = seating.current % 2 == 0 ? seating.current + 1 : seating.current - 1;
    if (!seating.isFree(beside)) {
        return false;
    }
    SeatHold::set(seating.player, beside + seats::driver);
    menu::natives::pedShiftSeat.call(seating.player, seating.vehicle, beside + seats::driver);
    return true;
}

bool sitInTheBack(const Seating &seating) {
    constexpr int32_t firstBehind = 2;
    if (seating.current >= firstBehind) {
        return true;
    }
    for (int32_t seat = firstBehind; seat < seating.count; seat++) {
        if (seating.isFree(seat)) {
            seating.take(seat);
            return true;
        }
    }
    return false;
}

void bringVehicle() {
    constexpr float distance = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    const Vehicle vehicle = player.lastVehicle();
    if (!vehicle || player.vehicle()) {
        showProblem("Get out of a vehicle first.");
        return;
    }
    vehicle.setPosition(alongGround(player.position(), player.forward().horizontal() * distance) + above);
    vehicle.putOnGround();
}

void clone() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        spawnVehicle(static_cast<VehicleModel>(vehicle.model()));
    } else {
        showProblem("You have not used a vehicle yet.");
    }
}

void killEngine() {
    natives::vehicleSetEngineHealth.call(Player::current().lastVehicle(), 0.0F);
}

constexpr const OffsetId *moveNeeds = needs<stuntNeeds>;
constexpr auto seatNeeds = listOf<menu::natives::pedSeat, Vehicle::seatNeeds>;

constexpr Item lastCarItems[] = {
    Action("Last car: come to me", bringVehicle)
        .needs(needs<natives::entityMove, natives::vehicleOnGround, addresses::entityObject>)
        .about("Puts the last vehicle you used in front of you; on foot only"),
    Action("Clone last car (model)", clone)
        .needs(needs<vehicleNeeds>)
        .about("A new one of the same model, without its paint and parts"),
};

constexpr Item carLookItems[] = {
    Choice("Tyre smoke colour", tyreSmoke::color, tyreSmoke::colorNames)
        .color(tyreSmoke::sampleOf)
        .needs(needs<tyreSmoke::needed>),
    Choice("See-through", transparency, transparencyNames)
        .withoutPosition()
        .onChange(changeTransparency)
        .needs(needs<menu::natives::entitySetAlpha, menu::natives::entityResetAlpha>)
        .about("Only the look: it still hits things"),
};

constexpr Item driftItems[] = {
    Toggle("Drift mode (low tyre grip)", driftMode)
        .needs(needs<handlingNeeds, menu::addresses::handlingWheels>)
        .about("Your car slides easily in bends; replaces Grip on the Handling page"),
    Toggle("Instant stop (L2+X)", stunts::instantStop).needs(moveNeeds),
};

constexpr Item stuntItems[] = {
    Choice("Trick (in a car, X runs it)", stunts::trick, stunts::trickNames)
        .onConfirm(stunts::runTrick)
        .needs(moveNeeds)
        .about("Slingshot pulls the car back, then shoots it forward"),
    Choice("R1 stunt (hold R1)", stunts::balance, stunts::balanceNames)
        .needs(moveNeeds)
        .about("Keeps the car on two wheels as long as you hold R1"),
    Toggle("Hydraulics (L1 + stick)", gadgets::hydraulics)
        .needs(moveNeeds)
        .about("Press L1 to hop; the left stick tilts the car"),
    Toggle("Spin", stunts::spin).needs(moveNeeds).about("Your car turns around all the time"),
};

constexpr Item seatItems[] = {
    Action("Next seat", changeSeat<takeNextSeat>).needs(needs<seatNeeds, Person::enterNeeds>),
    Action("Climb over to the seat beside me", changeSeat<climbOver>)
        .needs(needs<seatNeeds, menu::natives::pedShiftSeat, natives::pedSetFlag>),
    Action("Sit in the back", changeSeat<sitInTheBack>).needs(needs<seatNeeds, Person::enterNeeds>),
};

constexpr Item drivingHelpItems[] = {
    Toggle("Auto-drive to waypoint (driver)", gadgets::autoDrive)
        .onChange(gadgets::changeAutoDrive)
        .needs(
            needs<menu::natives::pedDriveTo, natives::pedStopTasks, menu::natives::pedSeat, menu::addresses::waypoint>)
        .about("The game drives for you and stops when you arrive"),
    Number("Speed limiter (km/h, 0 = off)", stunts::speedLimit, stunts::speedLimits).needs(moveNeeds),
};

constexpr Item carWeaponItems[] = {
    Choice("Car weapons (hold R3)", carWeapons::weapon, carWeapons::weaponNames)
        .needs(needs<carWeapons::needed>)
        .about("They fire while you drive; bombs need a height of 20 m"),
    Toggle("Collision bomb", crowd::collisionBomb)
        .needs(needs<crowdNeeds, natives::pedExplosion>)
        .about("A hard crash makes an explosion in front of your car"),
};

constexpr Item troubleItems[] = {
    Toggle("Freeze vehicle", frozen)
        .needs(needs<natives::entityFreeze, natives::entityMove, natives::entitySpin, Entity::velocityNeeds>)
        .about("Your vehicle does not move until you switch this off"),
    Toggle("Car on fire", burning)
        .needs(needs<menu::natives::entityBurn, menu::natives::entityStopBurning>)
        .about("Switching it off puts the fire out"),
};

constexpr Item breakVehicleItems[] = {
    Action("Kill engine", killEngine).needs(needs<natives::vehicleSetEngineHealth>),
    Action("Empty fuel", [] { Player::current().lastVehicle().setFuel(0.0F); }).needs(needs<natives::vehicleSetFuel>),
    Action("Burst tyres", [] { devices::burstTyres(Player::current().lastVehicle()); })
        .needs(needs<menu::natives::vehicleBreak>),
    Action("Destroy body", [] { devices::wreckBody(Player::current().lastVehicle()); })
        .needs(needs<menu::natives::vehicleBreak>),
    Action("Explode vehicle", [] { Player::current().lastVehicle().explode(); }).needs(needs<natives::vehicleExplode>),
};

constexpr Item carryItems[] = {
    Choice("Carry nearest car", carry::mode, carry::modeNames)
        .needs(needs<carry::needed>)
        .about("The nearest vehicle within 25 m goes with you until you choose Off"),
};

void init() {
    SeatHold::reset();
    carry::reset();
}

} // namespace

const Feature extrasFeature = {.init = init, .frame = frame};

const Rows lastCarRows = lastCarItems;
const Rows carLookRows = carLookItems;
const Rows driftRows = driftItems;
const Rows stuntRows = stuntItems;
const Rows seatRows = seatItems;
const Rows drivingHelpRows = drivingHelpItems;
const Rows carWeaponRows = carWeaponItems;
const Rows troubleRows = troubleItems;
const Rows breakVehicleRows = breakVehicleItems;
const Rows carryRows = carryItems;
