#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Freeze = test::Recorded<natives::entityFreeze>;
using Place = test::Recorded<natives::entitySetPosition>;
using FocusClear = test::Recorded<natives::focusClear>;
using VehicleOf = test::Recorded<natives::pedVehicle>;

constexpr Vec3 target = {.x = 100.0F, .y = -200.0F, .z = 60.0F};

bool isWorldLoaded;
float ground;

void start() {
    test::start();
    Freeze::use();
    Place::use();
    FocusClear::use();
    VehicleOf::use();
    isWorldLoaded = false;
    ground = 42.0F;
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            if (isWorldLoaded) {
                std::memcpy(context->args[3].p, &ground, sizeof ground);
                context->result[0].u = 1;
            }
        });
}

Vec3 placedAt() {
    return Place::argument<Vec3>(2);
}

} // namespace

TEST(teleportsToTheGround) {
    start();
    CHECK(Player::teleport(target, Arrival::Ground));
    CHECK(!Player::teleport(target)); /* one at a time */
    CHECK_EQUAL(Freeze::args[2].u, 1);
    test::frames(30);
    CHECK_EQUAL(Place::count, 0);
    CHECK(Player::isTeleporting());

    isWorldLoaded = true;
    test::frame();
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Place::args[0].u, fake::player.lo);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().y, -200.0F);
    CHECK_EQUAL(placedAt().z, 43.0F);
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(FocusClear::count, 1);
    CHECK(!Player::isTeleporting());
}

TEST(teleportsToAnExactPosition) {
    start();
    isWorldLoaded = true;
    CHECK(Player::teleport(target));
    test::frames(20);
    CHECK_EQUAL(placedAt().z, 60.0F);
}

TEST(takesTheVehicleAlong) {
    start();
    VehicleOf::result = 0x101;
    isWorldLoaded = true;
    CHECK(Player::teleport(target));
    test::frames(20);
    CHECK_EQUAL(Place::args[0].u, 0x101);
}

TEST(doesNotWaitForeverForTheGround) {
    start();
    CHECK(Player::teleport(target, Arrival::Ground));
    test::frames(310);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(placedAt().x, fake::playerPosition.x);
    CHECK_EQUAL(placedAt().z, fake::playerPosition.z);
    CHECK(!Player::isTeleporting());
}

TEST(goesBackWhenThereIsNoFloor) {
    start();
    isWorldLoaded = true;
    ground = 10.0F; /* far below */
    CHECK(Player::teleport(target, Arrival::OnFloor));
    CHECK_EQUAL(Place::count, 1); /* there at once, so that the floor loads */
    test::frames(310);
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(placedAt().x, fake::playerPosition.x);
    CHECK(test::game.help.find("nothing to stand on") != std::string::npos);

    ground = 59.0F;
    CHECK(Player::teleport(target, Arrival::OnFloor));
    test::frames(20);
    CHECK_EQUAL(placedAt().x, 100.0F);
}

TEST(goesBackToWhereTheLastOneStarted) {
    start();
    isWorldLoaded = true;
    constexpr Vec3 before = {.x = 1.0F, .y = 2.0F, .z = 3.0F};
    static Vec3 place;
    place = before;
    test::put(
        natives::entityPosition, +[](NativeContext *context) { std::memcpy(context->result, &place, sizeof place); });
    CHECK(!Player::teleportBack());
    CHECK(Player::teleport(target));
    CHECK(!Player::teleportBack()); /* still on the way */
    test::frames(20);
    place = target;

    CHECK(Player::teleportBack());
    test::frames(20);
    CHECK_EQUAL(placedAt().x, before.x);
    CHECK_EQUAL(placedAt().z, before.z);
    place = before;

    CHECK(Player::teleportBack()); /* and forth */
    test::frames(20);
    CHECK_EQUAL(placedAt().x, target.x);

    /* One that did not work out changes nothing. */
    place = target;
    ground = -500.0F;
    CHECK(Player::teleport({.x = 7.0F}, Arrival::OnFloor));
    test::frames(310);
    CHECK_EQUAL(placedAt().x, target.x);
    CHECK(Player::teleportBack());
    test::frames(20);
    CHECK_EQUAL(placedAt().x, before.x);
    place = before;
}

TEST(goesAlongTheGround) {
    constexpr float slope = 0.4F;
    constexpr Vec3 start = {.x = 10.0F, .z = 5.0F}; /* the middle of a person */
    static float cliff;
    cliff = 1000.0F;
    test::start();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            Vec3 from;
            std::memcpy(&from, context->args, sizeof from);
            const float height = from.x > cliff ? -80.0F : from.x * slope;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = height <= from.z ? 1 : 0;
        });
    const Vec3 up = alongGround(start, {.x = 6.0F});
    CHECK(__builtin_fabsf(up.x - 16.0F) < 0.01F);
    CHECK(__builtin_fabsf(up.z - (16.0F * slope)) < 0.01F);

    const Vec3 down = alongGround(start, {.x = -6.0F});
    CHECK(__builtin_fabsf(down.z - (4.0F * slope)) < 0.01F);

    cliff = 13.0F;
    CHECK(alongGround(start, {.x = 6.0F}).z > 4.0F); /* not to the bottom */

    const Vec3 inTheAir = alongGround({.x = 10.0F, .z = 50.0F}, {.x = 6.0F});
    CHECK_EQUAL(inTheAir.z, 50.0F);
}
