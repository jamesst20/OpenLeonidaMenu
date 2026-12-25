#include "self/self.hpp"

#include "common/fight.hpp"

using namespace ol;

namespace {

enum class Force : uint8_t {
    None,
    Push,
    Destroy,
    PushAndDestroy,
};

int32_t forcefield;
int32_t pushSpeed; /* metres per second */
constexpr const char *names[] = {"Off", "Push", "Destroy", "Push and destroy", nullptr};

void push(const Entity &entity) {
    const auto speed = static_cast<float>(pushSpeed);
    const Vec3 upwards = {.z = speed / 4.0F};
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

void throwVehicle(const Entity &vehicle) {
    push(vehicle);
    destroyVehicle(vehicle);
}

/* The dead fly too. */
void throwPerson(const Entity &person) {
    killEntity(person);
    push(person);
}

struct Effect {
    void (*onVehicle)(const Entity &vehicle);
    void (*onPerson)(const Entity &person);
};

Effect effectOf(Force force) {
    switch (force) {
    case Force::Destroy:
        return {.onVehicle = destroyVehicle, .onPerson = killEntity};
    case Force::PushAndDestroy:
        return {.onVehicle = throwVehicle, .onPerson = throwPerson};
    default:
        return {.onVehicle = push, .onPerson = pushPerson};
    }
}

void frame() {
    constexpr uint32_t framesBetween = 10;
    constexpr float vehicleRadius = 20.0F;
    constexpr float personRadius = 6.0F;
    const auto force = static_cast<Force>(forcefield);
    if (force == Force::None || frameNumber() % framesBetween != 0) {
        return;
    }
    const Effect effect = effectOf(force);
    eachNear(EntityKind::Vehicle, vehicleRadius, effect.onVehicle);
    eachNear(EntityKind::Person, personRadius, effect.onPerson);
}

constexpr IntRange speedRange = {.min = 5, .max = 60, .step = 5, .initial = 20};

constexpr Setting settings[] = {{"forcefield_speed", pushSpeed, speedRange}};

constexpr Item items[] = {
    Choice("Forcefield", forcefield, names)
        .needs(needs<nearbyNeeds, natives::entitySetVelocity, natives::vehicleExplode, natives::entitySetHealth,
                     natives::explosion>)
        .about("Works on vehicles within 20 m and people within 6 m of you"),
    Number("Push speed (m/s)", pushSpeed, speedRange).about("How hard Push throws them away"),
};

} // namespace

const Feature forcefieldFeature = {.settings = settings, .frame = frame};

const Page forcefieldPage = {.title = "Forcefield", .items = items};
