#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "common/topple.hpp"
#include "weapon/no_limits.hpp"
#include "weapon/weapon.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Bullet = test::Recorded<menu::natives::bullet>;
using RayStart = test::Recorded<natives::rayStart>;
using Health = test::Recorded<natives::entityHealth>;
using Push = test::Recorded<natives::explosion>;
using Shooting = test::Recorded<menu::natives::pedShooting>;
using IsDown = test::Recorded<menu::natives::pedIsDown>;
using People = test::FakeEntities<4>;

constexpr Vec3 cameraForward = {.y = 1.0F};
constexpr Vec3 ahead = fake::playerPosition + Vec3{.y = 20.0F};
constexpr size_t placeField = 0x70;

bool isHidden; /* a wall is in the way */

void rayResult(NativeContext *context) {
    const int32_t hit = isHidden ? 1 : 0;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &fake::playerPosition, sizeof(Vec3));
    context->result[0].u = 2;
}

/* Everybody but the player stands ahead of them. */
void position(NativeContext *context) {
    const bool isPlayer = std::memcmp(context->args, &fake::player, sizeof fake::player) == 0;
    std::memcpy(context->result, isPlayer ? &fake::playerPosition : &ahead, sizeof ahead);
}

void openAimbot() {
    test::start();
    Bullet::use();
    RayStart::use();
    Health::use();
    Shooting::use();
    Push::use();
    IsDown::use();
    Health::result = 200;
    isHidden = false;
    People::use(EntityKind::Person);
    People::set(0, fake::kindField, EntityKind::Person);
    People::set(0, placeField, ahead);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityPlace, placeField);
    test::put(natives::entityPosition, position);
    test::put(natives::rayResult, rayResult);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(addresses::cameraForward, &cameraForward);
    test::put(
        natives::pedCurrentWeapon, +[](NativeContext *context) {
            constexpr Weapon held = Weapon::Duke556;
            std::memcpy(context->args[2].p, &held, sizeof held);
        });
    test::putRest(needs<targetNeeds, Topple::needs>);
    test::openMenu();
    CHECK(test::choose("Weapon Menu"));
    CHECK(test::choose("Aimbot"));
    CHECK(test::choose("Silent aim (shots find the target)"));
}

} // namespace

TEST(shotsFindTheTarget) {
    openAimbot();
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);

    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 1);
    CHECK_EQUAL(Bullet::args[6].u, static_cast<uint64_t>(Weapon::Duke556));
    CHECK(Bullet::argument<Vec3>(0).y < ahead.y);
    CHECK(Bullet::argument<Vec3>(2).y > ahead.y);
}

TEST(silentShotsHurtProtectedPeople) {
    using Vulnerable = test::Recorded<menu::natives::entitySetVulnerable>;
    openAimbot();
    Vulnerable::use();
    test::putRest(needs<hurtProtectedNeeds>);
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Vulnerable::count, 0);
    hurtProtected = true;
    test::frame();
    CHECK_EQUAL(Vulnerable::count, 1);
    CHECK_EQUAL(Bullet::count, 2);
    hurtProtected = false;
}

TEST(silentShotsCanOnlyKnockDown) {
    openAimbot();
    CHECK(test::select("Silent shots"));
    test::press(buttons::padRight);
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
    CHECK_EQUAL(Push::count, 1);
    CHECK(Push::argument<Vec3>(0).y < ahead.y);
    Shooting::result = 0;
    test::frames(12);
    CHECK_EQUAL(Push::count, 2); /* they still stand */
    IsDown::result = 1;
    test::frames(30);
    CHECK_EQUAL(Push::count, 2);
    test::press(buttons::padLeft);
}

TEST(shotsDoNotFindWhoIsBehindAWall) {
    openAimbot();
    isHidden = true;
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
}
