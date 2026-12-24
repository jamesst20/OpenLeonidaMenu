#include "self/self.hpp"

#include "common/fight.hpp"

using namespace ol;

namespace {

int32_t forcefield;
constexpr int32_t pushing = 1;
constexpr const char *names[] = {"Off", "Push", "Destroy", nullptr};

void push(const Entity &entity) {
    constexpr float speed = 20.0F; /* metres per second */
    constexpr Vec3 upwards = {.z = speed / 4.0F};
    const Vec3 away = (entity.position() - Player::current().position()).horizontal();
    if (away.lengthSquared() > 0.0F) {
        entity.setVelocity((away.normalized() * speed) + upwards);
    }
}

void pushPerson(const Entity &person) {
    knockOverAt(person.position());
    push(person);
}

/* One that is close goes away first, or the blast would kill the player. */
void destroyVehicle(const Entity &vehicle) {
    constexpr float blastRadius = 9.0F; /* metres */
    if (vehicle.distanceTo(Player::current()) < blastRadius) {
        push(vehicle);
    } else {
        killEntity(vehicle);
    }
}

void frame() {
    constexpr uint32_t framesBetween = 10;
    constexpr float vehicleRadius = 20.0F;
    constexpr float personRadius = 6.0F;
    if (forcefield == 0 || frameNumber() % framesBetween != 0) {
        return;
    }
    eachNear(EntityKind::Vehicle, vehicleRadius, forcefield == pushing ? push : destroyVehicle);
    eachNear(EntityKind::Person, personRadius, forcefield == pushing ? pushPerson : killEntity);
}

constexpr Item items[] = {
    Choice("Forcefield", forcefield, names)
        .needs(needs<nearbyNeeds, natives::entitySetVelocity, natives::vehicleExplode, natives::entitySetHealth,
                     natives::explosion>),
};

} // namespace

const Feature forcefieldFeature = {.frame = frame};

const Page forcefieldPage = {.title = "Forcefield", .items = items};
