#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

/* The Handling page, with two cars that have their own numbers. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using TopSpeed = test::Recorded<menu::natives::vehicleTopSpeed>;

constexpr size_t idField = 0x9c;
constexpr size_t axleNumbers = 0xd;
constexpr size_t grip = 0x24 / sizeof(float); /* in the numbers of an axle */

/* Only what stands for the kind of section, since the menu compares nothing but the address. */
int wheelsKind;
int otherKind;

struct WheelSection {
    const void *kind = &wheelsKind;
    float steering = 0.5F;
    float steeringInverse = 2.0F;
    float numbers[0x7a] = {};
    const void *axles = nullptr;
    uint16_t axleCount = 0;
};

static_assert(offsetof(WheelSection, axles) == 0x1f8);

struct Handling {
    uint8_t unknown[0x24] = {};
    uint32_t count = 1;
    const void *sections = nullptr;
};

struct Car {
    float axles[2][axleNumbers] = {};
    WheelSection wheels;
    const void *sections[1] = {&wheels};
    Handling handling;
};

Car cars[2];

void drive(int32_t car) {
    PedVehicle::result = Cars::handle(car).lo;
    test::frames(20);
}

void openHandling() {
    test::start();
    PedVehicle::use();
    TopSpeed::use();
    Cars::use(EntityKind::Vehicle);
    test::put(values::entityId, idField);
    test::put(menu::addresses::handlingWheels, &wheelsKind);
    test::put(menu::addresses::handlingEngine, &otherKind);
    test::put(menu::addresses::handlingBody, &otherKind);
    test::put(
        menu::addresses::vehicleHandling,
        +[](uint32_t number) { return reinterpret_cast<uintptr_t>(&cars[number].handling); });
    for (uint32_t i = 0; i < 2; i++) {
        Car &car = cars[i];
        car.wheels = {};
        car.wheels.numbers[0] = static_cast<float>(i + 1);
        car.wheels.axles = static_cast<const void *>(car.axles);
        car.wheels.axleCount = 2;
        car.handling.sections = static_cast<const void *>(car.sections);
        car.axles[0][grip] = static_cast<float>(i + 1);
        car.axles[1][grip] = static_cast<float>(i + 1);
        Cars::set(static_cast<int32_t>(i), idField, i);
    }
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Handling & speed"));
    drive(0);
}

} // namespace

TEST(turnsTheWheelsFurther) {
    openHandling();
    rows::select("Steering angle");
    for (int32_t i = 0; i < 10; i++) {
        test::press(buttons::padRight);
    }
    test::frames(20);
    CHECK_EQUAL(cars[0].wheels.steering, 0.75F);
    CHECK_EQUAL(cars[0].wheels.steeringInverse, 1.0F / 0.75F);

    drive(1);
    CHECK_EQUAL(cars[0].wheels.steering, 0.5F);
    CHECK_EQUAL(cars[0].wheels.steeringInverse, 2.0F);
    CHECK_EQUAL(cars[1].wheels.steering, 0.75F);
    CHECK(rows::choose("Reset handling"));
    test::frames(20);
    CHECK_EQUAL(cars[1].wheels.steering, 0.5F);
}

/* The next build would take the changed numbers for the normal ones. */
TEST(leavesTheCarAsItWas) {
    openHandling();
    rows::select("Grip");
    test::press(buttons::padRight);
    test::frames(20);
    CHECK(cars[0].axles[0][grip] > 1.0F);
    for (const Feature *feature : menuDefinition.features) {
        if (feature->stop) {
            feature->stop();
        }
    }
    test::frames(20);
    CHECK_EQUAL(cars[0].axles[0][grip], 1.0F);
}

TEST(changesTheTopSpeedAndBack) {
    openHandling();
    rows::select("Top speed");
    test::press(buttons::padRight);
    test::frames(20);
    CHECK_EQUAL(TopSpeed::args[2].f, 10.0F);
    CHECK(rows::choose("Reset handling"));
    test::frames(20);
    CHECK_EQUAL(TopSpeed::args[2].f, 0.0F);
}

TEST(copiesTheHandlingOfAnotherCar) {
    openHandling();
    CHECK(rows::choose("Use copied handling"));
    CHECK(test::game.message.find("first") != std::string::npos);
    rows::select("Grip");
    test::press(buttons::padRight);
    test::frames(20);
    CHECK(rows::choose("Copy this vehicle's handling"));
    drive(1);
    CHECK(rows::choose("Use copied handling"));
    test::frames(20);
    CHECK_EQUAL(cars[1].wheels.numbers[0], 1.0F);
    CHECK_EQUAL(cars[1].axles[1][grip], 1.1F); /* the slider is on top of the copy, and not in it */

    CHECK(rows::choose("Use copied handling"));
    CHECK(rows::choose("Reset handling"));
    test::frames(20);
    CHECK_EQUAL(cars[1].wheels.numbers[0], 2.0F);
    CHECK_EQUAL(cars[1].axles[1][grip], 2.0F);
    CHECK_EQUAL(cars[0].axles[0][grip], 1.0F);
}
