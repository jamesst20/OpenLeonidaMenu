#include "chaos/chaos.hpp"

#include "common/common.hpp"

using namespace ol;

namespace {

constexpr float radius = 45.0F;

bool rainsFire;
bool pullsVehicles;

/* Nothing that a mission needs, and nobody who follows the player. */
template <void (*use)(const Entity &entity)> void eachFree(EntityKind kind) {
    eachNear(kind, radius, [](const Entity &entity) {
        if (isFree(entity)) {
            use(entity);
        }
    });
}

/* Many explosions in one frame are too much for the game, so they come one after the other. */
constexpr int32_t mostWaiting = 24;
Vehicle waiting[mostWaiting];
int32_t waitingCount;

void explodeVehicles() {
    waitingCount = 0;
    eachFree<[](const Entity &entity) {
        if (waitingCount < mostWaiting) {
            waiting[waitingCount++] = entity.asVehicle();
        }
    }>(EntityKind::Vehicle);
}

void explodeNext() {
    constexpr uint32_t pause = 4;
    if (waitingCount > 0 && isEvery(pause)) {
        if (const Vehicle vehicle = waiting[--waitingCount]) {
            vehicle.explode();
        }
    }
}

void pushAway(const Entity &entity) {
    constexpr float force = 22.0F;
    const Vec3 way = (entity.position() - Player::current().position()).horizontal().normalized();
    entity.push(way + Vec3{.z = 0.5F}, force);
}

void shockwave() {
    eachFree<pushAway>(EntityKind::Vehicle);
    eachFree<[](const Entity &entity) {
        knockOverAt(entity.position());
        pushAway(entity);
    }>(EntityKind::Person);
}

void launchVehicles() {
    eachFree<[](const Entity &entity) { entity.push({.z = 1.0F}, 18.0F); }>(EntityKind::Vehicle);
}

void killPeople() {
    eachFree<[](const Entity &entity) { entity.asPerson().kill(); }>(EntityKind::Person);
}

void clearVehicles() {
    eachFree<[](const Entity &entity) { entity.remove(); }>(EntityKind::Vehicle);
}

void explodeAhead() {
    constexpr float distance = 15.0F;
    const Player player = Player::current();
    explodeAt(alongGround(player.position(), player.forward().horizontal().normalized() * distance),
              ExplosionKind::Rocket, 1.0F);
}

/* Explosions around the player, but never close by. */
void rainFire() {
    constexpr uint32_t pause = 20;
    constexpr float nearest = 18.0F;
    constexpr float width = 45.0F;
    if (!rainsFire || !isEvery(pause)) {
        return;
    }
    const Vec3 middle = Player::current().position();
    Vec3 place = {
        .x = middle.x + randomBetween(-width, width), .y = middle.y + randomBetween(-width, width), .z = middle.z + 2.0F};
    float ground = 0.0F;
    if (place.distance(middle) > nearest && surfaceBelow(place + Vec3{.z = 30.0F}, ground)) {
        place.z = ground;
        explodeByNobodyAt(place, ExplosionKind::Rocket, 1.0F);
    }
}

Vec3 hole;

void pullIn() {
    constexpr uint32_t pause = 3;
    constexpr float ahead = 22.0F;
    if (!pullsVehicles || !isEvery(pause)) {
        return;
    }
    const Player player = Player::current();
    hole = player.position() + (player.forward().horizontal().normalized() * ahead) + Vec3{.z = 8.0F};
    eachFree<[](const Entity &entity) {
        constexpr float pull = 14.0F;
        entity.setVelocity((hole - entity.position()).normalized() * pull);
    }>(EntityKind::Vehicle);
}

void frame() {
    explodeNext();
    if (!Player::isTeleporting()) {
        rainFire();
        pullIn();
    }
}

constexpr Setting settings[] = {
    {"chaos_fire", rainsFire, false},
    {"chaos_hole", pullsVehicles, false},
};

constexpr auto near = needs<nearbyNeeds, Entity::velocityNeeds>;

constexpr Item items[] = {
    Section("Going on"),
    Toggle("Meteor shower", rainsFire)
        .icon(icons::bomb)
        .about("Explosions around you. Turn on god mode first.")
        .needs(needs<natives::explosion, natives::surfaceHeight>),
    Toggle("Black hole for vehicles", pullsVehicles).needs(near),
    Section("Once"),
    Action("Explosion 15 m ahead", explodeAhead).needs(needs<natives::pedExplosion>),
    Action("Shockwave", shockwave).about("Throws people and vehicles away from you.").needs(near),
    Action("Launch all vehicles", launchVehicles).needs(near),
    Action("Blow up all vehicles", explodeVehicles).needs(needs<nearbyNeeds, natives::vehicleExplode>),
    Action("Kill everybody nearby", killPeople)
        .icon(icons::skull)
        .about("Except people that a mission needs.")
        .needs(needs<nearbyNeeds, Person::healthNeeds>),
    Action("Remove all vehicles nearby", clearVehicles).needs(needs<nearbyNeeds, Entity::removeNeeds>),
};

} // namespace

const Feature chaosFeature = {.settings = settings, .frame = frame};

const Page chaosPage = {.title = "Chaos", .items = items};
