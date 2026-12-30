#include "weapon/shot_mode.hpp"

#include "common/people.hpp"
#include "common/spawned.hpp"
#include "spooner/objects.hpp"
#include "vehicle/devices.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

namespace magnet {

constexpr int32_t everything = 0;
constexpr int32_t vehicles = 1;
constexpr int32_t people = 2;
constexpr int32_t animals = 3;

} // namespace magnet

/* Pulls the player to a place until something is in the way. */
class Grapple {
  public:
    void start(const Vec3 &place) {
        constexpr Vec3 standing = {.z = 1.0F};
        hook_ = place + standing;
        isReeling_ = true;
    }

    void update() {
        constexpr float speed = 30.0F; /* metres per second */
        constexpr float arrived = 1.0F;
        if (!isReeling_) {
            return;
        }
        const Player player = Player::current();
        const Vec3 way = hook_ - player.position();
        const float step = speed * frameSeconds();
        isReeling_ = way.length() >= arrived && way.length() >= step && player.moveBy(way.normalized() * step);
    }

  private:
    Vec3 hook_;
    bool isReeling_ = false;
};

Grapple grapple;

void placeRandomObject(const Vec3 &position) {
    static Spawned<Entity, 20> placed;
    const PropRequest request = {
        .model = randomModel(objectGroups[randomBelow(objectGroups.size())]),
        .position = position,
        .forward = {.y = 1.0F},
    };
    requestProp(request, [](const Entity &prop) {
        if (prop) {
            placed.add(prop);
        }
    });
}

void duplicate(const Entity &entity, const Vec3 &position) {
    constexpr Vec3 beside = {.x = 1.0F, .z = 1.0F};
    if (entity.kind() == EntityKind::Vehicle) {
        spawnVehicle(static_cast<VehicleModel>(entity.model()));
    } else if (entity.kind() == EntityKind::Person) {
        requestPerson({.model = entity.model(), .position = position + beside, .forward = entity.forward()},
                      [](const Person & /*person*/) {});
    }
}

void attract(const Entity &entity, const Vec3 &place) {
    constexpr float speed = 15.0F;
    constexpr float nearest = 1.0F;
    constexpr Vec3 above = {.z = 1.0F};
    const Vec3 way = place - entity.position();
    if (way.length() >= nearest) {
        entity.setVelocity((way + above) * (speed / way.length()));
    }
}

} // namespace

const char *const shotModeNames[] = {
    "Off",   "Remove",     "Push", "Revive",        "Repair", "Grapple",
    "Paint", "Open doors", "Copy", "Random object", "Magnet", nullptr,
};

int32_t magnetTarget;
const char *const magnetTargetNames[] = {"Everything", "Vehicles", "People", "Animals", nullptr};

void useShotMode(ShotMode mode, const RayEnd &end) {
    constexpr float pushSpeed = 25.0F;
    switch (mode) {
    case ShotMode::Delete:
        end.entity.remove();
        break;
    case ShotMode::Force:
        end.entity.push(cameraForward(), pushSpeed);
        break;
    case ShotMode::Revive:
        end.entity.asPerson().revive();
        break;
    case ShotMode::Repair:
        if (const Vehicle vehicle = end.entity.asVehicle()) {
            repairVehicle(vehicle);
        }
        break;
    case ShotMode::Paint:
        if (const Vehicle vehicle = end.entity.asVehicle()) {
            paintRandomly(vehicle);
        }
        break;
    case ShotMode::Doors:
        if (const Vehicle vehicle = end.entity.asVehicle()) {
            devices::openDoors(vehicle);
        }
        break;
    case ShotMode::Duplicate:
        duplicate(end.entity, end.position);
        break;
    case ShotMode::Grapple:
        grapple.start(end.position);
        break;
    case ShotMode::Objects:
        placeRandomObject(end.position);
        break;
    case ShotMode::Off:
    case ShotMode::Magnet:
        break;
    }
}

void useMagnet(const Vec3 &place) {
    constexpr float radius = 60.0F; /* metres */
    static Vec3 center;
    center = place;
    if (magnetTarget == magnet::everything || magnetTarget == magnet::vehicles) {
        eachNear(EntityKind::Vehicle, radius, [](const Entity &vehicle) { attract(vehicle, center); });
    }
    if (magnetTarget != magnet::vehicles) {
        eachNear(EntityKind::Person, radius, [](const Entity &entity) {
            const bool isAnimal = entity.asPerson().isAnimal();
            if (magnetTarget != (isAnimal ? magnet::people : magnet::animals)) {
                attract(entity, center);
            }
        });
    }
}

void updateGrapple() {
    grapple.update();
}
