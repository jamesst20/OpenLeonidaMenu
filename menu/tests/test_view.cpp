#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <map>

/* The camera, the picture and the map. */

using namespace ol;

/* --- Clean Picture --------------------------------------------------------------------------- */

namespace {

constexpr uint32_t borrowedChange = 0x3a41c0b1;
constexpr uint32_t noBloom = 0x45a1580f;

struct Change {
    struct Number {
        uint32_t id;
        float value;
        float unknown;
    };

    uint32_t capacity;
    uint32_t count;
    Number *numbers;
    uint8_t unknown[0x40];
    int32_t priority;
};

struct NamedChange {
    uint64_t name;
    Change *change;
};

/* The game's changes to the picture, and which of them it shows. */
struct FakePicture {
    static inline uint64_t shown;
    static inline uint8_t motionBlur[2];
    static inline Change::Number number;
    static inline Change change = {.capacity = 1, .count = 1, .numbers = &number, .unknown = {}, .priority = 12000};
    static inline NamedChange names[] = {{.name = 5, .change = nullptr},
                                         {.name = borrowedChange, .change = &change},
                                         {.name = noBloom, .change = nullptr}};
    static inline struct {
        NamedChange *names;
        uint16_t count;
    } table = {.names = names, .count = 3};
    static inline std::map<uint32_t, uint64_t> places;

    static uint64_t add(uint32_t name, bool /*again*/, float /*strength*/) {
        const uint64_t place = places.emplace(name, 1ULL << places.size()).first->second;
        shown |= place;
        return place;
    }

    static bool shows(uint32_t name) { return (shown & places[name]) != 0; }

    static void use() {
        shown = 0;
        places.clear();
        number = {.id = 833, .value = 0.0F, .unknown = 0.0F};
        change.priority = 12000;
        motionBlur[0] = motionBlur[1] = 1;
        test::put(menu::addresses::pictureChanges, &table);
        test::put(menu::addresses::pictureChangeAdd, add);
        test::put(menu::addresses::pictureChangesShown, &shown);
        test::put(menu::values::pictureVignette, 746);
        test::put(menu::values::pictureBorrowed, 833);
        test::put(menu::addresses::motionBlurOn, &motionBlur);
    }
};

void openCleanPicture() {
    FakePicture::use();
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Picture"));
}

} // namespace

TEST(takesBloomAwayAndPutsItBack) {
    test::start();
    openCleanPicture();
    test::frame();
    CHECK_EQUAL(FakePicture::shown, 0U);
    CHECK(rows::choose("No bloom"));
    test::frame();
    CHECK(FakePicture::shows(noBloom));
    CHECK(!FakePicture::shows(borrowedChange));
    CHECK(rows::choose("No bloom"));
    test::frame();
    CHECK_EQUAL(FakePicture::shown, 0U);
}

TEST(takesDepthOfFieldAwayAndPutsItBack) {
    constexpr size_t normalLevel = 0xa4 / sizeof(int32_t);
    constexpr size_t levelInUse = 0x1b8 / sizeof(int32_t);
    alignas(8) static int32_t focus[levelInUse + 1];
    static const void *const pointer = focus;
    focus[normalLevel] = focus[levelInUse] = 2;
    test::start();
    test::put(menu::addresses::depthOfField, &pointer);
    openCleanPicture();
    CHECK(rows::choose("No depth of field"));
    test::frame();
    CHECK_EQUAL(focus[levelInUse], 0);
    CHECK_EQUAL(focus[normalLevel], 2);
    CHECK(rows::choose("No depth of field"));
    test::frame();
    CHECK_EQUAL(focus[levelInUse], 2);
}

TEST(borrowsAChangeForTheVignette) {
    test::start();
    openCleanPicture();
    CHECK(rows::choose("No vignette"));
    test::frame();
    CHECK(FakePicture::shows(borrowedChange));
    CHECK_EQUAL(FakePicture::number.id, 746U);
    CHECK(FakePicture::change.priority > 13100); /* the highest of an effect */
    CHECK(FakePicture::change.priority < 14000);
    CHECK(rows::choose("No vignette"));
    test::frame();
    CHECK(!FakePicture::shows(borrowedChange));
    CHECK_EQUAL(FakePicture::number.id, 833U);
    CHECK_EQUAL(FakePicture::change.priority, 12000);
}

TEST(theWaterShowsItsColour) {
    test::start();
    FakePicture::use();
    test::put(menu::values::pictureWater, 800);
    test::openMenu();
    rows::choose("World");
    rows::choose("Water");
    CHECK(rows::select("Water colour"));
    CHECK_EQUAL(test::selectedSample(), noColor); /* Natural */
    test::press(buttons::padRight);
    CHECK_EQUAL(test::selectedSample(), noColor); /* Crystal clear */
    test::press(buttons::padRight);
    CHECK_EQUAL(test::selectedSample(), 0x66f6f3U);
}

TEST(cleansUpAfterAnEarlierMenu) {
    test::start();
    FakePicture::use();
    FakePicture::number.id = 746;
    FakePicture::change.priority = 13500;
    FakePicture::add(borrowedChange, true, 1.0F);
    FakePicture::motionBlur[0] = 0;
    test::frame();
    CHECK_EQUAL(FakePicture::shown, 0U);
    CHECK_EQUAL(FakePicture::number.id, 833U);
    CHECK_EQUAL(FakePicture::change.priority, 12000);
    CHECK_EQUAL(FakePicture::motionBlur[0], 1);
}

TEST(stopsMotionBlur) {
    test::start("no_motion_blur=1");
    FakePicture::use();
    test::frame();
    CHECK_EQUAL(FakePicture::motionBlur[0], 0);
    CHECK_EQUAL(FakePicture::motionBlur[1], 0);
}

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
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Camera"));
    CHECK(rows::choose("Camera"));
    CHECK(!camera.isNormal());
    CHECK(rows::choose("Reset field of view"));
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

/* --- Map Menu -------------------------------------------------------------------------------- */

TEST(revealsTheMapAfterYes) {
    using MapReveal = test::Recorded<menu::natives::mapReveal>;
    constexpr int32_t places = 261 * 381;
    test::start();
    MapReveal::use();
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("HUD & map"));
    CHECK(rows::choose("Reveal the whole map"));
    test::frames(5);
    CHECK(test::shows(">Reveal the whole map?<"));
    CHECK_EQUAL(MapReveal::count, 0);
    CHECK(test::choose("Yes"));
    test::frames((places / 500) + 1);
    CHECK_EQUAL(MapReveal::count, places);
    const auto last = MapReveal::argument<Vec3>(0);
    CHECK(last.x == 2600.0F && last.y == 8600.0F);
    test::frames(5);
    CHECK_EQUAL(MapReveal::count, places);
}

TEST(keepsTheMinimapZoom) {
    using MinimapZoom = test::Recorded<menu::natives::minimapZoom>;
    test::start("minimap_zoom=1");
    MinimapZoom::use();
    test::frames(100);
    CHECK(MinimapZoom::count > 1);
    CHECK_EQUAL(MinimapZoom::args[0].u, 0x3589012aU);
}

/* --- ESP Menu -------------------------------------------------------------------------------- */

namespace {

using DrawBar = test::Recorded<menu::natives::drawBar>;

/* Looks north from above the player: a metre is a hundredth of the screen. */
void screenPosition(NativeContext *context) {
    Vec3 place;
    __builtin_memcpy(&place, context->args, sizeof place);
    const float x = 0.5F + ((place.x - fake::playerPosition.x) / 100.0F);
    const float y = 0.5F - ((place.z - fake::playerPosition.z) / 100.0F);
    *static_cast<float *>(context->args[2].p) = x;
    *static_cast<float *>(context->args[3].p) = y;
    context->result[0].u = x >= 0.0F && x <= 1.0F ? 1 : 0;
}

struct Place {
    float x, y, z;
};

/* A car at some metres to the east. */
void park(int32_t slot, float east) {
    constexpr size_t kindField = 0x30;
    constexpr size_t rightField = 0x40;
    constexpr size_t forwardField = 0x50;
    constexpr size_t placeField = 0x70;
    constexpr size_t cellField = 0x7c;
    test::put(values::entityKind, kindField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    Entities::set(slot, kindField, EntityKind::Vehicle);
    Entities::set(slot, rightField, Place{.x = 1.0F, .y = 0.0F, .z = 0.0F});
    Entities::set(slot, forwardField, Place{.x = 0.0F, .y = 1.0F, .z = 0.0F});
    Entities::set(slot, placeField,
                  Place{.x = fake::playerPosition.x + east, .y = fake::playerPosition.y, .z = fake::playerPosition.z});
    Entities::set(slot, cellField, uint32_t{0});
}

} // namespace

TEST(marksTheVehiclesNearby) {
    test::start("esp_vehicles=1\nesp_range=50");
    PedVehicle::use();
    DrawBar::use();
    test::put(menu::natives::screenPosition, screenPosition);
    Entities::use(EntityKind::Vehicle);
    park(0, 20.0F);
    park(1, 200.0F);
    test::frame();
    CHECK_EQUAL(DrawBar::count, 4);
    CHECK_EQUAL(DrawBar::args[0].i, -1);
    CHECK_EQUAL(DrawBar::args[9].u, 220);
    CHECK(test::shows("20 m"));
    CHECK(!test::shows("200 m"));
}

TEST(marksNothingUnlessAsked) {
    test::start();
    DrawBar::use();
    Entities::use(EntityKind::Vehicle);
    park(0, 20.0F);
    test::frame();
    CHECK_EQUAL(DrawBar::count, 0);
}

TEST(drawsALineToAVehicle) {
    test::start("esp_vehicles=1\nesp_boxes=0\nesp_lines=3\nesp_thickness=8");
    PedVehicle::use();
    DrawBar::use();
    test::put(menu::natives::screenPosition, screenPosition);
    Entities::use(EntityKind::Vehicle);
    park(0, 0.0F); /* straight up from the bottom of the screen */
    test::frame();
    CHECK_EQUAL(DrawBar::count, 1);
    CHECK_EQUAL(DrawBar::args[1].f, 0.5F);
    CHECK(DrawBar::args[2].f > 0.7F && DrawBar::args[2].f < 0.8F);
    CHECK(DrawBar::args[4].f > 7.9F / 3840.0F && DrawBar::args[4].f < 8.1F / 3840.0F);
    CHECK(DrawBar::args[5].f > 1.56F && DrawBar::args[5].f < 1.58F);
}

TEST(drawsTheBonesOfPeople) {
    using Bone = test::Recorded<natives::entityBone>;
    constexpr int32_t bones = 14;
    constexpr size_t originField = 0xe8;
    constexpr uint32_t outInWorld = 4;
    test::start("esp_people=1\nesp_boxes=0\nesp_labels=0\nesp_skeletons=1");
    PedVehicle::use();
    DrawBar::use();
    Bone::use();
    test::Recorded<natives::entityHealth>::use();
    test::Recorded<natives::entityHealth>::result = 100;
    test::put(menu::natives::screenPosition, screenPosition);
    test::put(
        menu::natives::entityBonePosition, +[](NativeContext *context) {
            static int32_t asked;
            const Vec3 place = {.z = static_cast<float>(asked++ % 20)};
            __builtin_memcpy(context->result, &place, sizeof place);
        });
    Entities::use(EntityKind::Person);
    park(0, 20.0F);
    test::put(values::entityOrigin, originField);
    Entities::set(0, 0x30, EntityKind::Person);
    Entities::set(0, originField, outInWorld);
    test::frame();
    CHECK_EQUAL(DrawBar::count, bones);

    /* Animals have none of them. */
    Bone::result = UINT32_MAX;
    DrawBar::use();
    test::frame();
    CHECK_EQUAL(DrawBar::count, 0);
}

TEST(theVersionIsOnTheRowsOfSettingsAndAbout) {
    const std::string version = std::string("v") + ol::version::menu;
    test::start();
    test::openMenu();
    CHECK(rows::select("Settings"));
    CHECK(test::shows(version.c_str()));
    test::press(ol::buttons::cross);
    CHECK(rows::select("About"));
    CHECK(test::shows(version.c_str()));
}
