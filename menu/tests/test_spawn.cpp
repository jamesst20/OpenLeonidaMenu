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
    CHECK(rows::choose("Personal vehicles"));
    CHECK(rows::choose("Saved vehicles"));
    CHECK(test::shows(">1/3<")); /* two vehicles, and the row that saves one more */
    test::press(buttons::cross);
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    test::frames(200);
    CHECK(rows::choose("Last one"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x200000005);
    CHECK_EQUAL(requests, 2);
}

TEST(aSavedVehicleGetsItsPlateBack) {
    const auto getIt = [](const char *settings) {
        openVehicles(settings);
        FakePlate::use("CC9  91A");
        FakePlate::isThere(false);
        test::putRest(needs<Vehicle::partNeeds>);
        CHECK(rows::choose("Personal vehicles"));
        CHECK(rows::choose("Saved vehicles"));
        test::press(buttons::cross);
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

TEST(aSavedVehicleOnTheWheelStaysWithItsSlot) {
    openVehicles("garage12=000005000001\ngarage_name12=Sunday car\n");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("Personal vehicles"));
    CHECK(rows::choose("Saved vehicles"));
    CHECK(rows::select("Sunday car"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Add to: Sunday car<"));
    CHECK(rows::choose("Quick wheel"));
    test::press(buttons::cross);
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("vehicles/personal_vehicles/all_saved_cars/slot_13"));
    test::press(test::openCombo);

    useFirstOnWheel("Sunday car");
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
    CHECK_EQUAL(requests, 1);
    test::frames(200);

    test::openMenu();
    CHECK(rows::choose("Saved vehicles"));
    CHECK(rows::select("Sunday car"));
    test::press(buttons::padLeft);
    test::press(buttons::cross);
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(test::game.message, "It is deleted.");
    test::press(test::openCombo);
    useFirstOnWheel("Empty");
    CHECK_EQUAL(test::game.message, "This slot is empty.");
    test::frames(5);
    CHECK_EQUAL(requests, 1);
}

/* Otherwise the player could not take it off quick access. */
TEST(aClearedVehicleStaysOnQuickAccess) {
    constexpr const char *path = "vehicles/personal_vehicles/all_saved_cars/slot_13";
    openVehicles((std::string("quick_access_started=1\nquick_access=") + path + "\nused_last=" + path + "\n").c_str());
    CHECK(rows::choose("Quick access"));
    test::frame();
    CHECK(test::shows(">Empty<"));
    CHECK(!test::shows(">Used last<"));
}

/* --- Saved vehicles that are out --------------------------------------------------------------- */

namespace {

using Health = test::Recorded<natives::entityHealth>;
using LetGo = test::Recorded<natives::entityLetGo>;

constexpr const char *twoCars = "garage0=000005000001\ngarage_name0=Red car\n"
                                "garage1=000006000002\ngarage_name1=Blue car\n";

Vehicle newOne() {
    return Vehicle(Vehicles::handle(spawned));
}

void openSaved(const char *settings) {
    openVehicles(settings);
    fake::MainScript::use();
    test::putRest(
        needs<savedVehicleNeeds, Entity::keepNeeds, Vehicle::partNeeds, bringVehicleNeeds, Entity::removeNeeds>);
    Health::use();
    Health::result = 1000;
    LetGo::use();
    CHECK(rows::choose("Personal vehicles"));
    CHECK(rows::choose("Saved vehicles"));
}

/* Gets a new one, and waits until the menu looks after it. */
void getRedCar() {
    CHECK(rows::choose("Red car"));
    waitForVehicle(101);
    test::frames(60);
    CHECK(isSavedVehicle(newOne()));
}

/* Under the picture of a saved vehicle. */
std::string captionOf(int32_t slot) {
    const Page &page = savedVehicleRows[0].page();
    PictureFacts facts;
    page.facts(facts, page.items[slot]);
    return facts.caption;
}

/* Chooses what Cross does with the row under the cursor, and presses it. */
void doWithIt(int32_t act) {
    for (int32_t i = 0; i < act; i++) {
        test::press(buttons::padRight);
    }
    test::press(buttons::cross);
}

} // namespace

TEST(bringsTheSavedVehicleThatIsOut) {
    openSaved(twoCars);
    CHECK(rows::select("Red car"));
    CHECK(test::shows(">Get a new one<"));
    getRedCar();
    CHECK(test::shows(">Bring it<"));
    CHECK_EQUAL(captionOf(0), "30 m away");
    test::press(buttons::cross);
    test::frames(60);
    CHECK_EQUAL(requests, 1);
    CHECK(test::game.message.starts_with("There is no room for it here.")); /* it was looked for */
}

TEST(theNextVehicleLeavesASavedOne) {
    openSaved(twoCars);
    getRedCar();
    CHECK(rows::choose("All vehicles"));
    spawnFirst(VehicleKind::Coupe);
    test::frames(5);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(deleted, 0);
}

/* The second one is refused while the first one loads, and must not take its place. */
TEST(keepsTheFirstOfTwoQuickOrders) {
    openSaved(twoCars);
    CHECK(rows::choose("Red car"));
    CHECK(rows::choose("Blue car"));
    CHECK_EQUAL(test::game.message, "Wait for the last vehicle to appear.");
    waitForVehicle(101);
    test::frames(60);
    CHECK_EQUAL(requested, 0x100000005);
    CHECK(isSavedVehicle(newOne()));
    CHECK(rows::select("Blue car"));
    CHECK(test::shows(">Get a new one<"));
}

/* The clock of the game starts again with it. */
TEST(knowsItsVehiclesOnlyInTheSameGame) {
    const auto isKnownAfter = [](uint64_t keptAt, uint32_t number) {
        openSaved(twoCars);
        test::game.clock = keptAt;
        test::frames(5); /* it was paused */
        getRedCar();
        test::press(test::openCombo);
        openSaved(std::string(test::game.saved).c_str());
        putVehicle(spawned, number);
        test::frames(60);
        return isSavedVehicle(newOne());
    };
    constexpr uint64_t earlier = 1'000'000;
    constexpr uint64_t later = 500'000'000; /* microseconds */
    CHECK(isKnownAfter(earlier, 101));
    CHECK(!isKnownAfter(earlier, 555)); /* another vehicle has its handle */
    CHECK(!isKnownAfter(later, 101));
}

/* The player used the vehicle in the first slot. */
TEST(replacesASavedVehicleAndThenItsWreck) {
    openSaved(twoCars);
    getRedCar();
    test::put(
        natives::lastVehicle, +[](NativeContext *context) {
            const Handle whole = Vehicles::handle(0);
            std::memcpy(context->result, &whole, sizeof whole);
        });
    const Vehicle used(Vehicles::handle(0));
    doWithIt(4);
    CHECK(!isSavedVehicle(used));
    CHECK(test::choose("Yes"));
    CHECK(isSavedVehicle(used));
    CHECK(!isSavedVehicle(newOne()));
    CHECK_EQUAL(LetGo::count, 1);
    test::frames(60);
    CHECK(rows::choose("Keep this vehicle"));
    CHECK_EQUAL(test::game.message, "It is saved already. Replace saves its new look.");

    Health::result = 0;
    CHECK(!isSavedVehicle(used));
    CHECK(rows::select("Red car"));
    CHECK(test::shows(">Get a new one<"));
    CHECK_EQUAL(captionOf(0), "Wrecked");
    test::press(buttons::cross);
    Health::result = 1000;
    waitForVehicle(102);
    CHECK_EQUAL(requests, 2);
    CHECK_EQUAL(LetGo::count, 2); /* the game may clear the wreck away */
    CHECK(isSavedVehicle(newOne()));
    CHECK(!isSavedVehicle(used));
}

/* Only Replace does, after a question. */
TEST(leavingASavedVehicleDoesNotChangeWhatIsSaved) {
    openSaved(twoCars);
    getRedCar();
    PedVehicle::result = newOne().handle().lo;
    test::frames(5);
    PedVehicle::result = 0;
    test::frames(5);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage0=000005000001\n") != std::string::npos);
}

TEST(putsASavedVehicleAway) {
    constexpr size_t originField = 0x1a0;
    constexpr uint32_t ofAMission = 7U << 18U; /* as the game marks each one that is kept */
    openSaved(twoCars);
    getRedCar();
    const Vehicle car = newOne();
    test::put(values::entityOrigin, originField);
    Vehicles::set(spawned, originField, ofAMission);
    PedVehicle::result = car.handle().lo;
    doWithIt(3);
    CHECK_EQUAL(test::game.message, "Not while you or your partner sit in it.");
    CHECK(isSavedVehicle(car));
    PedVehicle::result = 0;
    test::press(buttons::cross);
    CHECK_EQUAL(test::game.message, "It is put away and stays saved.");
    CHECK(!isSavedVehicle(car));
    CHECK(rows::select("Red car")); /* still saved */
    test::frames(200);
    test::press(buttons::cross);
    CHECK_EQUAL(test::game.message, "It is not in the world now. Get a new one first.");
}

TEST(letsGoOfAVehicleWhoseSlotIsDeleted) {
    openSaved(twoCars);
    getRedCar();
    doWithIt(6);
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(test::game.message, "It is deleted.");
    CHECK_EQUAL(LetGo::count, 1);
}

/* It may be out of the world for a while, as the player is far away. */
TEST(findsASavedVehicleAgainThatWasGone) {
    openSaved(twoCars);
    getRedCar();
    putVehicle(spawned, 555);
    test::frames(100);
    CHECK(!isSavedVehicle(newOne()));
    putVehicle(spawned, 101);
    CHECK(isSavedVehicle(newOne()));
}

TEST(marksASavedVehicleOnTheMap) {
    using AddMark = test::Recorded<menu::natives::markAddFor>;
    using RemoveMark = test::Recorded<menu::natives::markRemove>;
    openSaved(twoCars);
    AddMark::use();
    AddMark::result = 7;
    RemoveMark::use();
    getRedCar();
    CHECK_EQUAL(AddMark::count, 1);
    CHECK_EQUAL(AddMark::args[1].u, newOne().handle().lo);
    const int32_t before = Keep::count;
    test::frames(60);
    CHECK(Keep::count > before); /* a script may have let go of it */
    CHECK_EQUAL(AddMark::count, 1);
    doWithIt(3);
    CHECK_EQUAL(RemoveMark::count, 1);
}

/* Every row of quick access has its own vehicle. */
TEST(quickAccessGetsTheVehicleOfTheRow) {
    openVehicles((std::string(twoCars) + "quick_access_started=1\n"
                                         "quick_access=vehicles/personal_vehicles/all_saved_cars/slot_1|"
                                         "vehicles/personal_vehicles/all_saved_cars/slot_2\n")
                     .c_str());
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("Quick access"));
    CHECK(rows::choose("Red car"));
    waitForVehicle(101);
    CHECK_EQUAL(requested, 0x100000005);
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
