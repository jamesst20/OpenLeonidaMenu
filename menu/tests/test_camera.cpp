#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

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
using NoFocus = test::Recorded<natives::focusClear>;

constexpr int32_t frozen = 2; /* the argument after the two parts of the player */

Vec3 north;

/* The camera behind the player. The game walks them by where it looks. */
struct GameCamera {
    static constexpr size_t viewField = 0x40;

    uint8_t before[viewField];
    Vec3 right;
    Vec3 forward;

    void turn(float degrees) { forward = {.x = -ol::sin(degrees * degree), .y = ol::cos(degrees * degree)}; }
};
GameCamera gameCamera;
const GameCamera *gameCameraPointer;

void openViews() {
    north = {.y = 1.0F};
    test::start();
    Create::use();
    Destroy::use();
    Render::use();
    Attach::use();
    Freeze::use();
    NoFocus::use();
    test::put(addresses::cameraForward, &north);
    gameCamera.turn(0.0F);
    gameCameraPointer = &gameCamera;
    test::put(menu::addresses::gameCamera, &gameCameraPointer);
    test::put(menu::values::gameCameraView, GameCamera::viewField);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::putRest(needs<cameraNeeds, menu::natives::cameraSetRotation, menu::natives::cameraLookAt, natives::sceneFocus,
                        Player::teleportNeeds, rayNeeds>);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Camera"));
    CHECK(rows::choose("Camera"));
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
    CHECK(rows::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Render::args[0].u, 1);
    CHECK_EQUAL(Freeze::args[frozen].u, 1);
    CHECK(rows::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
    CHECK_EQUAL(NoFocus::count, 1);
}

TEST(aLoadingScreenEndsTheFreeCamera) {
    openViews();
    CHECK(rows::choose("Free cam (Square: land there)"));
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
    CHECK(rows::choose("Top-down cam"));
    test::frames(100);
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Destroy::count, 0);
    load();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
}

TEST(theViewFromAboveTurnsWithTheCameraOfTheGame) {
    using Rotation = test::Recorded<menu::natives::cameraSetRotation>;
    constexpr float nearly = 0.02F;
    const auto isAt = [](float degrees) {
        const float away = Rotation::argument<Vec3>(1).z - (degrees * degree); /* after the number of the camera */
        return ol::cos(away) > 1.0F - (nearly * nearly);
    };
    openViews();
    Rotation::use();
    north = {.x = 1.0F}; /* the player looks to the east */
    gameCamera.turn(-90.0F);
    CHECK(rows::choose("Top-down cam"));
    CHECK(isAt(-90.0F)); /* at once */
    for (const float heading : {-90.0F, 0.0F, 170.0F, -170.0F}) {
        gameCamera.turn(heading);
        test::frames(60);
        CHECK(isAt(heading));
    }
    gameCamera.turn(-160.0F);
    test::frame();
    CHECK(!isAt(-160.0F)); /* not all of it in one frame */
    test::frames(60);
    CHECK(isAt(-160.0F));

    gameCamera.forward = {.z = -1.0F}; /* straight down is no way */
    test::frames(10);
    CHECK(isAt(-160.0F));
    gameCameraPointer = nullptr;
    test::frames(10);
    CHECK(isAt(-160.0F));
    CHECK(rows::choose("Top-down cam"));
    test::frame();
}

TEST(theViewFromAboveDoesNotTurnByItself) {
    openViews();
    CHECK(rows::choose("Top-down cam"));
    bool isAwake = false;
    for (int32_t i = 0; i < 600; i++) {
        test::frame();
        CHECK_EQUAL(test::game.seenStick.x, 0);
        isAwake = isAwake || test::game.seenStick.y != 0;
    }
    CHECK(isAwake); /* or the game shows its idle camera */
    CHECK(rows::choose("Top-down cam"));
    test::frame();
}

TEST(saysWhenTheGameGivesNoCamera) {
    for (const char *view : {"Free cam (Square: land there)", "Top-down cam"}) {
        openViews();
        Create::result = static_cast<uint32_t>(-1);
        CHECK(rows::choose(view));
        test::frames(10);
        CHECK_EQUAL(Create::count, 1); /* not again in every frame */
        CHECK_EQUAL(Render::count, 0);
        CHECK_EQUAL(Attach::count, 0);
        CHECK_EQUAL(Freeze::count, 0);
        CHECK_EQUAL(test::game.message, "The game has no camera for this right now.");
    }
}
