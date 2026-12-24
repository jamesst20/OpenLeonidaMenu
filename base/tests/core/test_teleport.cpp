#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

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
    test::frames(200);
    CHECK_EQUAL(Place::count, 1);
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
