#include "vehicle/vehicle_card.hpp"

#include "vehicle/performance.hpp"
#include "vehicle/speedometer.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

/* The game has no real top speed for the others, and their engines do not drive wheels. */
bool drivesOnRoads(VehicleKind kind) {
    switch (kind) {
    case VehicleKind::Boat:
    case VehicleKind::Helicopter:
    case VehicleKind::Plane:
    case VehicleKind::Train:
    case VehicleKind::Trailer:
        return false;
    default:
        return true;
    }
}

void addSpeed(PictureFacts &out, float metresPerSecond) {
    constexpr float longest = 300.0F / kmh; /* a bit more than the fastest one */
    char text[sizeof(PictureFacts::Bar::value)];
    const speedometer::Speed speed = speedometer::inUnit(metresPerSecond);
    ShownWriter(text).append(speed.number, MenuText{speed.unit});
    out.addBar("Top speed", text, metresPerSecond / longest);
}

/* `part` is from 0 to 1. */
void addPoints(PictureFacts &out, const char *name, float part) {
    char text[sizeof(PictureFacts::Bar::value)];
    TextWriter(text).append(static_cast<int32_t>((part * 100.0F) + 0.5F));
    out.addBar(name, text, part);
}

} // namespace

VehicleCard VehicleCard::of(const Vehicle &vehicle) {
    return {.model = static_cast<VehicleModel>(vehicle.model()), .vehicle = vehicle};
}

VehicleCard VehicleCard::ofLast() {
    return of(Player::current().lastVehicle());
}

Texture VehicleCard::picture() const {
    const VehicleInfo *const info = infoOf(model);
    return info ? info->picture : Texture{};
}

void VehicleCard::write(PictureFacts &out) const {
    const VehicleInfo *const info = infoOf(model);
    if (!info) {
        return;
    }
    ShownWriter(out.caption).append(MenuText{nameOf(info->kind)});
    if (!drivesOnRoads(info->kind)) {
        return;
    }
    const Performance performance = vehicle ? Performance::of(vehicle) : Performance::of(model);
    if (!performance) {
        return;
    }
    addSpeed(out, performance.topSpeed);
    addPoints(out, "Acceleration", performance.acceleration);
    addPoints(out, "Braking", performance.braking);
    if (performance.handling > 0.0F) {
        addPoints(out, "Handling", performance.handling);
    }
}
