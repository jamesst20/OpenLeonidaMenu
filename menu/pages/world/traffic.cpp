#include "world/world.hpp"

#include "common/lowest_is.hpp"
#include "vehicle/devices.hpp"
#include "world/density.hpp"

using namespace ol;

namespace {

constexpr float radius = 150.0F; /* metres */
constexpr float closeRadius = 30.0F;

bool frozen;
bool hidden;
bool doorsOpen;
bool crazy;

/* Something that is done to all the traffic, and undone later. */
class TrafficSwitch {
  public:
    using Apply = void (*)(const Entity &vehicle);

    constexpr TrafficSwitch(const bool &on, Apply apply, Apply undo) : on_(on), apply_(apply), undo_(undo) {}

    void update() {
        if (on_) {
            eachNear(EntityKind::Vehicle, radius, apply_);
        } else if (isApplied_) {
            eachNear(EntityKind::Vehicle, radius * 2.0F, undo_);
        }
        isApplied_ = on_;
    }

  private:
    const bool &on_;
    Apply apply_;
    Apply undo_;
    bool isApplied_ = false;
};

void freeze(const Entity &vehicle) {
    menu::natives::entityHold.call(vehicle, true);
    vehicle.setVelocity({});
}

void hide(const Entity &vehicle) {
    vehicle.setVisible(false);
}

void show(const Entity &vehicle) {
    vehicle.setVisible(true);
}

TrafficSwitch switches[] = {
    {frozen, freeze, [](const Entity &vehicle) { menu::natives::entityHold.call(vehicle, false); }},
    {hidden, hide, show},
};

bool isDriving(const Entity &vehicle) {
    constexpr float slowest = 1.0F; /* metres per second */
    return vehicle.velocity().horizontalLength() > slowest;
}

void openParked(const Entity &vehicle) {
    if (!isDriving(vehicle)) {
        devices::openDoors(vehicle.asVehicle());
    }
}

/* Every driver suddenly speeds up. */
void goCrazy(const Entity &vehicle) {
    constexpr float speed = 12.0F;
    if (isDriving(vehicle)) {
        vehicle.push(vehicle.forward(), speed);
    }
}

void pushAway(const Entity &vehicle) {
    constexpr float speed = 25.0F;
    constexpr Vec3 upwards = {.z = 0.3F};
    const Vec3 away = (vehicle.position() - Player::current().position()).horizontal();
    if (away.lengthSquared() > 0.0F) {
        vehicle.push(away.normalized() + upwards, speed);
    }
}

void frame() {
    constexpr uint32_t applyFrames = 6;
    constexpr uint32_t crazyFrames = 45;
    if (crazy && frameNumber() % crazyFrames == 0) {
        eachNear(EntityKind::Vehicle, radius, goCrazy);
    }
    if (frameNumber() % applyFrames != 0) {
        return;
    }
    for (TrafficSwitch &each : switches) {
        each.update();
    }
    if (doorsOpen) {
        eachNear(EntityKind::Vehicle, closeRadius, openParked);
    }
}

constexpr const OffsetId *speedNeeds = needs<nearbyNeeds, Entity::velocityNeeds>;

constexpr Item trafficDensityItems[] = {
    Number("Amount of traffic", trafficPercent, trafficRange, "%")
        .shows(percentOfNormal)
        .foundBy("density cars")
        .needs(needs<trafficDensityNeeds>)
        .about("100% is normal, 0% takes it all away"),
};

constexpr Item trafficItems[] = {
    Toggle("Freeze traffic", frozen)
        .needs(needs<nearbyNeeds, menu::natives::entityHold, natives::entitySetVelocity>)
        .about("All vehicles within 150 m stop where they are"),
    Toggle("Invisible traffic", hidden)
        .foundBy("ghost hidden cars")
        .needs(needs<nearbyNeeds, natives::entityVisible>)
        .about("You cannot see the vehicles, but you can still hit them"),
    Toggle("Open parked vehicles", doorsOpen)
        .foundBy("doors cars unlock")
        .needs(needs<nearbyNeeds, menu::natives::vehicleOpenDoor>)
        .about("All vehicles within 30 m that stand still open their doors"),
    Action("Push vehicles away", [] { eachNear(EntityKind::Vehicle, closeRadius, pushAway); })
        .foundBy("cars force")
        .needs(speedNeeds)
        .about("Throws all vehicles within 30 m away from you"),
    Toggle("Crazy traffic", crazy).needs(speedNeeds).about("Every vehicle that drives speeds up again and again"),
};

} // namespace

const Feature trafficFeature = {.frame = frame};

const Rows trafficDensityRows = trafficDensityItems;
const Rows trafficRows = trafficItems;
