#include "common/standstill.hpp"

using namespace ol;

void Standstill::hold(const Entity &vehicle) {
    constexpr float drift = 0.02F; /* metres that nobody sees */
    constexpr float jump = 1.0F;   /* a teleport, and not the engine */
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
