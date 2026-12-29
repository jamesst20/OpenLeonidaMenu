#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "misc/misc.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* The other views on the player. */

using namespace ol;

namespace {

using Create = test::Recorded<menu::natives::cameraCreate>;
using Destroy = test::Recorded<menu::natives::cameraDestroy>;
using Render = test::Recorded<menu::natives::cameraRender>;
using Attach = test::Recorded<menu::natives::cameraAttach>;
using Freeze = test::Recorded<natives::entityFreeze>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using NoFocus = test::Recorded<natives::focusClear>;

constexpr int32_t frozen = 2; /* the argument after the two parts of the player */

Vec3 north;

void openViews() {
    north = {.y = 1.0F};
    test::start();
    Create::use();
    Destroy::use();
    Render::use();
    Attach::use();
    Freeze::use();
    PedVehicle::use();
    NoFocus::use();
    test::put(addresses::cameraForward, &north);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::putRest(needs<cameraNeeds, menu::natives::cameraSetRotation, menu::natives::cameraLookAt, natives::sceneFocus,
                        natives::entityHeight, Entity::velocityNeeds, Player::teleportNeeds, rayNeeds>);
    test::openMenu();
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("View & Camera"));
    CHECK(test::choose("Camera"));
}

void load() {
    constexpr int32_t untilPlay = 60;
    test::game.loading = 1;
    test::frames(3);
    test::game.loading = 0;
    test::frames(untilPlay);
}

} // namespace

TEST(theFreeCameraGivesEverythingBack) {
    openViews();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Render::args[0].u, 1);
    CHECK_EQUAL(Freeze::args[frozen].u, 1);
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
    CHECK_EQUAL(NoFocus::count, 1);
}

TEST(aLoadingScreenEndsTheFreeCamera) {
    openViews();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    test::game.loading = 1;
    test::frames(3);
    CHECK_EQUAL(Destroy::count, 0); /* there may be no script now */
    load();
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
    CHECK_EQUAL(NoFocus::count, 1);
}

TEST(aLoadingScreenEndsTheViewFromAbove) {
    openViews();
    CHECK(test::choose("Top-down cam"));
    test::frames(100);
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Destroy::count, 0);
    load();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
}

TEST(saysWhenTheGameGivesNoCamera) {
    for (const char *view : {"Free cam (Square: land there)", "Top-down cam"}) {
        openViews();
        Create::result = static_cast<uint32_t>(-1);
        CHECK(test::choose(view));
        test::frames(10);
        CHECK_EQUAL(Create::count, 1); /* not again in every frame */
        CHECK_EQUAL(Render::count, 0);
        CHECK_EQUAL(Attach::count, 0);
        CHECK_EQUAL(Freeze::count, 0);
        CHECK_EQUAL(test::game.help, "The game has no camera for this right now.");
    }
}

TEST(theGameDoesNotSeeWhatFliesTheFreeCamera) {
    constexpr uint32_t some = buttons::l1 | buttons::r2 | buttons::cross | buttons::triangle | buttons::padUp;
    openViews();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::press(test::openCombo); /* closes the menu */
    test::game.leftStick = {.x = 100, .y = -90};
    test::frames(2);
    CHECK_EQUAL(test::frame(some) & some, some);
    CHECK_EQUAL(test::game.seenLeftStick.x, 0);
    CHECK_EQUAL(test::game.seenLeftStick.y, 0);
    test::frame();
    CHECK_EQUAL(test::frame(buttons::options) & buttons::options, 0U); /* the pause menu */

    test::game.leftStick = {}; /* all of it comes back */
    test::openMenu();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::press(test::openCombo);
    test::game.leftStick = {.x = 100, .y = -90};
    test::frames(2);
    CHECK_EQUAL(test::frame(some) & some, 0U);
    CHECK_EQUAL(test::game.seenLeftStick.x, 100);
    CHECK_EQUAL(test::game.seenLeftStick.y, -90);
}

TEST(theViewFromAboveLeavesTheControllerToThePlayer) {
    openViews();
    CHECK(test::choose("Top-down cam"));
    test::press(test::openCombo);
    test::game.leftStick = {.x = 100};
    test::frames(2);
    CHECK_EQUAL(test::frame(buttons::r2 | buttons::cross), 0U);
    CHECK_EQUAL(test::game.seenLeftStick.x, 100);
}

TEST(theVehicleStaysBelowTheFreeCamera) {
    constexpr uint32_t vehicle = 0x4321;
    openViews();
    PedVehicle::result = vehicle;
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Freeze::args[0].u, vehicle);
    CHECK_EQUAL(Freeze::args[frozen].u, 1);
    PedVehicle::result = 0; /* somebody pulled the player out */
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Freeze::args[0].u, vehicle);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
}

TEST(aPlaneFliesOnAfterTheFreeCamera) {
    using Velocity = test::Recorded<natives::entitySetVelocity>;
    static float height;
    static const Vec3 speed = {.x = 60.0F, .y = 5.0F};
    for (const float above : {100.0F, 1.0F}) {
        openViews();
        height = above;
        Velocity::use();
        PedVehicle::result = 0x4321;
        test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
        test::put(
            natives::entityVelocity,
            +[](NativeContext *context) { std::memcpy(context->result, &speed, sizeof speed); });
        CHECK(test::choose("Free cam (Square: land there)"));
        test::frame();
        CHECK_EQUAL(Velocity::count, 0);
        CHECK(test::choose("Free cam (Square: land there)"));
        test::frame();
        CHECK_EQUAL(Velocity::count, above > 5.0F ? 1 : 0);
        if (above > 5.0F) {
            CHECK_EQUAL(Velocity::args[2].f, speed.x);
        }
    }
}
