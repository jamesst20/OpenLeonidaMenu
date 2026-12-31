#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/standstill.hpp"
#include "misc/idle_camera.hpp"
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
using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Move = test::Recorded<natives::entityMove>;
using Cars = test::FakeEntities<1>;

constexpr int32_t handleParts = 2; /* an entity is the first two arguments */
constexpr int32_t frozen = handleParts;
constexpr float carSpeed = 40.0F;

Vec3 place; /* of the car */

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
                        Player::teleportNeeds, rayNeeds, Standstill::needed>);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Camera"));
    CHECK(rows::choose("Camera"));
}

/* It drives to the north. */
void getIntoCar(VehicleModel model = VehicleModel::Banshee) {
    constexpr size_t archetypeField = 0x20;
    constexpr size_t modelField = 0x10;
    static uint64_t archetype[4];
    openViews();
    Cars::use(EntityKind::Vehicle);
    archetype[modelField / sizeof(uint64_t)] = static_cast<uint64_t>(model);
    Cars::set(0, archetypeField, &archetype[0]);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    place = fake::playerPosition;
    const auto answerPlace = [](NativeContext *context) { std::memcpy(context->result, &place, sizeof place); };
    test::put(natives::entityPosition, +answerPlace);
    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            const Handle car = Cars::handle(0);
            std::memcpy(context->result, &car, sizeof car);
        });
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            constexpr Vec3 velocity = {.y = carSpeed};
            std::memcpy(context->result, &velocity, sizeof velocity);
        });
    SetVelocity::use();
    Move::use();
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
    CHECK(rows::choose("Free camera"));
    test::frame();
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Render::args[0].u, 1);
    CHECK_EQUAL(Freeze::args[frozen].u, 1);
    CHECK(rows::choose("Free camera"));
    test::frame();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
    CHECK_EQUAL(NoFocus::count, 1);
}

TEST(thePlayerDoesNotFollowTheFreeCamera) {
    using Place = test::Recorded<menu::natives::cameraSetPosition>;
    constexpr uint32_t steering = buttons::l1 | buttons::r1 | buttons::l3 | buttons::cross | buttons::triangle;
    openViews();
    Place::use();
    CHECK(rows::choose("Free camera"));
    test::press(test::openCombo);
    const float before = Place::argument<Vec3>(1).y;
    test::game.leftStick = {.y = -127};
    for (int32_t i = 0; i < 10; i++) {
        CHECK_EQUAL(test::frame(steering) & steering, steering);
        CHECK_EQUAL(test::game.seenLeftStick.y, 0);
    }
    CHECK(Place::argument<Vec3>(1).y > before);
    CHECK_EQUAL(Freeze::args[frozen].u, 1);

    test::game.leftStick = {};
    test::frame();
    test::openMenu();
    CHECK(rows::choose("Free camera"));
    test::game.leftStick = {.y = -127};
    test::frames(2);
    CHECK_EQUAL(test::game.seenLeftStick.y, -127);
    CHECK_EQUAL(test::frame(buttons::l1) & buttons::l1, 0);
    test::game.leftStick = {};
}

TEST(theFreeCameraStopsAVehicleForAWhile) {
    getIntoCar();
    CHECK(rows::choose("Free camera"));
    test::frames(3);
    CHECK_EQUAL(Freeze::count, 0); /* does nothing with a driver */
    CHECK_EQUAL(SetVelocity::argument<Vec3>(handleParts).y, 0.0F);
    CHECK_EQUAL(Move::count, 0);
    place.y += 0.3F;
    test::frame();
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::argument<Vec3>(handleParts).y, fake::playerPosition.y);

    CHECK(rows::choose("Free camera"));
    test::frame();
    CHECK_EQUAL(SetVelocity::argument<Vec3>(handleParts).y, carSpeed);
    const int32_t calls = SetVelocity::count;
    test::frames(3);
    CHECK_EQUAL(SetVelocity::count, calls);
}

TEST(aVehicleDoesNotGoOnAfterLoading) {
    getIntoCar();
    CHECK(rows::choose("Free camera"));
    test::frames(3);
    load();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(SetVelocity::argument<Vec3>(handleParts).y, 0.0F);
}

TEST(theFreeCameraLetsTrainsGo) {
    getIntoCar(VehicleModel::Freight86);
    CHECK(rows::choose("Free camera"));
    test::frames(3);
    CHECK(rows::choose("Free camera"));
    test::frame();
    CHECK_EQUAL(SetVelocity::count, 0);
    CHECK_EQUAL(Move::count, 0);
}

TEST(aLoadingScreenEndsTheFreeCamera) {
    openViews();
    CHECK(rows::choose("Free camera"));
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

TEST(theFreeCameraEndsWhenTheMenuLeaves) {
    openViews();
    CHECK(rows::choose("Free camera"));
    test::frame();
    test::game.leftStick = {.y = -127};
    test::game.host.shared->leave.isAsked = 1;
    test::frames(120);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Freeze::args[frozen].u, 0);
    CHECK_EQUAL(test::game.seenLeftStick.y, -127);
    test::game.leftStick = {};
}

TEST(aLoadingScreenEndsTheViewFromAbove) {
    openViews();
    CHECK(rows::choose("Top-down camera"));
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
    CHECK(rows::choose("Top-down camera"));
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
    CHECK(rows::choose("Top-down camera"));
    test::frame();
}

/* The byte that lets the game show its idle camera. */
struct IdleCamera {
    static inline uint8_t isAllowed;

    static void use() {
        isAllowed = 1;
        test::put(menu::addresses::idleCameraAllowed, &isAllowed);
    }
};

TEST(noIdleCameraWhileTheSwitchIsOn) {
    test::start();
    IdleCamera::use();
    test::frames(2);
    CHECK_EQUAL(IdleCamera::isAllowed, 1);
    noIdleCamera = true;
    test::frames(2);
    CHECK_EQUAL(IdleCamera::isAllowed, 0);
    noIdleCamera = false;
    test::frames(2);
    CHECK_EQUAL(IdleCamera::isAllowed, 1);
}

TEST(theIdleCameraComesBackAfterAReload) {
    test::start();
    IdleCamera::use();
    IdleCamera::isAllowed = 0; /* the build before this one left it off */
    test::frames(2);
    CHECK_EQUAL(IdleCamera::isAllowed, 1);
}

TEST(noIdleCameraInTheOtherViews) {
    for (const char *view : {"Free camera", "Top-down camera"}) {
        openViews();
        IdleCamera::use();
        CHECK(rows::choose(view));
        for (int32_t i = 0; i < 600; i++) {
            test::frame();
            CHECK_EQUAL(test::game.seenStick.x, 0); /* and the view does not turn by itself */
        }
        CHECK_EQUAL(IdleCamera::isAllowed, 0);
        CHECK(rows::choose(view));
        test::frames(2);
        CHECK_EQUAL(IdleCamera::isAllowed, 1);
    }
}

TEST(saysWhenTheGameGivesNoCamera) {
    for (const char *view : {"Free camera", "Top-down camera"}) {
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
