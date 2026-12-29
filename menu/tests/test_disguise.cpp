#include "check.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/control_abi.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* The player's vehicle as an object. */

using namespace ol;

namespace {

using ModelLoaded = test::Recorded<natives::modelLoaded>;
using Visible = test::Recorded<natives::entityVisible>;
using Attach = test::Recorded<menu::natives::entityAttach>;
using Detach = test::Recorded<menu::natives::entityDetach>;
using Things = test::FakeEntities<3>;

constexpr int32_t car = 0;
constexpr int32_t object = 1;
constexpr int32_t rider = 2;

constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t idField = 0x9c;
constexpr size_t boundsField = 0x30; /* of a model */
constexpr size_t modelField = 0x60;
constexpr size_t modelInProp = 0x60; /* in the options for a new one */
constexpr size_t placeInProp = 0x40;

constexpr uint64_t sofa = 0x2c89e0d0dc2be180;

alignas(8) uint8_t archetypes[2][0x80];
std::array<uint32_t, 16> seats;
Handle driven;
int32_t made;
int32_t nextId = 100; /* the menu remembers those of earlier tests */
int32_t objectsDeleted;
uintptr_t shown;
const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
const void *queuePointer = objectQueue;

void setBounds(int32_t slot, const Vec3 &least, const Vec3 &most) {
    const Vec3 bounds[] = {least, most};
    std::memcpy(archetypes[slot] + boundsField, bounds, sizeof bounds);
    Things::set(slot, archetypeField, static_cast<const uint8_t *>(archetypes[slot]));
}

int32_t createObject(uintptr_t /*queue*/, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    std::array<float, 3> place;
    std::memcpy(place.data(), options + placeInProp, sizeof place);
    std::memcpy(archetypes[object] + modelField, options + modelInProp, sizeof(uint64_t));
    setBounds(object, {.x = -1.0F, .y = -1.0F, .z = 0.0F}, {.x = 1.0F, .y = 0.0F, .z = 1.0F});
    Things::set(object, kindField, EntityKind::Object);
    Things::set(object, placeField, place);
    Things::set(object, idField, nextId++);
    made++;
    return 0;
}

void answerVehicle(NativeContext *context) {
    std::memcpy(context->result, &driven, sizeof driven);
}

/* In a car, with the page of the vehicles open. */
void openVehicles() {
    test::start();
    ModelLoaded::use();
    Visible::use();
    Attach::use();
    Detach::use();
    Things::use(EntityKind::Object);
    auto *const lists = reinterpret_cast<const void **>(addresses::entityLists.get());
    lists[static_cast<int32_t>(EntityKind::Person)] = lists[static_cast<int32_t>(EntityKind::Object)];
    test::put(natives::pedVehicle, answerVehicle);
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectQueue, &queuePointer);
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { objectsDeleted++; });
    test::put(addresses::vehicleRiders, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(seats.data()); });
    test::put(
        addresses::vehicleData, +[](uint32_t /*number*/) {
            static const uint8_t layout = 4; /* seats */
            static const void *const data[] = {&layout, nullptr};
            return reinterpret_cast<uintptr_t>(data);
        });
    test::put(
        menu::addresses::entityShow,
        +[](uintptr_t person, menu::abi::Who /*who*/, bool /*on*/, bool /*attached*/) { shown = person; });
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityKind, kindField);
    test::put(values::entityForward, fake::forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityId, idField);
    test::put(values::archetypeModel, modelField);
    test::put(values::vehicleLayout, 0);
    test::put(values::layoutSeats, 0);
    test::put(values::vehicleSeats, 0);
    test::putRest(needs<vehicleNeeds, propNeeds, Entity::removeNeeds, Vehicle::seatNeeds, menu::natives::entityHold,
                        menu::natives::entityCollision>);
    ModelLoaded::result = 1;
    seats.fill(0x1ffff);
    seats[0] = 0x540000 | rider;
    Things::set(rider, kindField, EntityKind::Person);
    Things::set(car, kindField, EntityKind::Vehicle);
    setBounds(car, {.x = -1.0F, .y = -2.0F, .z = -0.5F}, {.x = 1.0F, .y = 4.0F, .z = 1.0F});
    driven = Things::handle(car);
    made = 0;
    objectsDeleted = 0;
    shown = 0;
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::select("Disguise my vehicle"));
}

void drive(const Handle &vehicle) {
    constexpr int32_t enoughFrames = 10;
    driven = vehicle;
    test::frames(enoughFrames);
}

/* Between the car and what was attached to it last. */
Vec3 offset() {
    constexpr int32_t place = 5;
    return Attach::argument<Vec3>(place);
}

Vec3 turn() {
    constexpr int32_t place = 7;
    return Attach::argument<Vec3>(place);
}

/* The switch that hid or showed something last. */
bool lastVisible(int32_t slot, bool on) {
    return Visible::args[0].u == Things::handle(slot).lo && Visible::args[2].u == (on ? 1U : 0U);
}

void endDisguise() {
    CHECK(rows::select("Disguise my vehicle"));
    test::press(buttons::padLeft);
    test::frames(1);
}

} // namespace

TEST(disguisesTheVehicle) {
    openVehicles();
    test::press(buttons::padRight);
    drive(driven);
    CHECK_EQUAL(made, 1);
    CHECK_EQUAL(*reinterpret_cast<const uint64_t *>(archetypes[object] + modelField), sofa);
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Attach::args[0].u, Things::handle(object).lo);
    CHECK_EQUAL(Attach::args[2].u, Things::handle(car).lo);
    /* Turned around, the middle of the sofa is half a metre ahead, and its seat another half. */
    CHECK_EQUAL(offset().y, -1.0F);
    CHECK_EQUAL(turn().z, 180.0F);
    CHECK_EQUAL(offset().z, -0.5F); /* on the ground */
    CHECK_EQUAL(Visible::count, 2);
    CHECK(lastVisible(object, true));
    CHECK_EQUAL(shown, Things::object(rider));

    endDisguise();
    CHECK_EQUAL(objectsDeleted, 1);
    CHECK_EQUAL(Visible::count, 3);
    CHECK(lastVisible(car, true));
    drive(driven);
    CHECK_EQUAL(made, 1);
}

TEST(turnsAWheelTheWayItRolls) {
    constexpr int32_t giantTyre = 23;
    constexpr uint64_t model = 0xeb20ccf9e20a45e8;
    openVehicles();
    for (int32_t i = 0; i < giantTyre; i++) {
        test::press(buttons::padRight);
    }
    drive(driven);
    CHECK_EQUAL(*reinterpret_cast<const uint64_t *>(archetypes[object] + modelField), model);
    CHECK_EQUAL(turn().z, 90.0F);
    CHECK_EQUAL(offset().x, -0.5F); /* its middle is half a metre to the right after the turn */
    CHECK_EQUAL(offset().y, 0.0F);
    for (int32_t i = 0; i < giantTyre; i++) {
        test::press(buttons::padLeft);
    }
    test::frames(1);
}

TEST(movesTheDisguise) {
    openVehicles();
    test::press(buttons::padRight);
    drive(driven);
    CHECK(rows::select("Disguise height (cm)"));
    test::press(buttons::padRight);
    test::frames(1);
    CHECK_EQUAL(Detach::count, 1);
    CHECK_EQUAL(Attach::count, 2);
    CHECK(offset().z > -0.41F && offset().z < -0.39F);
    test::press(buttons::padLeft);
    endDisguise();
}

TEST(givesTheVehicleBackWhenThePlayerGetsOut) {
    openVehicles();
    test::press(buttons::padRight);
    drive(driven);
    drive({});
    CHECK_EQUAL(objectsDeleted, 1);
    CHECK(lastVisible(car, true));
    CHECK_EQUAL(made, 1);
    drive(Things::handle(car));
    CHECK_EQUAL(made, 2);
    CHECK_EQUAL(Attach::count, 2);
    endDisguise();
}

TEST(dropsADisguiseThatComesTooLate) {
    openVehicles();
    ModelLoaded::result = 0;
    test::press(buttons::padRight);
    drive(driven);
    CHECK_EQUAL(made, 0);
    drive({});
    ModelLoaded::result = 1;
    drive({});
    CHECK_EQUAL(made, 1);
    CHECK_EQUAL(objectsDeleted, 1);
    CHECK_EQUAL(Attach::count, 0);
    endDisguise();
}
