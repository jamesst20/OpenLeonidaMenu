#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <array>
#include <cstring>

/* The page with the kinds of objects around the player. */

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;
using DrawBar = test::Recorded<menu::natives::drawBar>;
using Objects = test::FakeEntities<4>;

constexpr uint64_t cone = 0x3505fbfe0f42198f;
constexpr uint64_t unknown = 0x1234;
constexpr Vec3 north = {.y = 1.0F};
constexpr uint64_t barrier = hashOf("prop_am_barrier_plastic_01c");

constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t rightField = 0x40;
constexpr size_t forwardField = 0x50;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;

/* What the game knows about a model. */
struct Archetype {
    uint64_t model;
    uint8_t unknown[0x28];
    Vec3 min;
    Vec3 max;
    uint32_t drawable;
};

static_assert(offsetof(Archetype, min) == 0x30, "archetypes must match the game");

struct Drawable {
    const char *name;
};

struct Fragment {
    uint64_t unknown;
    const Drawable *drawable;
};

constexpr uint32_t inDrawables = 3U << 22U;
constexpr uint32_t inFragments = 5U << 22U;

std::array<Archetype, 4> archetypes;
std::array<const void *, 4> drawables;
std::array<const void *, 4> fragments;
const void *drawableList = drawables.data();
const void *fragmentList = fragments.data();
std::array<int32_t, 4> deleted;
int32_t attached; /* the slot of the one that somebody holds */
constexpr size_t numberField = 0x9c;
uint8_t attachment[0x150];

struct Position {
    float x, y, z;
};

/* East of the player, who is in the first cell. */
void put(int32_t slot, uint64_t model, float east) {
    Archetype &archetype = archetypes.at(static_cast<size_t>(slot));
    archetype = {.model = model,
                 .unknown = {},
                 .min = {.x = -1.0F, .y = -1.0F, .z = -1.0F},
                 .max = {.x = 1.0F, .y = 1.0F, .z = 1.0F},
                 .drawable = 0};
    Objects::set(slot, archetypeField, &archetype);
    Objects::set(slot, rightField, Position{.x = 1.0F, .y = 0.0F, .z = 0.0F});
    Objects::set(slot, forwardField, Position{.x = 0.0F, .y = 1.0F, .z = 0.0F});
    Objects::set(slot, numberField, slot);
    Objects::set(slot, kindField, EntityKind::Object);
    Objects::set(
        slot, placeField,
        Position{.x = fake::playerPosition.x + east, .y = fake::playerPosition.y, .z = fake::playerPosition.z});
}

/* Looks north from above the player: a metre is a hundredth of the screen. */
void screenPosition(NativeContext *context) {
    Vec3 place;
    std::memcpy(&place, context->args, sizeof place);
    const float x = 0.5F + ((place.x - fake::playerPosition.x) / 100.0F);
    const float y = 0.5F - ((place.z - fake::playerPosition.z) / 100.0F);
    *static_cast<float *>(context->args[2].p) = x;
    *static_cast<float *>(context->args[3].p) = y;
    context->result[0].u = x >= 0.0F && x <= 1.0F ? 1 : 0;
}

void openPage() {
    test::start();
    Objects::use(EntityKind::Object);
    Place::use();
    DrawBar::use();
    drawables = {};
    fragments = {};
    test::put(menu::natives::screenPosition, screenPosition);
    test::put(menu::addresses::drawables, &drawableList);
    test::put(menu::addresses::fragments, &fragmentList);
    test::put(menu::values::archetypeDrawable, offsetof(Archetype, drawable));
    test::put(menu::values::fragmentDrawable, offsetof(Fragment, drawable));
    test::put(menu::values::drawableName, offsetof(Drawable, name));
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, forwardField);
    deleted = {};
    attached = -1;
    attachment[0x14c] = 1;
    test::put(values::entityId, numberField);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, 0);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(
        addresses::entityDelete, +[](uintptr_t object) {
            for (int32_t slot = 0; slot < static_cast<int32_t>(deleted.size()); slot++) {
                deleted.at(static_cast<size_t>(slot)) += Objects::object(slot) == object ? 1 : 0;
            }
        });
    test::put(
        menu::addresses::entityAttachment, +[](uint32_t number) {
            return static_cast<int32_t>(number) == attached ? reinterpret_cast<uintptr_t>(attachment) : 0;
        });
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 42.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::putRest(needs<nearbyNeeds, Entity::removeNeeds, Player::teleportNeeds, propNeeds>);
    put(0, unknown, 9.0F);
    put(1, cone, 20.0F);
    put(2, cone, 5.0F);
    put(3, unknown, 500.0F);
    test::openMenu();
    CHECK(rows::choose("Objects & effects"));
}

} // namespace

TEST(listsTheKindsOfObjectsAroundThePlayer) {
    openPage();
    CHECK(rows::choose("Copy an object from here"));
    CHECK(test::shows("Traffic cone x2"));
    CHECK(test::shows("Go there (5 m)"));
    CHECK(test::shows("Go there (9 m)"));
    CHECK(!test::shows("Go there (20 m)"));
    CHECK(!test::shows("Go there (500 m)"));
}

TEST(goesBesideTheNearestObjectOfAKind) {
    openPage();
    CHECK(rows::choose("Copy an object from here"));
    CHECK(rows::choose("Traffic cone x2"));
    test::frames(20);
    const Vec3 end = Place::argument<Vec3>(2);
    CHECK_EQUAL(end.x, fake::playerPosition.x + 3.5F);
    CHECK_EQUAL(end.z, fake::playerPosition.z + 1.0F);
}

TEST(deletesOneOrAllOfAKind) {
    openPage();
    CHECK(rows::choose("Copy an object from here"));
    CHECK(rows::select("Traffic cone x2"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK(test::shows("Delete the nearest"));
    test::press(buttons::cross);
    CHECK((deleted == std::array{0, 0, 1, 0}));
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK((deleted == std::array{0, 1, 2, 0}));
}

TEST(leavesWhatSomeoneHoldsAlone) {
    openPage();
    attached = 2;
    CHECK(rows::choose("Copy an object from here"));
    CHECK(test::shows("Traffic cone"));
    CHECK(test::shows("Go there (20 m)"));
    put(1, unknown, 20.0F);
    CHECK(rows::choose("Traffic cone"));
    CHECK(test::game.message == "There is none of these left nearby.");
    CHECK(rows::choose("Look again"));
    CHECK(!test::shows("Traffic cone"));
}

TEST(namesObjectsAsTheirModel) {
    static const Drawable drawable = {.name = "prop_am_barrier_plastic_01c.#dr"};
    static const Fragment fragment = {.unknown = 0, .drawable = &drawable};
    openPage();
    put(0, barrier, 9.0F);
    archetypes[0].drawable = inDrawables | 2U;
    drawables[2] = &drawable;
    CHECK(rows::choose("Copy an object from here"));
    CHECK(test::shows("Barrier plastic 01c"));
    archetypes[0].drawable = inFragments | 1U;
    fragments[1] = &fragment;
    drawables[2] = nullptr;
    CHECK(rows::choose("Look again"));
    CHECK(test::shows("Barrier plastic 01c"));
}

TEST(keepsTheNumberOfAModelWithoutItsName) {
    static const Drawable another = {.name = "prop_am_bench_01a.#dr"};
    openPage();
    put(0, barrier, 9.0F);
    archetypes[0].drawable = inDrawables | 2U;
    drawables[2] = &another;
    CHECK(rows::choose("Copy an object from here"));
    CHECK(!test::shows("Bench 01a"));
    drawables[2] = reinterpret_cast<const void *>(uintptr_t{0x28fda}); /* the number of the next free place */
    CHECK(rows::choose("Look again"));
    CHECK(!test::shows("Bench 01a"));
}

TEST(marksTheObjectsOfTheSelectedRow) {
    openPage();
    CHECK(rows::choose("Copy an object from here"));
    CHECK(rows::select("Look again"));
    test::frame();
    DrawBar::use();
    test::frame();
    CHECK_EQUAL(DrawBar::count, 0);
    CHECK(rows::select("Traffic cone x2"));
    test::frame();
    DrawBar::use();
    test::frame();
    CHECK_EQUAL(DrawBar::count, 8);
    CHECK(test::shows("5 m"));
    test::press(buttons::circle);
    test::frame();
    DrawBar::use();
    test::frame();
    CHECK_EQUAL(DrawBar::count, 0);
}

TEST(pointsToAnObjectThatIsNotInThePicture) {
    openPage();
    test::put(menu::natives::screenPosition, +[](NativeContext *context) { context->result[0].u = 0; });
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(addresses::cameraForward, &north);
    CHECK(rows::choose("Copy an object from here"));
    CHECK(rows::select("Traffic cone x2"));
    test::frames(2);
    CHECK(test::shows("5 m &gt;"));
    CHECK_EQUAL(DrawBar::count, 0);
}
