#include "core/spawn_abi.hpp"
#include "groups.hpp"
#include "vehicle/looks.hpp"
#include "vehicle/personal.hpp"

#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include <cstring>

/* What the menu does with new vehicles. The base tests how they are made. */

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
uintptr_t deleted;

int32_t create(const detail::VehicleOptions *options, const void * /*extras*/, detail::VehicleAnswer *answer) {
    requests++;
    constexpr size_t placeField = 0x20;
    std::memcpy(&requested, options, sizeof requested);
    std::memcpy(&requestedPlace, reinterpret_cast<const uint8_t *>(options) + placeField, sizeof requestedPlace);
    std::memcpy(archetype + modelField, &ModelRequest::args[0].u, sizeof requested); /* also with a look */
    *answer = static_cast<detail::VehicleAnswer>(queued);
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
    test::put(addresses::vehicleDelete, +[](uintptr_t object) { deleted = object; });
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityKind, kindField);
    test::put(values::entityForward, 0x50);
    test::put(values::entityId, idField);
    test::put(values::archetypeModel, modelField);
    ModelLoaded::result = 1;
    requests = 0;
    deleted = 0;
    putVehicle(0, 100); /* another one is there already */
    test::openMenu();
    CHECK(test::choose("Vehicle Menu"));
}

/* The game takes some frames to make it. */
void waitForVehicle(uint32_t id) {
    test::frames(5);
    putVehicle(spawned, id);
    test::frames(3);
}

/* On the page with all groups. */
void spawnFirst(VehicleKind kind) {
    const CatalogGroup &group = groupOf(kind);
    CHECK(test::choose(labelOf(group).c_str()));
    CHECK(test::choose(group.entries[0].name));
}

} // namespace

TEST(putsThePlayerInANewVehicle) {
    openVehicles("spawn_clean=0\n");
    CHECK(test::choose("Spawn Vehicle"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(requests, 1);
    CHECK_EQUAL(requested, groupOf(VehicleKind::Coupe).entries[0].id);
    CHECK_EQUAL(IntoVehicle::count, 1);
    CHECK_EQUAL(IntoVehicle::args[0].u, fake::player.lo);
    CHECK_EQUAL(IntoVehicle::args[2].u, Vehicles::handle(spawned).lo);
}

TEST(spawnsCleanVehicles) {
    const auto spawnCoupe = [](const char *settings) {
        openVehicles(settings);
        test::putRest(needs<natives::vehicleWash>);
        CHECK(test::choose("Spawn Vehicle"));
        spawnFirst(VehicleKind::Coupe);
        waitForVehicle(101);
        return requested;
    };
    const uint64_t model = groupOf(VehicleKind::Coupe).entries[0].id;
    const VehicleVariant clean = cleanLookOf(static_cast<VehicleModel>(model));
    CHECK(clean.variant != 0);
    CHECK_EQUAL(spawnCoupe(nullptr), clean.variant);
    CHECK_EQUAL(spawnCoupe("spawn_clean=0\n"), model);
}

TEST(knowsTheCleanLookOfMostVehicles) {
    std::string without;
    for (const CatalogGroup &group : vehicleGroups()) {
        for (const CatalogEntry &entry : group.entries) {
            if (cleanLookOf(vehicleOf(entry)).variant == 0) {
                without += std::string(entry.name) + ", ";
            }
        }
    }
    CHECK_EQUAL(without, "Sprayer, "); /* the game has none */
    /* Not the one of the taxi, which comes first. */
    CHECK_EQUAL(cleanLookOf(VehicleModel::StanierG2).variant, textKeyOf("stanierg2_clean"));
    CHECK_EQUAL(cleanLookOf(VehicleModel::None).variant, 0U);
}

TEST(saysWhenAVehicleDoesNotLoad) {
    openVehicles();
    ModelLoaded::result = 0;
    CHECK(test::choose("Spawn Vehicle"));
    spawnFirst(VehicleKind::Coupe);
    test::frames(310);
    CHECK_EQUAL(requests, 0);
    CHECK(test::game.help.find("did not load") != std::string::npos);
}

TEST(replacesThePreviousVehicle) {
    openVehicles();
    CHECK(test::choose("Spawn Vehicle"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(deleted, 0);

    test::press(buttons::cross);
    test::frames(5);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(deleted, Vehicles::object(spawned));
}

TEST(startsAircraftInTheAir) {
    openVehicles();
    CHECK(test::choose("Spawn Options Menu"));
    CHECK(test::choose("Aircraft spawn in the air"));
    test::press(buttons::circle);
    CHECK(test::choose("Spawn Vehicle"));
    spawnFirst(VehicleKind::Plane);
    waitForVehicle(101);
    CHECK_EQUAL(OnGround::count, 0);
    CHECK_EQUAL(StartEngine::count, 1);
    CHECK_EQUAL(SetVelocity::count, 1);
}

TEST(spawnsASavedCar) {
    openVehicles("garage_bank=2\ngarage_slot=3\ngarage12=000005000001\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(test::choose("Garage Menu"));
    CHECK(test::choose("Spawn saved car"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);

    CHECK(test::choose("Clear this slot"));
    CHECK(test::choose("Clear this slot")); /* the first time only asks */
    CHECK(test::choose("Spawn saved car"));
    CHECK_EQUAL(test::game.help, "This slot is empty.");
    CHECK_EQUAL(requests, 1);
}

TEST(bringsThePersonalVehicleAfterARestart) {
    using AddMark = test::Recorded<menu::natives::markAddFor>;
    openVehicles("personal_vehicle=000005000001\n");
    AddMark::use();
    AddMark::result = 7;
    test::putRest(needs<personalNeeds, Vehicle::partNeeds, natives::entityMove>);
    CHECK(test::choose("Bring my personal vehicle"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    CHECK_EQUAL(IntoVehicle::count, 0);
    CHECK_EQUAL(AddMark::count, 1);
    CHECK_EQUAL(AddMark::args[1].u, Vehicles::handle(spawned).lo);
    CHECK(test::choose("Bring my personal vehicle")); /* it is there now */
    test::frames(5);
    CHECK_EQUAL(requests, 1);

    CHECK(test::choose("Forget my personal vehicle"));
    CHECK(test::choose("Bring my personal vehicle"));
    CHECK_EQUAL(test::game.help, "You have no personal vehicle.");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("personal_vehicle=\n") != std::string::npos);
}

TEST(leavesThePlayerOutOfATrailer) {
    openVehicles();
    CHECK(test::choose("Towing"));
    CHECK(test::choose("Spawn a trailer"));
    CHECK(test::choose(groupOf(VehicleKind::Trailer).entries[0].name));
    waitForVehicle(101);
    CHECK_EQUAL(requests, 1);
    CHECK_EQUAL(ModelRelease::count, 1);
    CHECK_EQUAL(IntoVehicle::count, 0);
}

TEST(needsAVehicleToTow) {
    using Attach = test::Recorded<menu::natives::vehicleAttachTrailer>;
    using HasTrailer = test::Recorded<menu::natives::vehicleHasTrailer>;
    openVehicles();
    Attach::use();
    HasTrailer::use();
    CHECK(test::choose("Towing"));
    CHECK(test::choose("Attach nearest trailer"));
    CHECK_EQUAL(Attach::count, 0);
    CHECK_EQUAL(test::game.help, "Get into a vehicle first.");
}

TEST(spawnsAboveTheGround) {
    openVehicles();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float ground = 28.5F;
            std::memcpy(context->args[3].p, &ground, sizeof ground);
            context->result[0].u = 1;
        });
    CHECK(test::choose("Spawn Vehicle"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(requestedPlace.z, 29.5F);
}
