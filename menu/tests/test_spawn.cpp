#include "core/spawn_abi.hpp"
#include "core/wheel_rows.hpp"
#include "fake_script.hpp"
#include "groups.hpp"
#include "rows.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/looks.hpp"

#include "check.hpp"
#include "common/bring_vehicle.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "fake_plate.hpp"
#include "recorded.hpp"
#include "row_path_text.hpp"

#include <cstring>
#include <string>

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
    CHECK(rows::choose("Vehicles"));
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
    CHECK(rows::choose(labelOf(group).c_str()));
    CHECK(rows::choose(group.entries[0].name));
}

/* The menu is closed. Checks the name of the first row on the way. */
void useFirstOnWheel(const char *name) {
    test::frame(buttons::r3);
    test::frame(buttons::r3 | buttons::padLeft);
    test::frame(buttons::padLeft, {.x = 0, .y = -128});
    CHECK(isQuickWheelOpen());
    CHECK(test::shows(name));
    test::frame();
}

} // namespace

TEST(putsThePlayerInANewVehicle) {
    openVehicles("spawn_clean=0\n");
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(requests, 1);
    CHECK_EQUAL(requested, groupOf(VehicleKind::Coupe).entries[0].id);
    CHECK_EQUAL(IntoVehicle::count, 1);
    CHECK_EQUAL(IntoVehicle::args[0].u, fake::player.lo);
    CHECK_EQUAL(IntoVehicle::args[2].u, Vehicles::handle(spawned).lo);
}

TEST(vehiclesUsedLastStandOnTop) {
    openVehicles();
    CHECK(rows::choose("All vehicles"));
    CHECK(!test::shows(">Last used<"));
    const CatalogEntry &first = groupOf(VehicleKind::Coupe).entries[0];
    CHECK(rows::choose(labelOf(groupOf(VehicleKind::Coupe)).c_str()));
    CHECK(rows::choose(first.name));
    waitForVehicle(101);
    test::press(test::openCombo);
    const std::string saved = test::game.saved;

    openVehicles((saved + "spawn_clean=0\n").c_str());
    CHECK(rows::choose("All vehicles"));
    CHECK(test::shows(">Last used<"));
    CHECK(rows::choose(first.name));
    waitForVehicle(101);
    CHECK_EQUAL(requested, first.id);
}

TEST(spawnsCleanVehicles) {
    const auto spawnCoupe = [](const char *settings) {
        openVehicles(settings);
        test::putRest(needs<natives::vehicleWash>);
        CHECK(rows::choose("All vehicles"));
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
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    test::frames(310);
    CHECK_EQUAL(requests, 0);
    CHECK(test::game.message.find("did not load") != std::string::npos);
}

TEST(replacesThePreviousVehicle) {
    openVehicles();
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(deleted, 0);

    test::press(buttons::cross);
    test::frames(5);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(deleted, Vehicles::object(spawned));
}

/* The player may have things in it. */
TEST(leavesThePersonalVehicleWhenTheNextOneComes) {
    using AddMark = test::Recorded<menu::natives::markAddFor>;
    openVehicles();
    AddMark::use();
    FakePlate::use("CC9  91A");
    test::putRest(needs<keptVehicleNeeds, Vehicle::partNeeds>);
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    test::put(
        natives::lastVehicle, +[](NativeContext *context) {
            const Handle whole = Vehicles::handle(spawned);
            std::memcpy(context->result, &whole, sizeof whole);
        });
    keepVehicleNow();

    test::press(buttons::cross);
    test::frames(5);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(deleted, 0);
    waitForVehicle(102); /* also once the player sits in the next one */
    test::frames(100);
    CHECK_EQUAL(deleted, 0);
}

TEST(startsAircraftInTheAir) {
    openVehicles();
    CHECK(rows::choose("When I get one"));
    CHECK(rows::choose("Aircraft start in the air"));
    test::press(buttons::circle);
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Plane);
    waitForVehicle(101);
    CHECK_EQUAL(OnGround::count, 0);
    CHECK_EQUAL(StartEngine::count, 1);
    CHECK_EQUAL(SetVelocity::count, 1);
}

TEST(getsASavedVehicle) {
    openVehicles("garage12=000005000001\ngarage99=000005000002\ngarage_name99=Last one\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("My vehicles"));
    test::press(buttons::cross);
    CHECK(rows::choose("Get a new one like it"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    test::frames(200);
    CHECK(rows::choose("Last one"));
    CHECK(rows::choose("Get a new one like it"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x200000005);
    CHECK_EQUAL(requests, 2);
}

/* What the player left in it is still there. */
TEST(aSavedVehicleOutThereComesBackItself) {
    openVehicles("garage12=000005000001\n");
    test::putRest(needs<Vehicle::partNeeds, bringVehicleNeeds>);
    CHECK(rows::choose("My vehicles"));
    test::press(buttons::cross);
    CHECK(rows::choose("Get a new one like it"));
    waitForVehicle(101);
    CHECK_EQUAL(requests, 1);
    test::frames(60);
    CHECK(isSavedVehicle(Vehicle(Vehicles::handle(spawned))));

    CHECK(rows::choose("Bring it here")); /* the same one comes */
    test::frames(60);
    CHECK_EQUAL(requests, 1);
    CHECK_EQUAL(deleted, 0);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage_out12=") != std::string::npos);
}

/* A menu that starts again in the same game still knows the vehicle. */
TEST(aKeptVehicleIsKnownWhenTheMenuStartsAgain) {
    const auto open = [](const char *settings) {
        openVehicles(settings);
        FakePlate::use("CC9  91A");
        test::put(
            natives::lastVehicle, +[](NativeContext *context) {
                const Handle whole = Vehicles::handle(0);
                std::memcpy(context->result, &whole, sizeof whole);
            });
        test::putRest(needs<keptVehicleNeeds, Vehicle::partNeeds, bringVehicleNeeds>);
        CHECK(rows::choose("My vehicles"));
    };
    open(nullptr);
    const Vehicle mine(Vehicles::handle(0));
    CHECK(!isSavedVehicle(mine));
    CHECK(rows::choose("Keep the vehicle I have now"));
    CHECK(test::game.message.starts_with("Saved: "));
    CHECK(isSavedVehicle(mine));
    CHECK(rows::choose("Keep the vehicle I have now")); /* once more: it has one place */
    CHECK_EQUAL(test::game.message, "The menu keeps it already. Its parts and paint are saved anew.");
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("garage_main=1\n") != std::string::npos);
    CHECK(saved.find("garage1=\n") != std::string::npos);

    open(saved.c_str());
    CHECK(isSavedVehicle(mine));
    CHECK(rows::choose("Bring my main vehicle"));
    test::frames(20);
    CHECK_EQUAL(requests, 0); /* the same one, not a new one */
}

/* What the page of one of them does with the one out there. */
TEST(goesToAKeptVehicleAndLetsGoOfIt) {
    using AddMark = test::Recorded<menu::natives::markAddFor>;
    using RemoveMark = test::Recorded<menu::natives::markRemove>;
    using SetWaypoint = test::Recorded<menu::natives::setWaypoint>;
    openVehicles();
    FakePlate::use("CC9  91A");
    AddMark::use();
    AddMark::result = 7;
    RemoveMark::use();
    SetWaypoint::use();
    fake::MainScript::use();
    test::put(
        natives::lastVehicle, +[](NativeContext *context) {
            const Handle whole = Vehicles::handle(0);
            std::memcpy(context->result, &whole, sizeof whole);
        });
    test::putRest(
        needs<keptVehicleNeeds, Vehicle::partNeeds, bringVehicleNeeds, Player::teleportNeeds, natives::entityPosition>);
    CHECK(rows::choose("My vehicles"));
    CHECK(rows::choose("Keep the vehicle I have now"));
    CHECK_EQUAL(AddMark::count, 1);
    CHECK_EQUAL(AddMark::args[1].u, Vehicles::handle(0).lo);
    test::press(buttons::padUp);
    test::press(buttons::cross);
    CHECK(rows::choose("Get a new one like it")); /* it is out there, so the row does nothing */
    test::frames(5);
    CHECK_EQUAL(requests, 0);
    CHECK(rows::choose("Put a waypoint on it"));
    CHECK_EQUAL(SetWaypoint::count, 1);
    const int32_t before = Keep::count;
    CHECK(before > 0);
    test::press(test::openCombo);
    test::frames(60);
    CHECK(Keep::count > before); /* the game may have taken it back */
    test::openMenu();
    CHECK(rows::choose("Stop keeping it"));
    CHECK_EQUAL(RemoveMark::count, 1);
    CHECK(!isSavedVehicle(Vehicle(Vehicles::handle(0))));
    CHECK(rows::choose("Get a new one like it"));
    waitForVehicle(101);
    test::frames(60);
    CHECK(rows::choose("Go to it"));
    CHECK(Player::isTeleporting());
}

TEST(theNextVehicleLeavesASavedOne) {
    openVehicles("garage12=000005000001\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("My vehicles"));
    test::press(buttons::cross);
    CHECK(rows::choose("Get a new one like it"));
    waitForVehicle(101);
    test::frames(60);
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    test::frames(5);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(deleted, 0);
}

TEST(aSavedVehicleGetsItsPlateBack) {
    const auto getIt = [](const char *settings) {
        openVehicles(settings);
        FakePlate::use("CC9  91A");
        FakePlate::isThere(false);
        test::putRest(needs<Vehicle::partNeeds>);
        CHECK(rows::choose("My vehicles"));
        test::press(buttons::cross);
        CHECK(rows::choose("Get a new one like it"));
        waitForVehicle(101);
        test::frames(100);
        CHECK_EQUAL(FakePlate::kept(), "CC9  91A");
        FakePlate::isThere(true); /* it comes late */
        test::frames(30);
    };
    getIt("garage12=000005000001\ngarage_plate12=TOO FAST\n");
    CHECK_EQUAL(FakePlate::kept(), "TOO FAST");
    CHECK_EQUAL(FakePlate::shown(), "TOO_FAST");

    getIt("garage12=000005000001\ngarage_plate13=TOO FAST\n");
    CHECK_EQUAL(FakePlate::kept(), "CC9  91A");
    CHECK_EQUAL(FakePlate::Random::count, 0);
}

TEST(aKeptVehicleOnTheWheelStaysWithItsPlace) {
    openVehicles("garage12=000005000001\ngarage_name12=Sunday car\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("My vehicles"));
    CHECK(rows::choose("Sunday car"));
    CHECK(rows::select("Get a new one like it"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Add to: Get a new one like it<"));
    CHECK(rows::choose("Quick wheel"));
    test::press(buttons::cross);
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("vehicles/personal_vehicles/slot_13/get_a_new_one_like_it"));
    test::press(test::openCombo);

    useFirstOnWheel("Get a new one like it");
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    CHECK_EQUAL(requests, 1);
}

/* Otherwise the player could not take it off quick access. */
TEST(aClearedVehicleStaysOnQuickAccess) {
    constexpr const char *path = "vehicles/personal_vehicles/slot_13";
    openVehicles((std::string("quick_access_started=1\nquick_access=") + path + "\nused_last=" + path + "\n").c_str());
    CHECK(rows::choose("Quick access"));
    test::frame();
    CHECK(test::shows(">Empty<"));
    CHECK(!test::shows(">Used last<"));
}

/* The one personal vehicle of earlier versions is the main one now. */
TEST(thePersonalVehicleOfBeforeIsTheMainOne) {
    using AddMark = test::Recorded<menu::natives::markAddFor>;
    openVehicles("personal_vehicle=000005000001\npersonal_vehicle_plate=MINE\n");
    FakePlate::use("CC9  91A");
    AddMark::use();
    AddMark::result = 7;
    test::putRest(needs<keptVehicleNeeds, Vehicle::partNeeds, bringVehicleNeeds>);
    CHECK(rows::choose("Bring my main vehicle"));
    CHECK_EQUAL(test::game.message,
                "Your main vehicle was gone. This is a new one like it, without what was in the old one.");
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    test::frames(100);
    CHECK_EQUAL(AddMark::count, 1);
    CHECK_EQUAL(AddMark::args[1].u, Vehicles::handle(spawned).lo);
    CHECK_EQUAL(FakePlate::kept(), "MINE");
    CHECK(rows::choose("Bring my main vehicle")); /* it is there now */
    test::frames(100);
    CHECK_EQUAL(requests, 1);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("personal_vehicle=\n") != std::string::npos);
    CHECK(test::game.saved.find("garage0=000005000001") != std::string::npos);
    CHECK(test::game.saved.find("garage_main=1\n") != std::string::npos);
}

TEST(leavesThePlayerOutOfATrailer) {
    openVehicles();
    CHECK(rows::choose("Towing & carrying"));
    CHECK(rows::choose("Get a trailer"));
    CHECK(rows::choose(groupOf(VehicleKind::Trailer).entries[0].name));
    waitForVehicle(101);
    CHECK_EQUAL(requests, 1);
    CHECK_EQUAL(ModelRelease::count, 1);
    CHECK_EQUAL(IntoVehicle::count, 0);
}

TEST(needsAVehicleToTow) {
    using Attach = test::Recorded<natives::vehicleAttachTrailer>;
    using HasTrailer = test::Recorded<natives::vehicleHasTrailer>;
    openVehicles();
    Attach::use();
    HasTrailer::use();
    CHECK(rows::choose("Towing & carrying"));
    CHECK(rows::choose("Attach nearest trailer"));
    CHECK_EQUAL(Attach::count, 0);
    CHECK_EQUAL(test::game.message, "Get in a vehicle first.");
}

TEST(spawnsAboveTheGround) {
    openVehicles();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float ground = 28.5F;
            std::memcpy(context->args[3].p, &ground, sizeof ground);
            context->result[0].u = 1;
        });
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    waitForVehicle(101);
    CHECK_EQUAL(requestedPlace.z, 29.5F);
}
