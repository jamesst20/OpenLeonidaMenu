#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "camera/camera.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

/* --- Player Camera --------------------------------------------------------------------------- */

namespace {

using FirstPersonSet = test::Recorded<menu::natives::firstPersonSet>;
using FirstPersonOn = test::Recorded<menu::natives::firstPersonOn>;
using GameCameraShown = test::Recorded<menu::natives::gameCameraShown>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Entities = test::FakeEntities<4>;

/* The camera of the game, which looks north and is widened by the menu. */
struct FakeCamera {
    using Finish = void(void *camera);

    static constexpr size_t viewField = 0x20;
    static constexpr float normalField = 50.0F;

    const void *functions;
    alignas(16) uint8_t unknown[viewField - 16];
    Vec3 right, forward, up, position;
    float unknown2[4];
    float fieldOfView;

    static void finish(void *camera) {
        auto &self = *static_cast<FakeCamera *>(camera);
        self.forward = {.y = 1.0F};
        self.position = {.x = 5.0F, .y = 5.0F, .z = 5.0F};
        self.fieldOfView = normalField;
    }

    /* As the game does in each frame. */
    void update() { static_cast<Finish *const *>(functions)[14](this); }

    [[nodiscard]] bool isNormal() const { return functions == normalTable + 2; }

    static inline Finish *normalTable[26];

    static FakeCamera &use() {
        static FakeCamera camera;
        static const FakeCamera *pointer = &camera;
        normalTable[2 + 14] = finish;
        camera.functions = normalTable + 2;
        test::put(menu::addresses::gameCamera, &pointer);
        test::put(menu::addresses::gameCameraClass, normalTable + 2);
        test::put(menu::values::gameCameraView, viewField);
        FirstPersonSet::use();
        FirstPersonOn::use();
        GameCameraShown::use();
        GameCameraShown::result = 1;
        PedVehicle::use();
        Entities::use(EntityKind::Vehicle);
        return camera;
    }
};

} // namespace

TEST(widensTheView) {
    test::start("field_of_view=150");
    FakeCamera &camera = FakeCamera::use();
    test::frame();
    CHECK(!camera.isNormal());
    camera.update();
    CHECK_EQUAL(camera.fieldOfView, 75.0F);
    CHECK_EQUAL(camera.position.y, 5.0F);
}

TEST(givesTheCameraBack) {
    test::start("field_of_view=150");
    FakeCamera &camera = FakeCamera::use();
    test::openMenu();
    CHECK(test::choose("Camera"));
    CHECK(test::choose("Field of view and first person"));
    CHECK(!camera.isNormal());
    CHECK(test::choose("Reset field of view"));
    test::frame();
    CHECK(camera.isNormal());
}

TEST(movesBackOnlyBehindVehicles) {
    test::start("driving_view=2");
    FakeCamera &camera = FakeCamera::use();
    test::frame();
    CHECK(camera.isNormal());

    PedVehicle::result = Entities::handle(0).lo;
    test::frame();
    for (int32_t i = 0; i < 200; i++) {
        camera.update();
    }
    CHECK(camera.position.y < 2.1F && camera.position.y > 1.9F);
    CHECK(camera.position.z > 5.4F);

    FirstPersonOn::result = 1;
    test::frame();
    CHECK(camera.isNormal());
}

TEST(staysInFirstPersonOnFoot) {
    constexpr int32_t enough = 20;
    test::start("first_person_on_foot=1");
    FakeCamera::use();
    test::frames(enough);
    CHECK(FirstPersonSet::count > 0);
    CHECK_EQUAL(FirstPersonSet::args[0].u, 1);

    FirstPersonOn::result = 1;
    FirstPersonSet::count = 0;
    test::frames(enough);
    CHECK_EQUAL(FirstPersonSet::count, 0);

    PedVehicle::result = Entities::handle(0).lo; /* where it was not asked for */
    test::frames(enough);
    CHECK_EQUAL(FirstPersonSet::args[0].u, 0);

    FirstPersonOn::result = 0;
    test::frames(enough);
    FirstPersonOn::result = 1; /* the player's own choice */
    FirstPersonSet::count = 0;
    test::frames(enough);
    CHECK_EQUAL(FirstPersonSet::count, 0);
}

/* --- Free, top-down and orbit camera --------------------------------------------------------- */

namespace {

using Create = test::Recorded<menu::natives::cameraCreate>;
using Destroy = test::Recorded<menu::natives::cameraDestroy>;
using Render = test::Recorded<menu::natives::cameraRender>;
using Place = test::Recorded<menu::natives::cameraSetPosition>;
using Focus = test::Recorded<natives::sceneFocus>;
using NoFocus = test::Recorded<natives::focusClear>;
using Freeze = test::Recorded<natives::entityFreeze>;

Vec3 looksAt;

void openViews() {
    looksAt = {.y = 1.0F};
    test::start();
    Create::use();
    Create::result = 9;
    Destroy::use();
    Render::use();
    Place::use();
    Focus::use();
    NoFocus::use();
    Freeze::use();
    test::put(addresses::cameraForward, &looksAt);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::putRest(needs<menu::natives::cameraActivate, menu::natives::cameraSetRotation, menu::natives::cameraAttach,
                        menu::natives::cameraLookAt, Player::teleportNeeds>);
    test::openMenu();
    CHECK(test::choose("Camera"));
    CHECK(test::choose("Free, top-down and orbit camera"));
}

} // namespace

TEST(theFreeCameraStartsAndGivesEverythingBack) {
    openViews();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Render::args[0].u, 1);
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK(Focus::count > 0);

    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK_EQUAL(Render::args[0].u, 0);
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Destroy::args[0].i, 9);
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(NoFocus::count, 1);
}

TEST(onlyOneViewIsOnAtATime) {
    openViews();
    CHECK(test::choose("Free cam (Square: land there)"));
    test::frame();
    CHECK(test::choose("Top-down cam"));
    test::frame();
    CHECK_EQUAL(Create::count, 2);
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Freeze::args[2].u, 0); /* the player can walk below it */
    resetCamera();
    test::frame();
    CHECK_EQUAL(Destroy::count, 2);
    CHECK_EQUAL(Render::args[0].u, 0);
}

TEST(turningEverythingOffAlsoEndsTheViews) {
    openViews();
    CHECK(test::choose("Orbit cam (360)"));
    test::frame();
    test::press(test::openCombo);
    test::openMenu();
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::openMenu();
    CHECK(test::choose("Turn everything off"));
    test::frame();
    CHECK_EQUAL(Destroy::count, 1);
    CHECK_EQUAL(Render::args[0].u, 0);
}
