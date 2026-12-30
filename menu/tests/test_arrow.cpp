#include "check.hpp"
#include "fake_arrows.hpp"
#include "fake_entities.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cmath>
#include <cstring>

/* The arrows above people, vehicles and objects. */

using namespace ol;

namespace {

using Entities = test::FakeEntities<2>;

constexpr int32_t first = 0;
constexpr int32_t second = 1;

constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t rightField = 0x40;
constexpr size_t forwardField = 0x50;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;

constexpr float normalSize = 0.45F;

struct Axis {
    float x, y, z;
};

/* What the game knows about a model. */
struct Archetype {
    uint8_t unknown[0x30];
    Vec3 min;
    Vec3 max;
};

constexpr Archetype personModel = {
    .unknown = {}, .min = {.x = -0.3F, .y = -0.2F, .z = -1.0F}, .max = {.x = 0.3F, .y = 0.2F, .z = 0.9F}};
constexpr Archetype carModel = {
    .unknown = {}, .min = {.x = -1.0F, .y = -2.5F, .z = -0.6F}, .max = {.x = 1.0F, .y = 2.5F, .z = 1.2F}};

Handle seatedIn; /* the vehicle of everybody */

Entity put(int32_t slot, EntityKind kind, const Archetype &model, float east) {
    Entities::set(slot, archetypeField, &model);
    Entities::set(slot, kindField, kind);
    Entities::set(slot, rightField, Axis{.x = 1.0F, .y = 0.0F, .z = 0.0F});
    Entities::set(slot, forwardField, Axis{.x = 0.0F, .y = 1.0F, .z = 0.0F});
    Entities::set(slot, placeField,
                  Axis{.x = fake::playerPosition.x + east, .y = fake::playerPosition.y, .z = fake::playerPosition.z});
    return Entities::entity(slot);
}

void start() {
    test::start();
    Entities::use(EntityKind::Person);
    FakeArrows::use();
    seatedIn = {};
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityKind, kindField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(
        natives::pedVehicle, +[](NativeContext *context) { std::memcpy(context->result, &seatedIn, sizeof seatedIn); });
}

FakeArrows::Shown arrowOf(const Entity &entity) {
    FakeArrows::shown.clear();
    showArrow(entity);
    CHECK_EQUAL(FakeArrows::shown.size(), 1U);
    return FakeArrows::shown.empty() ? FakeArrows::Shown{} : FakeArrows::shown.front();
}

/* How far its tip is above the middle of the player. */
float heightOf(const FakeArrows::Shown &arrow) {
    return arrow.place.z - arrow.size - fake::playerPosition.z;
}

bool isNear(float value, float wanted) {
    return std::fabs(value - wanted) < 0.01F;
}

} // namespace

TEST(anArrowIsAboveThePerson) {
    start();
    const FakeArrows::Shown arrow = arrowOf(put(first, EntityKind::Person, personModel, 5.0F));
    CHECK(isNear(heightOf(arrow), 0.9F));
    CHECK(isNear(arrow.place.x, fake::playerPosition.x + 5.0F));
    CHECK(isNear(arrow.size, normalSize));
}

TEST(theArrowOfALyingPersonIsLower) {
    start();
    const Entity person = put(first, EntityKind::Person, personModel, 5.0F);
    Entities::set(first, forwardField, Axis{.x = 0.0F, .y = 0.0F, .z = 1.0F});
    CHECK(isNear(heightOf(arrowOf(person)), 0.2F));
}

TEST(theArrowOfADriverIsAboveTheRoof) {
    start();
    const Entity person = put(first, EntityKind::Person, personModel, 5.0F);
    seatedIn = put(second, EntityKind::Vehicle, carModel, 5.5F).handle();
    const FakeArrows::Shown arrow = arrowOf(person);
    CHECK(isNear(heightOf(arrow), 1.2F));
    CHECK(isNear(arrow.place.x, fake::playerPosition.x + 5.0F));
}

TEST(theArrowIsAboveACarOnItsRoof) {
    start();
    const Entity car = put(first, EntityKind::Vehicle, carModel, 5.0F);
    Entities::set(first, rightField, Axis{.x = -1.0F, .y = 0.0F, .z = 0.0F});
    CHECK(isNear(heightOf(arrowOf(car)), 0.6F));
}

TEST(aFarArrowIsLarger) {
    start();
    CHECK(isNear(arrowOf(put(first, EntityKind::Person, personModel, 100.0F)).size, 4.0F * normalSize));
}

TEST(theChosenOnesHaveTheColorOfTheTheme) {
    start();
    const Entity person = put(first, EntityKind::Person, personModel, 5.0F);
    CHECK_EQUAL(arrowOf(person).color, colorOf(config.theme, ColoredPart::Controls));
    FakeArrows::shown.clear();
    showArrow(person, Arrow::Other);
    CHECK_EQUAL(FakeArrows::shown.front().color, 0xFFFFFFU);
}

TEST(nobodyHasNoArrow) {
    start();
    FakeArrows::shown.clear();
    showArrow({});
    CHECK(FakeArrows::shown.empty());
}
