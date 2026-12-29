#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_marks.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Enter = test::Recorded<natives::pedIntoVehicle>;
using Place = test::Recorded<natives::entitySetPosition>;
using Cars = test::FakeEntities<3>;

constexpr size_t placeField = 0x70;
constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t seatsField = 0x84;
constexpr size_t layoutField = 0x10;
constexpr size_t layoutSeats = 0x8;

alignas(8) uint8_t riders[0x100];
alignas(8) uint8_t layout[0x10];
alignas(8) uint8_t data[0x40];
alignas(8) uint8_t archetypes[3][0x80];

Vec3 north(float distance) {
    return fake::playerPosition + Vec3{.y = distance};
}

void putCar(int32_t slot, const Vec3 &place, VehicleKind kind) {
    const VehicleModel model = vehiclesOf(kind)[0].model;
    const void *archetype = archetypes[slot];
    std::memcpy(archetypes[slot] + modelField, &model, sizeof model);
    Cars::set(slot, fake::kindField, EntityKind::Vehicle);
    Cars::set(slot, placeField, place);
    Cars::set(slot, archetypeField, archetype);
}

void openPage() {
    test::start();
    Enter::use();
    Place::use();
    FakeMarks::use();
    Cars::use(EntityKind::Vehicle);
    std::memset(riders, 0xff, sizeof riders);
    const void *itsLayout = layout;
    std::memcpy(data + layoutField, &itsLayout, sizeof itsLayout);
    layout[layoutSeats] = 4;
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, 0x7c);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(values::vehicleSeats, seatsField);
    test::put(values::vehicleLayout, layoutField);
    test::put(values::layoutSeats, layoutSeats);
    test::put(addresses::vehicleRiders, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(riders); });
    test::put(addresses::vehicleData, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(data); });
    test::put(natives::surfaceHeight, +[](NativeContext *context) { context->result[0].u = 1; });
    test::putRest(needs<Player::teleportNeeds, Person::enterNeeds>);
    test::openMenu();
    CHECK(test::choose("Teleport Menu"));
}

} // namespace

TEST(entersTheNearestVehicleOfAType) {
    openPage();
    putCar(0, north(5.0F), VehicleKind::Super);
    putCar(1, north(50.0F), VehicleKind::Boat);
    CHECK(test::choose("Teleport to vehicles"));
    CHECK(test::choose("Nearest vehicle"));
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(0).lo);
    CHECK(test::select("Nearest: type"));
    for (int32_t i = 0; i < vehicleKinds && !test::shows("Boat"); i++) {
        test::press(buttons::padRight);
    }
    CHECK(test::choose("Nearest vehicle"));
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(1).lo);
}

TEST(goesToAPersonalVehicleAndGetsInOnceItIsThere) {
    openPage();
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    CHECK(test::choose("Teleport to vehicles"));
    CHECK(test::shows("1: 2000 m"));
    CHECK(test::choose("Personal vehicle"));
    test::frames(20);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Enter::count, 0);
    putCar(2, north(2001.0F), VehicleKind::Sedan);
    test::frames(5);
    CHECK_EQUAL(Enter::count, 1);
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(2).lo);
}

TEST(saysWhenThereIsNoPersonalVehicle) {
    openPage();
    CHECK(test::choose("Teleport to vehicles"));
    CHECK(test::choose("Personal vehicle"));
    CHECK(test::game.message.find("no personal vehicle") != std::string::npos);
}
