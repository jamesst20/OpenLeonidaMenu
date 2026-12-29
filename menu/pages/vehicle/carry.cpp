#include "vehicle/carry.hpp"

using namespace ol;

namespace carry {

namespace {

enum class Mode : int32_t { Off, Above, Roof, Behind };

Vehicle carried;
Mode current = Mode::Off; /* how it is carried */
bool mayBeLeft;           /* on the vehicle, from an earlier start of the menu */

constexpr float reach = 25.0F; /* metres */

void letGo(const Entity &vehicle) {
    menu::natives::entityDetach.call(vehicle, true, true);
}

bool isAttached(const Entity &vehicle) {
    return menu::natives::entityAttached.call<bool>(vehicle);
}

/* What an entity is attached to, or an empty one. */
Entity holderOf(const Entity &entity) {
    return entity && isAttached(entity) ? Entity(menu::natives::entityAttachedTo.call<Handle>(entity)) : Entity();
}

/* Not the one that carries the player's vehicle itself: two vehicles must not hold each other. */
Vehicle nearestVehicle() {
    static Vehicle nearest;
    static float best;
    nearest = {};
    best = reach;
    eachNear(EntityKind::Vehicle, reach, [](const Entity &entity) {
        const Player player = Player::current();
        const float distance = entity.distanceTo(player);
        const Vehicle own = player.lastVehicle();
        if (distance < best && entity != own && !isAttached(entity) && holderOf(own).object() != entity.object()) {
            nearest = entity.asVehicle();
            best = distance;
        }
    });
    return nearest;
}

/* It follows above the player's vehicle, or above the player. */
void pullAlong() {
    constexpr Vec3 above = {.z = 3.5F};
    constexpr float followSpeed = 8.0F; /* for each metre it is off */
    const Player player = Player::current();
    const Vehicle own = player.vehicle();
    const Entity carrier = own ? Entity(own) : Entity(player);
    const Vec3 way = carrier.position() + above - carried.position();
    carried.setVelocity(carrier.velocity() + (way * followSpeed));
}

/* Where its middle goes, from the middle of the vehicle that carries it. */
Vec3 offsetFor(Mode wanted, const Vehicle &carrier) {
    constexpr float roofGap = 0.05F; /* metres */
    constexpr float towGap = 0.8F;
    const Bounds below = propBounds(carrier);
    const Bounds load = propBounds(carried);
    if (wanted == Mode::Roof) {
        return {.z = below.max.z - load.min.z + roofGap};
    }
    return {.y = below.min.y - load.max.y - towGap, .z = below.min.z - load.min.z + roofGap};
}

void attachTo(const Vehicle &carrier, Mode wanted) {
    constexpr int32_t noPart = -1;
    constexpr int32_t usualOrder = 2;
    constexpr Vec3 straight = {};
    menu::natives::entityAttach.call(carried, carrier, noPart, offsetFor(wanted, carrier), straight, false, false,
                                     false, false, usualOrder);
}

void drop() {
    if (carried && current != Mode::Above) {
        letGo(carried);
    }
    carried = {};
    current = Mode::Off;
}

/* Says why when it cannot. */
bool pickUp(Mode wanted) {
    const Vehicle carrier = Player::current().lastVehicle();
    if (wanted != Mode::Above && !carrier) {
        showProblem("Get in a vehicle first.");
        return false;
    }
    if (!carried) {
        carried = nearestVehicle();
    }
    if (!carried) {
        showProblem("There is no vehicle near you.");
        return false;
    }
    if (wanted != Mode::Above) {
        attachTo(carrier, wanted);
    }
    current = wanted;
    return true;
}

void changeTo(Mode wanted) {
    const Vehicle same = carried;
    drop();
    if (wanted != Mode::Off) {
        carried = same;
        if (!pickUp(wanted)) {
            mode = static_cast<int32_t>(Mode::Off);
        }
    }
}

/* Once, as soon as the player has a vehicle. */
void dropWhatIsLeft() {
    if (!mayBeLeft || !areKnown(needs<needed>) || !Player::current().lastVehicle()) {
        return;
    }
    mayBeLeft = false;
    eachNear(EntityKind::Vehicle, reach, [](const Entity &entity) {
        const Entity holder = holderOf(entity);
        if (holder && holder.object() == Player::current().lastVehicle().object()) {
            letGo(entity);
        }
    });
}

} // namespace

int32_t mode;
const char *const modeNames[] = {"Off", "Above me", "On my roof", "Behind me", nullptr};

void reset() {
    carried = {};
    current = Mode::Off;
    mayBeLeft = true;
}

void update() {
    dropWhatIsLeft();
    if (carried.handle() && !carried) { /* it is gone */
        carried = {};
        current = Mode::Off;
        mode = static_cast<int32_t>(Mode::Off);
    }
    if (carried && carried == Player::current().lastVehicle()) { /* the player drives it, so it cannot follow them */
        drop();
        mode = static_cast<int32_t>(Mode::Off);
    }
    if (const auto wanted = static_cast<Mode>(mode); wanted != current) {
        changeTo(wanted);
    }
    if (current == Mode::Above) {
        pullAlong();
    }
}

} // namespace carry
