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
    Player::teleport(moved.position() + step);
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
        .needs(needs<Player::teleportNeeds>)
        .about("Through walls too, at the height where you are"),
    Number("Forward distance (m)", distance, distanceRange),
    Action("Teleport up", [] { goUpTo(static_cast<float>(altitude)); })
        .needs(needs<Player::teleportNeeds>)
        .about("You fall down again, so have a parachute or an aircraft"),
    Number("Teleport up altitude (m)", altitude, altitudeRange),
    Action("Teleport to space (4 km)", [] { goUpTo(4000.0F); })
        .needs(needs<Player::teleportNeeds>)
        .about("You fall down again, so have a parachute or an aircraft"),
};

} // namespace

const Feature heightFeature = {.settings = settings};

const Page heightPage = {.title = "Movement & height", .items = items};
