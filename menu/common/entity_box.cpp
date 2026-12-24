#include "common/entity_box.hpp"

#include "ol/box.hpp"

using namespace ol;

namespace {

/* Metres from the middle to each side. */
struct HalfSize {
    float length;
    float width;
    float height;
};

/* Near enough for a box around it. */
HalfSize sizeOf(const VehicleInfo *info) {
    using enum VehicleKind;
    switch (info ? info->kind : Sedan) {
    case Motorcycle:
    case Bicycle:
        return {.length = 1.1F, .width = 0.4F, .height = 0.7F};
    case Truck:
    case Service:
    case Train:
    case Trailer:
        return {.length = 4.0F, .width = 1.3F, .height = 1.5F};
    case Boat:
        return {.length = 3.5F, .width = 1.3F, .height = 1.0F};
    case Helicopter:
    case Plane:
        return {.length = 5.0F, .width = 2.0F, .height = 1.6F};
    default:
        return {.length = 2.3F, .width = 1.0F, .height = 0.8F};
    }
}

bool findVehicle(const Entity &vehicle, ScreenBox &box) {
    const HalfSize size = sizeOf(infoOf(static_cast<VehicleModel>(vehicle.model())));
    const Vec3 place = objectPosition(vehicle.object());
    const Vec3 forward = vehicle.forward() * size.length;
    const Vec3 right = vehicle.right() * size.width;
    const Vec3 up = {.z = size.height};
    const Vec3 corners[] = {forward + right, forward - right, right - forward, Vec3{} - forward - right};
    for (const Vec3 &corner : corners) {
        if (!box.include(place + corner + up) || !box.include(place + corner - up)) {
            return false;
        }
    }
    return true;
}

bool findPerson(const Entity &person, ScreenBox &box) {
    constexpr float toHead = 0.9F; /* metres from the middle */
    constexpr float toFeet = 1.0F;
    constexpr float width = 0.45F; /* of the height */
    const Vec3 place = objectPosition(person.object());
    if (!box.include(place + Vec3{.z = toHead}) || !box.include(place - Vec3{.z = toFeet})) {
        return false;
    }
    const float half = (box.bottom - box.top) * width * 0.5F * stageHeight / stageWidth;
    box.left -= half;
    box.right += half;
    return true;
}

bool findObject(const Entity &object, ScreenBox &box) {
    const Bounds bounds = propBounds(object);
    const Vec3 place = objectPosition(object.object());
    const Vec3 right = object.right();
    const Vec3 forward = object.forward();
    const Vec3 up = upOf(object);
    constexpr uint32_t corners = 8;
    for (uint32_t corner = 0; corner < corners; corner++) {
        const float x = (corner & 1U) != 0 ? bounds.max.x : bounds.min.x;
        const float y = (corner & 2U) != 0 ? bounds.max.y : bounds.min.y;
        const float z = (corner & 4U) != 0 ? bounds.max.z : bounds.min.z;
        if (!box.include(place + (right * x) + (forward * y) + (up * z))) {
            return false;
        }
    }
    return static_cast<bool>(bounds);
}

/* A small box in its middle, for one that is too near to see all of it. */
bool findMiddle(const Entity &object, ScreenBox &box) {
    constexpr float half = 30.0F; /* on the stage */
    if (!box.include(objectPosition(object.object()))) {
        return false;
    }
    box.left -= half / stageWidth;
    box.right += half / stageWidth;
    box.top -= half / stageHeight;
    box.bottom += half / stageHeight;
    return true;
}

} // namespace

Vec3 upOf(const Entity &entity) {
    const Vec3 right = entity.right();
    const Vec3 forward = entity.forward();
    return {
        .x = (right.y * forward.z) - (right.z * forward.y),
        .y = (right.z * forward.x) - (right.x * forward.z),
        .z = (right.x * forward.y) - (right.y * forward.x),
    };
}

bool findBox(const Entity &entity, ScreenBox &box) {
    switch (entity.kind()) {
    case EntityKind::Vehicle:
        return findVehicle(entity, box);
    case EntityKind::Person:
        return findPerson(entity, box);
    default:
        return findObject(entity, box);
    }
}

bool findOnScreen(const Entity &entity, ScreenBox &box) {
    if (findBox(entity, box)) {
        return true;
    }
    box = {};
    return findMiddle(entity, box);
}
