#include "teleport/teleport.hpp"

using namespace ol;

namespace {

int32_t distance;
int32_t altitude;

void goForward() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Entity moved = vehicle ? Entity(vehicle) : Entity(player);
    Vec3 step = moved.forward() * static_cast<float>(distance);
    step.z = 0.0F;
    Player::teleport(moved.position() + step, Arrival::Level);
}

void goUpTo(float height) {
    Vec3 position = Player::current().position();
    if (position.z < height) {
        position.z = height;
    }
    Player::teleport(position);
}

constexpr IntRange distanceRange = {.min = 5, .max = 500, .step = 5, .initial = 10};
constexpr IntRange altitudeRange = {.min = 200, .max = 3000, .step = 100, .initial = 500};

constexpr Setting settings[] = {
    {"teleport_distance", distance, distanceRange},
    {"teleport_altitude", altitude, altitudeRange},
};

constexpr Item items[] = {
    Action("Teleport forward", goForward)
        .needs(needs<Player::teleportNeeds, rayNeeds>)
        .about("Through walls too, on the same floor or along the ground"),
    Number("How far forward", distance, distanceRange, " m").about("For Teleport forward"),
    Action("Teleport up", [] { goUpTo(static_cast<float>(altitude)); })
        .needs(needs<Player::teleportNeeds>)
        .about("You fall down again, so have a parachute or an aircraft"),
    Number("How high up", altitude, altitudeRange, " m").about("For Teleport up: the height above the sea"),
    Action("Teleport to space", [] { goUpTo(4000.0F); })
        .needs(needs<Player::teleportNeeds>)
        .about("4 km up; you fall down again, so have a parachute or an aircraft"),
};

} // namespace

const Feature heightFeature = {.settings = settings};

const Page heightPage = {.title = "Forward & up", .items = items};
