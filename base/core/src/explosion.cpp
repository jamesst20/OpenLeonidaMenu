#include "ol/explosion.hpp"

#include "ol/player.hpp"

namespace ol {

namespace {

constexpr float ownShake = -1.0F; /* what the kind shakes the camera by itself */

/* The kinds of the names below. */
constexpr uint8_t kinds[] = {
    0,  0,  1,  2,  3,  4,  5,  6,  7,  17, 39, 45, 56, 11, 38, 22, 25, 26, 33, 21, 15, 24, 13, 14, 8,  9,  10, 16, 20,
    53, 54, 64, 55, 40, 43, 42, 44, 27, 31, 41, 58, 35, 61, 50, 51, 28, 52, 66, 65, 18, 32, 37, 59, 46, 47, 48, 49, 62,
};

void explode(const Vec3 &position, int32_t kind, float damage, bool shown) {
    const bool sound = shown;
    const bool invisible = !shown;
    natives::explosion.call(position, kind, 0, damage, sound, invisible, shown ? ownShake : 0.0F);
}

} // namespace

const char *const explosionNames[] = {
    "Off",
    "Grenade",
    "Sticky bomb",
    "Molotov",
    "Big fire",
    "Hi-octane",
    "Car",
    "Plane",
    "Petrol pump",
    "Train",
    "Tanker",
    "Truck",
    "Helicopter",
    "Boat",
    "Rocket",
    "Torpedo",
    "Dynamite",
    "Dynamite stack",
    "Lightning",
    "Firework",
    "Gas canister",
    "Lantern",
    "Smoke",
    "Tear gas",
    "Steam",
    "Flame jet",
    "Water jet",
    "Extinguisher",
    "Bird crap",
    "Flashbang",
    "Proximity mine",
    "Tannerite",
    "Barrel",
    "Mega blast",
    "Large canister",
    "Canister",
    "Fuel",
    "Dynamite (volatile)",
    "Dynamite arrow",
    "Breach charge",
    "Small breach",
    "Motorbike",
    "Electric car",
    "Small boat",
    "Big boat",
    "Air tank",
    "Air blast",
    "Oil container",
    "Inflatable pop",
    "Flame burst",
    "Phosphorus",
    "Flare",
    "Rocket trail",
    "Foam",
    "Powder",
    "Water spray",
    "Spray paint",
    "Hydrant (side)",
    nullptr,
};

ExplosionKind chosenExplosion(int32_t choice) {
    return static_cast<ExplosionKind>(kinds[choice]);
}

void explodeAt(const Vec3 &position, ExplosionKind kind, float damage) {
    constexpr bool sound = true;
    constexpr bool invisible = false;
    natives::pedExplosion.call(Player::current(), position, kind, damage, sound, invisible, ownShake);
}

void explodeByNobodyAt(const Vec3 &position, ExplosionKind kind, float damage) {
    explode(position, static_cast<int32_t>(kind), damage, true);
}

void knockOverAt(const Vec3 &position) {
    constexpr int32_t push = 12; /* a kind of explosion that only pushes */
    explode(position, push, 0.02F, false);
}

} // namespace ol
