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
    NoFocus::use();
    test::put(addresses::cameraForward, &north);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::putRest(needs<cameraNeeds, menu::natives::cameraSetRotation, menu::natives::cameraLookAt, natives::sceneFocus,
                        Player::teleportNeeds, rayNeeds>);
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
