#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "weapon/flamethrower.hpp"
#include "weapon/special_bullets.hpp"

#include "ol/ol.hpp"

#include <cstddef>
#include <cstring>

/* Bullets of other weapons, rockets that are steered, and the flamethrower. */

using namespace ol;

namespace {

using Bullet = test::Recorded<menu::natives::bullet>;
using RayStart = test::Recorded<natives::rayStart>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Burning = test::Recorded<menu::natives::entityBurning>;
using Burn = test::Recorded<menu::natives::entityBurn>;
using Explosion = test::Recorded<natives::pedExplosion>;
using Loaded = test::Recorded<natives::particlesLoaded>;
using Flames = test::Recorded<natives::particleStartAt>;
using Objects = test::FakeEntities<4>;

constexpr Vec3 cameraForward = {.y = 1.0F};
constexpr uint32_t playerId = 77;
constexpr size_t idField = 0x9c;

struct Projectile {
    uint64_t kind;
    uintptr_t object;
    uint8_t unknown[0x10];
    uint32_t state;
    uint32_t unknownId;
    uint32_t noOwner;
    uint32_t owner;
};

struct Projectiles {
    const Projectile *items;
    uint32_t stride;
    uint32_t count;
    uint8_t unknown[0x10];
    const uint32_t *flags;
};

Weapon held;
bool isShooting;
bool isLoaded;
Vec3 wall;
Entity target; /* what the ray meets */

Projectile projectiles[4];
uint32_t flags[4];
const Projectiles list = {
    .items = projectiles, .stride = sizeof(Projectile), .count = 4, .unknown = {}, .flags = flags};
const Projectiles *const source = &list;

void rayResult(NativeContext *context) {
    constexpr int32_t hit = 1;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &wall, sizeof wall);
    std::memcpy(context->args[4].p, &target.handle(), sizeof(Handle));
    context->result[0].u = 2;
}

/* The object is 1 or higher in its lowest bits, as in the game. */
void fly(int32_t slot, uint32_t owner, uint32_t state) {
    Objects::set(slot, fake::kindField, EntityKind::Object);
    projectiles[slot] = {.object = Objects::object(slot) | 1U, .state = state, .owner = owner};
    flags[slot] = 0x3ffff;
}

void openBullets() {
    test::start();
    Bullet::use();
    RayStart::use();
    SetVelocity::use();
    Burning::use();
    Burn::use();
    Explosion::use();
    Loaded::use();
    Flames::use();
    Objects::use(EntityKind::Object);
    std::memset(projectiles, 0, sizeof projectiles);
    std::memset(flags, 0, sizeof flags);
    std::memcpy(fake::playerObject + idField, &playerId, sizeof playerId);
    held = Weapon::Duke556;
    isShooting = false;
    isLoaded = true;
    wall = fake::playerPosition + Vec3{.y = 50.0F};
    target = {};
    test::put(menu::addresses::projectiles, &source);
    test::put(menu::addresses::weaponFind, +[](Weapon /*weapon*/) -> uintptr_t { return isLoaded ? 1 : 0; });
    test::put(menu::natives::pedShooting, +[](NativeContext *context) { context->result[0].u = isShooting ? 1 : 0; });
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(natives::rayResult, rayResult);
    test::put(addresses::cameraForward, &cameraForward);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityId, idField);
    test::put(menu::values::projectileObject, offsetof(Projectile, object));
    test::put(menu::values::projectileState, offsetof(Projectile, state));
    test::put(menu::values::projectileOwner, offsetof(Projectile, owner));
    test::putRest(needs<guidedRocketNeeds, flamethrowerNeeds>);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Bullets & damage"));
}

void chooseRockets() {
    CHECK(rows::select("Bullet type"));
    test::press(buttons::padRight);
}

} // namespace

TEST(firesOneBulletOfAnotherWeapon) {
    openBullets();
    chooseRockets();
    CHECK_EQUAL(Bullet::count, 0);
    isShooting = true;
    test::frames(5);
    CHECK_EQUAL(Bullet::count, 1);
    CHECK_EQUAL(Bullet::args[6].u, static_cast<uint64_t>(Weapon::HaunersHAT));
    CHECK_EQUAL(Bullet::argument<Vec3>(2).y, wall.y);
}

TEST(firesAStunBulletAtAWallCloseBy) {
    openBullets();
    chooseRockets();
    test::press(buttons::padRight);
    test::frames(10); /* the time between two bullets, since the test before this one fired too */
    wall = fake::playerPosition + Vec3{.y = 5.0F};
    isShooting = true;
    test::frames(5);
    CHECK_EQUAL(Bullet::count, 1);
    CHECK_EQUAL(Bullet::args[6].u, static_cast<uint64_t>(Weapon::CoilShocker));

    test::press(buttons::padRight);
    CHECK_EQUAL(bulletType, 0); /* there are no others */
}

/* Its numbers stood for other bullets. */
TEST(ignoresTheOldBulletSetting) {
    test::start("bullet_type=2\n");
    CHECK_EQUAL(bulletType, 0);
}

TEST(firesNoRocketAtAWallCloseBy) {
    openBullets();
    chooseRockets();
    wall = fake::playerPosition + Vec3{.y = 5.0F};
    isShooting = true;
    test::frames(5);
    CHECK_EQUAL(Bullet::count, 0);
}

TEST(firesNothingThatIsNotLoaded) {
    openBullets();
    chooseRockets();
    isLoaded = false;
    isShooting = true;
    test::frames(5);
    CHECK_EQUAL(Bullet::count, 0);
}

TEST(steersOnlyThePlayersFlyingRockets) {
    constexpr uint32_t over = 0x20;
    openBullets();
    fly(0, playerId + 1, 0);
    fly(1, playerId, over);
    fly(2, playerId, 0);
    CHECK(rows::choose("Guided rockets"));
    test::frame();
    CHECK_EQUAL(SetVelocity::count, 0); /* no rocket launcher in hand */

    held = Weapon::HaunersHAT;
    test::frame();
    CHECK_EQUAL(SetVelocity::count, 1);
    CHECK(SetVelocity::argument<Handle>(0) == Objects::handle(2));
}

TEST(burnsWhatTheFlamesReach) {
    openBullets();
    Loaded::result = 1;
    Objects::set(0, fake::kindField, EntityKind::Vehicle);
    target = Objects::entity(0);
    CHECK(rows::choose("Flamethrower (hold R2)"));
    test::frames(40);
    CHECK_EQUAL(Flames::count, 0);

    for (int32_t i = 0; i < 40; i++) {
        test::frame(buttons::r2);
    }
    CHECK(Flames::count > 10);
    CHECK_EQUAL(Burn::count, 4);
    CHECK_EQUAL(Explosion::count, 0);

    target = {};
    for (int32_t i = 0; i < 30; i++) {
        test::frame(buttons::r2);
    }
    CHECK_EQUAL(Burn::count, 4);
    CHECK_EQUAL(Explosion::count, 1);
}
