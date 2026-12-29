#include "check.hpp"
#include "common/sound_volume.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* The saucer around a hidden helicopter. */

using namespace ol;

namespace {

using ModelLoaded = test::Recorded<natives::modelLoaded>;
using IntoVehicle = test::Recorded<natives::pedIntoVehicle>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Visible = test::Recorded<natives::entityVisible>;
using Attach = test::Recorded<menu::natives::entityAttach>;
using Things = test::FakeEntities<2>;

constexpr int32_t helicopter = 0;
constexpr int32_t saucer = 1;
constexpr int32_t queued = 5;

constexpr size_t archetypeField = 0x20;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t idField = 0x9c;
constexpr size_t modelField = 0x60;
constexpr size_t modelInProp = 0x60; /* in the options for a new one */
constexpr size_t placeInProp = 0x40;

alignas(8) uint8_t archetypes[2][0x80];
int32_t vehiclesDeleted;
int32_t objectsDeleted;
const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
const void *queuePointer = objectQueue;

void appear(int32_t slot, EntityKind kind, const void *model) {
    const void *const archetype = archetypes[slot];
    std::memcpy(archetypes[slot] + modelField, model, sizeof(uint64_t));
    Things::set(slot, archetypeField, archetype);
    Things::set(slot, fake::kindField, kind);
    Things::set(slot, idField, 100 + slot);
}

int32_t createVehicle(const detail::VehicleOptions *options, const void * /*extras*/, detail::VehicleAnswer *answer) {
    appear(helicopter, EntityKind::Vehicle, options);
    *answer = static_cast<detail::VehicleAnswer>(queued);
    return 9;
}

int32_t createObject(uintptr_t /*queue*/, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    float place[3];
    std::memcpy(place, options + placeInProp, sizeof place);
    appear(saucer, EntityKind::Object, options + modelInProp);
    Things::set(saucer, placeField, place);
    return 0;
}

void openVehicles() {
    test::start();
    ModelLoaded::use();
    IntoVehicle::use();
    PedVehicle::use();
    Visible::use();
    Attach::use();
    Things::use(EntityKind::Vehicle);
    auto *const lists = reinterpret_cast<const void **>(addresses::entityLists.get());
    lists[static_cast<int32_t>(EntityKind::Object)] = lists[static_cast<int32_t>(EntityKind::Vehicle)];
    test::put(addresses::vehicleCreate, createVehicle);
    test::put(addresses::vehicleRiders, +[](uint32_t) -> uintptr_t { return 0; });
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectQueue, &queuePointer);
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
    test::put(addresses::vehicleDelete, +[](uintptr_t /*object*/) { vehiclesDeleted++; });
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { objectsDeleted++; });
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityForward, fake::forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityId, idField);
    test::put(values::archetypeModel, modelField);
    test::putRest(needs<vehicleNeeds, propNeeds, Vehicle::seatNeeds, menu::natives::entityHold,
                        menu::natives::entityCollision, menu::natives::entityDetach, menu::addresses::entityShow>);
    ModelLoaded::result = 1;
    vehiclesDeleted = 0;
    objectsDeleted = 0;
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
}

} // namespace

TEST(fliesAUfo) {
    constexpr int32_t enoughFrames = 30;
    openVehicles();
    CHECK(rows::choose("Fly a UFO"));
    test::frames(enoughFrames);
    CHECK_EQUAL(IntoVehicle::count, 1);
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Attach::args[0].u, Things::handle(saucer).lo);
    CHECK_EQUAL(Attach::args[2].u, Things::handle(helicopter).lo);
    CHECK_EQUAL(Visible::count, 2); /* hides the helicopter, then shows what hangs on it */
    CHECK_EQUAL(Visible::args[0].u, Things::handle(saucer).lo);
    CHECK_EQUAL(Visible::args[2].u, 1);

    CHECK(rows::choose("Fly a UFO"));
    CHECK_EQUAL(objectsDeleted, 1);
    CHECK_EQUAL(Visible::args[0].u, Things::handle(helicopter).lo); /* seen again, for when it stays */
    CHECK_EQUAL(Visible::args[2].u, 1);
    CHECK_EQUAL(vehiclesDeleted, 1);
    test::frames(enoughFrames);
    CHECK_EQUAL(Attach::count, 1);
}

TEST(putsTheUfoAroundTheHelicopterOfThePlayer) {
    constexpr int32_t enoughFrames = 30;
    constexpr auto model = VehicleModel::Buzzard;
    openVehicles();
    appear(helicopter, EntityKind::Vehicle, &model);
    PedVehicle::result = Things::handle(helicopter).lo;
    CHECK(rows::choose("Fly a UFO"));
    test::frames(enoughFrames);
    CHECK_EQUAL(IntoVehicle::count, 0); /* no other one came */
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Attach::args[2].u, Things::handle(helicopter).lo);

    CHECK(rows::choose("Fly a UFO"));
    CHECK_EQUAL(objectsDeleted, 1);
    CHECK_EQUAL(vehiclesDeleted, 0);
    PedVehicle::result = 0;
}

TEST(silencesTheHelicopterInTheUfo) {
    constexpr int32_t enoughFrames = 30;
    static menu::detail::SoundControl controls[2];
    static int32_t added;
    static int32_t removed;
    static int32_t manager;
    static void *pointer = &manager;
    added = 0;
    removed = 0;
    controls[0].volume = 1.0F;
    controls[1].volume = 1.0F;
    openVehicles();
    test::put(menu::addresses::soundCategories, &pointer);
    test::put(
        menu::addresses::soundControlAdd, +[](uintptr_t, uint32_t kind) {
            constexpr uint32_t helicopters = 0xd48b614d;
            constexpr uint32_t rotors = 0x3eb27392;
            CHECK_EQUAL(kind, added == 0 ? helicopters : rotors);
            return &controls[added++];
        });
    test::put(menu::addresses::soundControlRemove, +[](uintptr_t, menu::detail::SoundControl *) { removed++; });
    CHECK(rows::choose("Fly a UFO"));
    test::frames(enoughFrames);
    CHECK_EQUAL(added, 2);
    CHECK_EQUAL(controls[0].volume, 0.0F);
    CHECK_EQUAL(controls[1].volume, 0.0F);
    CHECK_EQUAL(removed, 0);
    CHECK(rows::choose("Fly a UFO"));
    CHECK_EQUAL(removed, 2);
}

TEST(stopsTheUfoWhileItLoads) {
    constexpr int32_t enoughFrames = 30;
    openVehicles();
    ModelLoaded::result = 0;
    CHECK(rows::choose("Fly a UFO"));
    CHECK(rows::choose("Fly a UFO"));
    ModelLoaded::result = 1;
    test::frames(enoughFrames);
    CHECK_EQUAL(IntoVehicle::count, 0);
    CHECK_EQUAL(Attach::count, 0);
    CHECK_EQUAL(vehiclesDeleted, 1);
}
