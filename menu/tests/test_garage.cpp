#include "check.hpp"
#include "fake_car.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <string>

/* Vehicles that the player keeps with their parts. */

using namespace ol;

namespace {

using ModelRequest = test::Recorded<natives::modelRequest>;
using ModelLoaded = test::Recorded<natives::modelLoaded>;
using ModelRelease = test::Recorded<natives::modelRelease>;
using IntoVehicle = test::Recorded<natives::pedIntoVehicle>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Keep = test::Recorded<natives::entityKeep>;
using KeepEngine = test::Recorded<natives::vehicleKeepEngine>;
using StartEngine = test::Recorded<natives::vehicleStartEngine>;
using OnGround = test::Recorded<natives::vehicleOnGround>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using LastVehicle = test::Recorded<natives::lastVehicle>;
using Vehicles = test::FakeEntities<2>;

constexpr int32_t queued = 5;
constexpr int32_t spawned = 1; /* the slot of the new vehicle */

constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t idField = 0x9c;
constexpr size_t modelField = 0x60;

alignas(8) uint8_t archetype[0x80];
int32_t requests;
uint64_t requested;
Vec3 requestedPlace;

int32_t create(const void *options, const void * /*extras*/, int32_t *answer) {
    requests++;
    constexpr size_t placeField = 0x20;
    std::memcpy(&requested, options, sizeof requested);
    std::memcpy(&requestedPlace, static_cast<const uint8_t *>(options) + placeField, sizeof requestedPlace);
    std::memcpy(archetype + modelField, options, sizeof requested);
    *answer = queued;
    return 9;
}

void putVehicle(int32_t slot, uint32_t id) {
    const void *const type = archetype;
    Vehicles::set(slot, archetypeField, type);
    Vehicles::set(slot, kindField, EntityKind::Vehicle);
    Vehicles::set(slot, idField, id);
}

void openVehicles(const char *settings = nullptr) {
    test::start(settings);
    ModelRequest::use();
    ModelLoaded::use();
    ModelRelease::use();
    IntoVehicle::use();
    PedVehicle::use();
    Keep::use();
    KeepEngine::use();
    StartEngine::use();
    OnGround::use();
    SetVelocity::use();
    LastVehicle::use();
    Vehicles::use(EntityKind::Vehicle);
    test::put(addresses::vehicleCreate, create);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityKind, kindField);
    test::put(values::entityForward, 0x50);
    test::put(values::entityId, idField);
    test::put(values::archetypeModel, modelField);
    ModelLoaded::result = 1;
    requests = 0;
    putVehicle(0, 100); /* another one is there already */
    test::openMenu();
    CHECK(test::choose("Vehicles"));
}

/* The game takes some frames to make it. */
void waitForVehicle(uint32_t id) {
    test::frames(5);
    putVehicle(spawned, id);
    test::frames(3);
}

} // namespace

TEST(savesTheCarWithItsParts) {
    test::start();
    FakeCar::use({{.id = 10, .slot = PartSlot::Engine}, {.id = 20, .slot = PartSlot::Spoiler}}, {10, 20});
    test::openMenu();
    CHECK(test::choose("Vehicles"));
    CHECK(test::choose("Garage"));
    CHECK(test::shows("Empty"));
    CHECK(test::choose("Save current car here"));
    CHECK_EQUAL(test::game.help, "Vehicle saved.");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage0=000007000000" /* the model */ "00000a00000k\n") != std::string::npos);
    CHECK(test::game.saved.find("garage1=\n") != std::string::npos);
}

TEST(spawnsASavedCar) {
    openVehicles("garage_bank=2\ngarage_slot=3\ngarage12=000005000001\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(test::choose("Garage"));
    CHECK(test::choose("Spawn saved car"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);

    CHECK(test::choose("Clear this slot"));
    CHECK(test::choose("Spawn saved car"));
    CHECK_EQUAL(test::game.help, "This slot is empty.");
    CHECK_EQUAL(requests, 1);
}
