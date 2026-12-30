#include "check.hpp"
#include "core/view.hpp"
#include "fake_arrows.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cmath>
#include <map>
#include <string>
#include <vector>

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
    float gameField; /* what the game wants to show */

    static void finish(void *camera) {
        auto &self = *static_cast<FakeCamera *>(camera);
        self.forward = {.y = 1.0F};
        self.position = {.x = 5.0F, .y = 5.0F, .z = 5.0F};
        self.fieldOfView = self.gameField;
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
        camera.gameField = normalField;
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

TEST(leavesTheViewThroughAScopeAlone) {
    constexpr float scope = 18.0F;
    for (const char *const percent : {"field_of_view=60", "field_of_view=200"}) {
        test::start(percent);
        FakeCamera &camera = FakeCamera::use();
        camera.gameField = scope;
        test::frame();
        camera.update();
        CHECK_EQUAL(camera.fieldOfView, scope);
    }
}

TEST(theViewDoesNotJumpWhenAScopeGoesUp) {
    test::start("field_of_view=200");
    FakeCamera &camera = FakeCamera::use();
    test::frame();
    float before = 0.0F;
    for (camera.gameField = 10.0F; camera.gameField < 50.0F; camera.gameField += 0.5F) {
        camera.update();
        CHECK(camera.fieldOfView > before);
        CHECK(before == 0.0F || camera.fieldOfView - before < 3.0F);
        before = camera.fieldOfView;
    }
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

/* --- The health of people --- */

namespace {

struct Bar {
    float left, top, right, bottom; /* on the stage */
    uint32_t color;

    [[nodiscard]] float width() const { return right - left; }
    [[nodiscard]] float height() const { return bottom - top; }
    [[nodiscard]] float middle() const { return (left + right) * 0.5F; }
};

std::vector<Bar> bars;
float metre;        /* of the height of the screen */
float middleOfView; /* metres above the middle of the person */
Vec3 headBone;      /* metres from the middle of the person */

constexpr float aboveBone = 0.24F; /* metres to the top of the head */

void keepBar(NativeContext *context) {
    const NativeSlot *const args = context->args;
    const float x = args[1].f * stageWidth;
    const float y = args[2].f * stageHeight;
    const float width = args[3].f * stageWidth;
    const float height = args[4].f * stageHeight;
    bars.push_back({.left = x - (width * 0.5F),
                    .top = y - (height * 0.5F),
                    .right = x + (width * 0.5F),
                    .bottom = y + (height * 0.5F),
                    .color = static_cast<uint32_t>((args[6].u << 16U) | (args[7].u << 8U) | args[8].u)});
}

void screenPositionInMetres(NativeContext *context) {
    Vec3 place;
    __builtin_memcpy(&place, context->args, sizeof place);
    const float x = 0.5F + ((place.x - fake::playerPosition.x) * metre);
    const float y = 0.5F - ((place.z - fake::playerPosition.z - middleOfView) * metre);
    *static_cast<float *>(context->args[2].p) = x;
    *static_cast<float *>(context->args[3].p) = y;
    context->result[0].u = x >= 0.0F && x <= 1.0F && y >= 0.0F && y <= 1.0F ? 1 : 0;
}

/* What is drawn for one person right in front of the camera. */
struct Scene {
    std::string settings;
    float metre = 0.1F;
    int32_t health = 200;
    Vec3 bone = {.z = 0.66F}; /* of the head, for a person who stands */
    bool hasBone = true;
    float middleOfView = 0.0F;
};

void look(const Scene &scene) {
    using Health = test::Recorded<natives::entityHealth>;
    using MaxHealth = test::Recorded<natives::pedMaxHealth>;
    using Bone = test::Recorded<natives::entityBone>;
    constexpr size_t originField = 0xe8;
    constexpr uint32_t outInWorld = 4;
    test::start(("esp_people=1\nesp_dead=1\nesp_labels=0\n" + scene.settings).c_str());
    metre = scene.metre;
    middleOfView = scene.middleOfView;
    headBone = scene.bone;
    PedVehicle::use();
    Health::use();
    Health::result = static_cast<uint64_t>(scene.health);
    MaxHealth::use();
    MaxHealth::result = 200;
    Bone::use();
    Bone::result = scene.hasBone ? 0 : UINT32_MAX;
    test::put(menu::natives::drawBar, keepBar);
    test::put(menu::natives::screenPosition, screenPositionInMetres);
    test::put(
        menu::natives::entityBonePosition,
        +[](NativeContext *context) { __builtin_memcpy(context->result, &headBone, sizeof headBone); });
    Entities::use(EntityKind::Person);
    park(0, 0.0F);
    test::put(values::entityOrigin, originField);
    Entities::set(0, 0x30, EntityKind::Person);
    Entities::set(0, originField, outInWorld);
    bars.clear();
    test::frame();
}

void look(const std::string &settings, float sizeOfMetre, int32_t health = 200) {
    look({.settings = settings, .metre = sizeOfMetre, .health = health});
}

constexpr float usualMetre = 0.1F;
constexpr const char *onlyHealth = "esp_health=1\nesp_boxes=0";

/* On the stage, for metres above the middle of the person. */
float placeOf(float height) {
    return (0.5F - ((height - middleOfView) * metre)) * stageHeight;
}

float topOfBox() {
    return placeOf(0.9F);
}

float topOfHead() {
    return placeOf(headBone.z + aboveBone);
}

/* The back of the bar for health, which is drawn last together with its filled part. */
Bar meterBack() {
    CHECK(bars.size() >= 2);
    return bars.size() >= 2 ? bars[bars.size() - 2] : Bar{};
}

/* The tip of the arrow that points at the person, on the stage. */
float tipOfArrow() {
    FakeArrows::use();
    showArrow(Entities::entity(0));
    CHECK_EQUAL(FakeArrows::shown.size(), 1U);
    const FakeArrows::Shown arrow = FakeArrows::shown.front();
    return placeOf(arrow.place.z - arrow.size - fake::playerPosition.z);
}

bool isAbout(float value, float wanted) {
    return std::fabs(value - wanted) < 0.1F;
}

} // namespace

TEST(theHealthIsAboveTheHead) {
    look(onlyHealth, usualMetre);
    CHECK_EQUAL(bars.size(), 2U);
    const Bar back = meterBack();
    CHECK(isAbout(back.middle(), stageWidth * 0.5F));
    CHECK(back.width() > 5.0F * back.height());
    CHECK(back.bottom < topOfBox());
    CHECK(topOfBox() - back.bottom < 20.0F);
}

TEST(theBarForHealthFollowsTheDistanceWithinLimits) {
    look(onlyHealth, 0.001F);
    const float farthest = meterBack().width();
    look(onlyHealth, 0.005F);
    CHECK(isAbout(meterBack().width(), farthest));
    look(onlyHealth, 0.08F);
    const float between = meterBack().width();
    look(onlyHealth, 0.3F);
    const float close = meterBack().width();
    look(onlyHealth, 0.5F);
    CHECK(isAbout(meterBack().width(), close));
    CHECK(farthest >= 40.0F && farthest < between && between < close && close <= 240.0F);
}

TEST(theBarForHealthFillsFromTheLeft) {
    constexpr uint32_t green = 0x40E060;
    constexpr uint32_t yellow = 0xFFD040;
    constexpr uint32_t red = 0xFF4040;
    look(onlyHealth, usualMetre, 200);
    CHECK_EQUAL(bars.size(), 2U); /* also with full health */
    const Bar full = bars.back();
    const Bar back = meterBack();
    CHECK_EQUAL(full.color, green);
    CHECK(isAbout(full.left - back.left, back.right - full.right));
    CHECK(full.top > back.top && full.bottom < back.bottom);

    look(onlyHealth, usualMetre, 100);
    CHECK_EQUAL(bars.back().color, yellow);
    CHECK(isAbout(bars.back().left, full.left));
    CHECK(isAbout(bars.back().width(), full.width() * 0.5F));

    look(onlyHealth, usualMetre, 20);
    CHECK_EQUAL(bars.back().color, red);
    CHECK(isAbout(bars.back().left, full.left));
    CHECK(isAbout(bars.back().width(), full.width() * 0.1F));

    look(onlyHealth, usualMetre, 400);
    CHECK(isAbout(bars.back().width(), full.width()));
}

TEST(theBarOfTheDeadIsEmpty) {
    look(onlyHealth, usualMetre, 0);
    CHECK_EQUAL(bars.size(), 1U);
    CHECK(bars.front().bottom < topOfBox());
}

TEST(theHealthDoesNotTouchTheNameOrTheBox) {
    look("esp_health=1\nesp_boxes=1\nesp_labels=1\nesp_thickness=16", usualMetre);
    const Bar back = meterBack();
    CHECK_EQUAL(bars.size(), 6U);
    for (size_t i = 0; i < 4; i++) {
        CHECK(bars[i].top > back.bottom);
    }
    CHECK_EQUAL(currentOverlay().count, 1);
    CHECK(currentOverlay().lines[0].box.y > back.bottom);
}

TEST(theHealthIsAboveTheCircleAroundTheHead) {
    constexpr size_t sides = 12;
    look("esp_health=1\nesp_boxes=0\nesp_heads=1\nesp_thickness=16", usualMetre);
    CHECK_EQUAL(bars.size(), sides + 2);
    CHECK(meterBack().bottom < topOfHead() - 8.0F); /* half of the line */
}

TEST(aLineFromTheTopEndsAboveTheHealth) {
    look("esp_health=1\nesp_boxes=0\nesp_lines=1", usualMetre);
    CHECK_EQUAL(bars.size(), 3U);
    /* The game turns it later, so it is still as long as it is wide. */
    const float end = bars.front().width() / stageWidth * stageHeight;
    CHECK(isAbout(end, meterBack().top));
}

TEST(theArrowIsAboveTheHealth) {
    for (const float size : {0.0035F, 0.01F, 0.05F, usualMetre, 0.3F}) {
        look(onlyHealth, size);
        CHECK(tipOfArrow() < meterBack().top);
        CHECK(meterBack().top - tipOfArrow() < 20.0F);
    }
    look("esp_health=0\nesp_boxes=0\nesp_heads=1", usualMetre);
    CHECK(tipOfArrow() < topOfBox());
}

TEST(theArrowComesDownWithoutTheHealth) {
    look(onlyHealth, usualMetre);
    const float above = tipOfArrow();
    look("esp_health=0\nesp_boxes=0", usualMetre);
    CHECK(tipOfArrow() > above);
}

TEST(theHealthNeedsOnlyTheHeadInThePicture) {
    constexpr size_t sides = 12;
    constexpr float closeUp = 0.6F;
    look({.settings = "esp_health=1\nesp_boxes=1\nesp_heads=1\nesp_labels=1\nesp_lines=1",
          .metre = closeUp,
          .middleOfView = 0.6F});
    CHECK(placeOf(-1.0F) > stageHeight);
    CHECK_EQUAL(bars.size(), sides + 2); /* no box and no line */
    CHECK_EQUAL(currentOverlay().count, 0);
    CHECK(meterBack().bottom < topOfHead());
    CHECK(topOfHead() - meterBack().bottom < 20.0F);
    CHECK(meterBack().width() <= 240.0F);
    CHECK(tipOfArrow() < meterBack().top);
}

TEST(thereIsNoHealthForAHeadOutsideThePicture) {
    for (const bool hasBone : {true, false}) {
        look({.settings = "esp_health=1\nesp_boxes=0\nesp_heads=1",
              .metre = 0.6F,
              .hasBone = hasBone,
              .middleOfView = -0.6F});
        CHECK(topOfHead() < 0.0F);
        CHECK(bars.empty());
    }
}

TEST(theHealthOfALyingPersonIsAtTheirHead) {
    constexpr Vec3 lying = {.x = 0.6F, .z = 0.1F};
    look({.settings = onlyHealth, .bone = lying});
    CHECK_EQUAL(bars.size(), 2U);
    const Bar back = meterBack();
    CHECK(isAbout(back.middle(), (0.5F + (lying.x * usualMetre)) * stageWidth));
    CHECK(back.bottom < topOfHead() && topOfHead() - back.bottom < 20.0F);
    CHECK(back.top > topOfBox());
    CHECK(tipOfArrow() < back.top);
    CHECK(back.top - tipOfArrow() < 20.0F);
    const float width = back.width();
    look(onlyHealth, usualMetre);
    CHECK(isAbout(width, meterBack().width()));
}

TEST(theHealthIsAsHighWithoutABoneAsForAPersonWhoStands) {
    look(onlyHealth, usualMetre);
    const Bar withBone = meterBack();
    look({.settings = "esp_health=1\nesp_boxes=0\nesp_heads=1", .hasBone = false});
    CHECK_EQUAL(bars.size(), 2U); /* no circle */
    CHECK(isAbout(meterBack().top, withBone.top));
    CHECK(isAbout(meterBack().bottom, withBone.bottom));
    CHECK(isAbout(meterBack().width(), withBone.width()));
    CHECK(tipOfArrow() < meterBack().top);

    /* Also where the game's functions for bones are not known. */
    look(onlyHealth, usualMetre);
    test::remove(natives::entityBone);
    bars.clear();
    test::frame();
    CHECK_EQUAL(bars.size(), 2U);
    CHECK(isAbout(meterBack().top, withBone.top));
}

TEST(theHealthIsNeverAcrossTheUpperSideOfTheBox) {
    constexpr float line = 16.0F;
    for (float height = 0.4F; height < 1.0F; height += 0.01F) {
        look({.settings = "esp_health=1\nesp_boxes=1\nesp_thickness=16", .bone = {.z = height}});
        const Bar back = meterBack();
        CHECK(back.bottom < topOfBox() || back.top > topOfBox() + line);
        CHECK(back.bottom < topOfHead());
    }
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
