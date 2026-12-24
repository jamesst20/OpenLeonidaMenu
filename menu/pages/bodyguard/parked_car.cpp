#include "bodyguard/parked_car.hpp"

using namespace ol;

Vehicle findParkedCar(float nearest, bool (*isAllowed)(const Vehicle &car)) {
    static constexpr float highest = 4.0F; /* metres */
    constexpr float farthest = 120.0F;
    static Vehicle found;
    static float least;
    static float best;
    static bool (*allows)(const Vehicle &car);
    allows = isAllowed;
    found = {};
    least = nearest;
    best = farthest;
    eachNear(EntityKind::Vehicle, farthest, [](const Entity &entity) {
        const Vehicle vehicle = entity.asVehicle();
        const Vec3 way = vehicle.position() - Player::current().position();
        const float distance = way.length();
        const bool isLevel = way.z > -highest && way.z < highest;
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
        const bool isCar = info && info->kind <= VehicleKind::Van;
        if (isCar && isLevel && distance > least && distance < best && vehicle.isStreetLife() &&
            vehicle.isSeatFree(seats::driver) && vehicle.isSeatFree(seats::passenger) && (!allows || allows(vehicle))) {
            found = vehicle;
            best = distance;
        }
    });
    return found;
}
