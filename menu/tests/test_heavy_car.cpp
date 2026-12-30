#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* Crashes of the player's vehicle with others. */

using namespace ol;

namespace {

using Vehicles = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using PedSeat = test::Recorded<menu::natives::pedSeat>;

constexpr size_t rightField = 0x40;
constexpr size_t forwardField = 0x50;
constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t idField = 0x9c;

constexpr int32_t own = 0;
constexpr int32_t other = 1;

constexpr Vec3 fast = {.y = 30.0F};
constexpr Vec3 afterCrash = {.y = 15.0F};

Vec3 velocities[2];
Vec3 places[2];
bool areTouching;

int32_t slotOf(const NativeContext *context) {
    return static_cast<int32_t>(context->args[0].u - Vehicles::firstHandle);
}

void place(int32_t vehicle, const Vec3 &position) {
    places[vehicle] = position;
    Vehicles::set(vehicle, placeField, position);
}

/* The other vehicle is right ahead. */
void start(const char *settings) {
    test::start(settings);
    Vehicles::use(EntityKind::Vehicle);
    PedVehicle::use();
    PedSeat::use();
    PedSeat::result = static_cast<uint64_t>(seats::driver);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityId, idField);
    test::put(
        natives::entityVelocity,
        +[](NativeContext *context) { std::memcpy(context->result, &velocities[slotOf(context)], sizeof(Vec3)); });
    test::put(
        natives::entitySetVelocity,
        +[](NativeContext *context) { std::memcpy(&velocities[slotOf(context)], &context->args[2], sizeof(Vec3)); });
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            const auto slot = static_cast<uint32_t>(slotOf(context));
            std::memcpy(context->result, slot < 2 ? &places[slot] : &fake::playerPosition, sizeof(Vec3));
        });
    test::put(
        menu::natives::entityTouching, +[](NativeContext *context) { context->result[0].u = areTouching ? 1 : 0; });
    test::put(menu::addresses::entityAttachment, +[](uint32_t /*number*/) { return uintptr_t{0}; });
    for (int32_t i = 0; i < 2; i++) {
        Vehicles::set(i, kindField, EntityKind::Vehicle);
        Vehicles::set(i, idField, i);
        velocities[i] = {};
    }
    place(own, fake::playerPosition);
    place(other, fake::playerPosition + Vec3{.y = 4.0F});
    areTouching = true;
    PedVehicle::result = Vehicles::handle(own).lo;
    velocities[own] = fast;
    test::frames(2);
}

/* Without one, only the game knows whether they touch. */
void giveSize() {
    static Vec3 archetype[5];
    archetype[3] = {.x = -1.0F, .y = -2.5F, .z = -0.7F};
    archetype[4] = {.x = 1.0F, .y = 2.5F, .z = 0.9F};
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, forwardField);
    for (int32_t i = 0; i < 2; i++) {
        Vehicles::set(i, archetypeField, &archetype[0]);
        Vehicles::set(i, rightField, Vec3{.x = 1.0F});
        Vehicles::set(i, forwardField, Vec3{.y = 1.0F});
    }
}

void crash(const Vec3 &after = afterCrash) {
    velocities[own] = after;
    test::frame();
}

bool isNear(float value, float expected) {
    return value > expected - 0.01F && value < expected + 0.01F;
}

} // namespace

/* 3 times as heavy keeps a half of what the brakes do not explain. */
TEST(drivesOnThroughACrash) {
    start("heavy_car=1\n");
    crash();
    CHECK(isNear(velocities[own].y, 22.25F));
    CHECK(isNear(velocities[own].z, 0.0F));
    CHECK(isNear(velocities[other].y, 7.25F));
    CHECK(velocities[other].z > 0.0F);
}

TEST(drivesOnThroughACrashInSmallSteps) {
    start("heavy_car=3\n");
    test::frames(80); /* the menu remembers for a while whom an earlier test pushed */
    for (int32_t i = 1; i <= 4; i++) {
        crash(velocities[own] - Vec3{.y = 1.0F});
    }
    CHECK(velocities[own].y > 27.0F);
    CHECK(velocities[other].y > 1.0F);
}

TEST(drivesOnWhenTheTouchIsSeenLater) {
    start("heavy_car=1\n");
    test::frames(80);
    areTouching = false;
    crash();
    test::frames(2);
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
    areTouching = true;
    test::frame();
    CHECK(isNear(velocities[own].y, 21.5F));
    test::frames(20);
    CHECK(isNear(velocities[own].y, 21.5F)); /* only once */
}

TEST(forgetsACrashWithoutOthers) {
    start("heavy_car=3\n");
    test::frames(80);
    areTouching = false;
    crash();
    test::frames(12);
    areTouching = true;
    test::frames(12);
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
    CHECK_EQUAL(velocities[other].y, 0.0F);
}

TEST(pushesOneThatWasThrownOffAlready) {
    start("heavy_car=3\n");
    test::frames(80);
    giveSize();
    areTouching = false;
    place(other, fake::playerPosition + Vec3{.y = 6.0F});
    crash();
    CHECK_EQUAL(velocities[other].y, 0.0F);
    test::frames(12);

    velocities[own] = fast;
    test::frame();
    place(other, fake::playerPosition + Vec3{.x = 1.5F, .y = 5.3F});
    crash();
    CHECK(velocities[other].y > 0.0F);
    CHECK(velocities[own].y > afterCrash.y);
}

TEST(crashesAsAlwaysWhenItIsOff) {
    start("");
    crash();
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
    CHECK_EQUAL(velocities[other].y, 0.0F);
}

TEST(stopsAtAWall) {
    start("heavy_car=3\n");
    areTouching = false;
    crash();
    CHECK_EQUAL(velocities[own].y, afterCrash.y);

    start("heavy_car=3\n");
    place(other, fake::playerPosition - Vec3{.y = 4.0F}); /* it touches from behind */
    crash();
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
}

TEST(stopsWhenTheOtherOneIsAgainstAWall) {
    start("heavy_car=3\n");
    test::frames(80); /* the menu remembers for a while whom an earlier test pushed */
    for (int32_t i = 0; i < 6; i++) {
        crash({});
        CHECK(velocities[own].y > 0.0F);
        velocities[own] = fast;
        test::frame();
    }
    crash({});
    CHECK_EQUAL(velocities[own].y, 0.0F);
}

TEST(brakesAsAlwaysNextToOthers) {
    start("heavy_car=3\n");
    for (int32_t i = 1; i <= 20; i++) {
        crash(fast - Vec3{.y = 0.4F * static_cast<float>(i)});
    }
    CHECK(isNear(velocities[own].y, 22.0F));
    CHECK_EQUAL(velocities[other].y, 0.0F);
}

TEST(passengersDoNotPushOthers) {
    start("heavy_car=3\n");
    PedSeat::result = 0;
    test::frames(2);
    crash();
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
}

TEST(doesNotPushItsTrailer) {
    alignas(8) static uint8_t gear[0x130];
    alignas(8) static uint8_t hitch[0x200];
    const uint8_t *const hitchPointer = hitch;
    start("heavy_car=3\n");
    const uintptr_t trailer = Vehicles::object(other);
    gear[0x121] = 1;
    std::memcpy(gear + 0x88, &hitchPointer, sizeof hitchPointer);
    std::memcpy(hitch + 0x108, &trailer, sizeof trailer);
    test::put(
        menu::addresses::vehicleTowing,
        +[](uint32_t number) { return number == own ? reinterpret_cast<uintptr_t>(gear) : 0; });
    crash();
    CHECK_EQUAL(velocities[own].y, afterCrash.y);
    CHECK_EQUAL(velocities[other].y, 0.0F);
}
