#include "check.hpp"
#include "common/bring_vehicle.hpp"
#include "fake_car.hpp"
#include "fake_missions.hpp"
#include "fake_owned.hpp"
#include "fake_script_objects.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/keep_vehicle.hpp"

#include "ol/ol.hpp"

#include <memory>

using namespace ol;

/* Making a vehicle the player's own. */

namespace {

using Objects = fake::ScriptObjects;
using Wanted = test::Recorded<natives::wantedLevel>;
using Item_ = test::Recorded<menu::natives::vehicleItem>;
using Variant = test::Recorded<menu::natives::itemVariant>;

constexpr uint32_t jason = 0x072b3ff4;
constexpr uint32_t newId = 900;
constexpr const char *addRow = "Add this vehicle to my garage";
constexpr const char *removeTitle = "Remove from my garage";

constexpr ScriptObject::Kind garageKind = {.id = 0x2c8cd7bd1508eaf5, .methods = 0xb9};
constexpr ScriptObject::Kind rulesOwnerKind = {.id = 0x86b3cc08ce435ca6, .methods = 7};
constexpr ScriptObject::Kind rulesKind = {.id = 0xca4027c183251116, .methods = 9};
constexpr uint32_t addPlace = 0x400;

std::unique_ptr<FakeMissions> missions;
const VehicleInfo *car;
Handle carHandle;
bool isInside;
uint64_t answer;
uint64_t places;
uint64_t used;
std::vector<uint64_t> asked;
std::vector<uint64_t> added;
std::vector<uint64_t> removed;
std::vector<uint8_t> scriptMeanwhile; /* while it added one */

/* The two places of the script that can be changed, as the game has them. */
constexpr uint32_t lookupPlace = 0x700;
constexpr uint32_t partsPlace = 0x800;
constexpr uint32_t platePlace = partsPlace + 0x6e;
constexpr uint8_t lookupInGame[] = {0xd7, 0x32, 0xb1, 0x50, 0x62, 0x93, 0xbf, 0x19, 0xb7, 0x40, 0x0f, 0xad, 0xc4};
constexpr uint8_t partsInGame[] = {0x7b, 0xe1, 0x0e, 0xdd, 0x0b, 0x7b, 0xe1, 0x75, 0x69,
                                   0x19, 0x89, 0x01, 0xd9, 0x0e, 0x5e, 0xfa, 0x63};
constexpr uint8_t plateInGame[] = {0x3d, 0x84, 0xa4, 0xd7, 0x32, 0x77, 0xf6, 0xc2,
                                   0x9a, 0xf4, 0xb2, 0xfc, 0x7b, 0xe1, 0x44};

std::vector<uint8_t> script() {
    return {Objects::codeAt(0), Objects::codeAt(0x1000)};
}

ScriptObject::Method method(uint16_t slot, ValueId code, uint64_t starts) {
    return {.slot = slot, .code = code, .starts = starts};
}

void addScripts() {
    Objects::use();
    Objects::run(Objects::owner); /* its turn comes first in every frame, then the menu's */
    const Objects::Object &garage = Objects::add(garageKind);
    Objects::Object &rulesOwner = Objects::add(rulesOwnerKind);
    const Objects::Object &rules = Objects::add(rulesKind);
    rulesOwner.keep(0x18, rules);
    Objects::offer(0x472d68eb, garage);
    Objects::offer(0x0eb4a306, rulesOwner);
    Objects::method(garage, method(0x33, menu::values::garagePlaces, 0xd93cfb087afaab37), 0x100,
                    [](const std::vector<uint64_t> & /*arguments*/) { return places; });
    Objects::method(garage, method(0x34, menu::values::garageUsed, 0x0bddb6a7fee096d6), 0x200,
                    [](const std::vector<uint64_t> & /*arguments*/) { return used; });
    Objects::method(garage, method(0x9b, menu::values::garageAdd, 0x21e8b6a77a0396d6), addPlace,
                    [](const std::vector<uint64_t> &arguments) {
                        added = arguments;
                        scriptMeanwhile = script();
                        return uint64_t{0};
                    });
    Objects::method(garage, method(0x8e, menu::values::garageRemove, 0x8cb7b6a7bfaa96d6), 0x500,
                    [](const std::vector<uint64_t> &arguments) {
                        removed = arguments;
                        FakeOwned::remove(static_cast<uint32_t>(arguments[1]));
                        return uint64_t{1};
                    });
    Objects::method(rules, method(8, menu::values::garageCheck, 0x5d3eb6a7137c96d6), 0x600,
                    [](const std::vector<uint64_t> &arguments) {
                        asked = arguments;
                        return answer;
                    });
    std::memcpy(Objects::codeAt(lookupPlace), lookupInGame, sizeof lookupInGame);
    std::memcpy(Objects::codeAt(partsPlace), partsInGame, sizeof partsInGame);
    std::memcpy(Objects::codeAt(platePlace), plateInGame, sizeof plateInGame);
}

void sitIn(VehicleKind kind) {
    using Entities = test::FakeEntities<1>;
    alignas(8) static uint8_t archetype[0x80];
    car = &vehiclesOf(kind)[0];
    std::memcpy(archetype + 0x60, &car->model, sizeof car->model);
    Entities::use(EntityKind::Vehicle);
    Entities::set(0, fake::kindField, EntityKind::Vehicle);
    Entities::set(0, 0x20, static_cast<const uint8_t *>(archetype));
    test::put(values::entityArchetype, 0x20);
    test::put(values::archetypeModel, 0x60);
    carHandle = Entities::handle(0);
    isInside = true;
    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            const Handle now = isInside ? carHandle : Handle{};
            std::memcpy(context->result, &now, sizeof now);
        });
}

/* With two vehicles that were bought, and the Garage page open. */
void start(const char *settings = nullptr) {
    test::start(settings);
    missions = std::make_unique<FakeMissions>();
    FakeOwned::use();
    addScripts();
    sitIn(VehicleKind::Sedan);
    FakeOwned::add(11, jason, 0, vehiclesOf(VehicleKind::Super)[0].textKey);
    FakeOwned::add(12, jason, 0x1234, vehiclesOf(VehicleKind::Suv)[0].textKey);
    Wanted::use();
    Item_::use();
    Item_::result = 5;
    Variant::use();
    Variant::result = 6;
    answer = 0;
    places = 8;
    used = 2;
    asked.clear();
    added.clear();
    removed.clear();
    scriptMeanwhile.clear();
    test::putRest(needs<keepVehicleNeeds, bringVehicleNeeds, Player::teleportNeeds, nearbyNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Garage"));
    CHECK(test::shows(addRow));
}

/* Answers Yes, unless there is a reason not to ask. */
void agreeToAdd() {
    CHECK(rows::choose(addRow));
    if (test::shows(">Add it to your garage?<")) {
        CHECK(test::choose("Yes"));
    }
    test::frames(3);
}

bool isTold(const char *text) {
    return test::game.message.find(text) != std::string::npos;
}

/* What the vehicle wears: nothing, or only a tracker. */
void wearTracker(bool isOn) {
    alignas(8) static uint8_t data[0x80];
    alignas(8) static uint8_t asset[0x20];
    alignas(8) static uint8_t look[0x10];
    static const void *const worn = asset;
    const auto slot = static_cast<uint32_t>(textKeyOf("tracker"));
    const uint32_t id = 40;
    const uint32_t count = isOn ? 1 : 0;
    const void *const itsData = data;
    const void *const list = &worn;
    std::memcpy(data + 0xc, &slot, sizeof slot);
    std::memcpy(asset + 0x10, &itsData, sizeof itsData);
    asset[0x19] = 1;
    std::memcpy(asset + 0x1c, &id, sizeof id);
    std::memcpy(look, &count, sizeof count);
    std::memcpy(look + 4, &list, sizeof list);
    test::put(values::lookParts, 0);
    test::put(addresses::vehicleLook, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(look); });
}

/* With a vehicle that the game keeps for itself, a script that can be changed, and no tracker. */
void startSpecial() {
    start();
    answer = 3;
    wearTracker(false);
    test::put(menu::values::garageLookup, lookupPlace);
    test::put(menu::values::garageParts, partsPlace);
    test::putRest(needs<Vehicle::partNeeds>);
}

/* The places where the script was not as it is now, while it added a vehicle. */
std::vector<uint32_t> placesChanged() {
    std::vector<uint32_t> found;
    const std::vector<uint8_t> now = script();
    for (uint32_t i = 0; i < scriptMeanwhile.size(); i++) {
        if (scriptMeanwhile[i] != now[i]) {
            found.push_back(i);
        }
    }
    return found;
}

/* Tries to add it, and checks that the game was not asked to. */
bool isRefusedWith(const char *text) {
    const auto before = FakeOwned::bytes(2);
    agreeToAdd();
    const bool isRight = isTold(text) && added.empty() && FakeOwned::bytes(3) == [&] {
        auto same = before;
        same.resize(before.size() / 2 * 3);
        return same;
    }();
    test::frames(400);
    return isRight && added.empty();
}

} // namespace

TEST(asksBeforeAVehicleBecomesThePlayersOwn) {
    start();
    CHECK(rows::choose(addRow));
    CHECK(test::shows(">Add it to your garage?<"));
    CHECK(test::shows((std::string(">The ") + car->englishName + " becomes yours. This is saved").c_str()));
    test::frames(200);
    CHECK_EQUAL(Objects::calls, 0);
    CHECK(test::choose("No"));
    test::frames(5);
    CHECK_EQUAL(Objects::calls, 0);
}

TEST(letsTheGameAddTheVehicle) {
    start();
    const auto before = FakeOwned::bytes(2);
    agreeToAdd();
    const std::vector<uint64_t> question = {asked[0], carHandle.lo, carHandle.hi, 0x2a9, 0};
    CHECK(asked == question);
    const std::vector<uint64_t> order = {added[0], carHandle.lo, carHandle.hi, 0, 0, 0, 1, 0, 1, 1, 1, 0,
                                         0,        0x59f0b5b9};
    CHECK(added == order);
    CHECK(Objects::isPutBack());
    CHECK(!isTold("is yours now"));

    FakeOwned::add(newId, jason, 0, car->textKey);
    test::frames(2);
    CHECK(isTold((std::string("The ") + car->englishName + " is yours now").c_str()));
    CHECK(FakeOwned::bytes(2) == before);
    test::frames(400);
    CHECK_EQUAL(Objects::calls, 4);
}

TEST(saysWhenTheGameDidNotAddIt) {
    start();
    agreeToAdd();
    CHECK(!added.empty());
    test::frames(400);
    CHECK(isTold("did not add it"));
    FakeOwned::add(newId, jason, 0, car->textKey); /* bought later */
    test::frames(20);
    CHECK(!test::shows(removeTitle));
}

TEST(refusesWhatTheGameWouldNotSell) {
    struct Case {
        uint64_t answer;
        const char *text;
    };
    constexpr Case cases[] = {
        {1, "Repair it first"}, {2, "already yours"},    {3, "does not let you"},  {4, "does not let you"},
        {5, "a tracker"},       {9, "does not let you"}, {11, "does not let you"},
    };
    for (const Case &each : cases) {
        start();
        answer = each.answer;
        CHECK(isRefusedWith(each.text));
    }
}

TEST(asksForAnOrdinaryVehicleWithTheScriptAsItIs) {
    startSpecial();
    answer = 0;
    const auto before = script();
    agreeToAdd();
    CHECK(!added.empty());
    CHECK(scriptMeanwhile == before);
}

TEST(addsASpecialVehicleAfterAQuestion) {
    using Places = std::vector<uint32_t>;
    startSpecial();
    const auto before = script();
    CHECK(rows::choose(addRow));
    CHECK(test::shows(">Add it anyway?<"));
    CHECK(test::shows("for itself. This is saved with your game."));
    CHECK(test::choose("No"));
    test::frames(5);
    CHECK(added.empty());

    CHECK(rows::choose(addRow));
    CHECK(test::choose("Yes"));
    test::frames(3);
    CHECK(placesChanged() == Places({lookupPlace + 3, lookupPlace + 4}));
    CHECK_EQUAL(added[10], 1U);
    CHECK(script() == before);

    FakeOwned::add(newId, jason, 0, car->textKey + 1); /* saved as a related model */
    test::frames(2);
    CHECK(isTold("is yours now"));
}

TEST(changesNothingWhenTheScriptChangedAfterTheQuestion) {
    startSpecial();
    CHECK(rows::choose(addRow));
    CHECK(test::shows(">Add it anyway?<"));
    Objects::changeCode(lookupPlace);
    CHECK(test::choose("Yes"));
    test::frames(3);
    CHECK(added.empty());
    CHECK(isTold("not as expected"));
}

/* From here on, the menu knows that the game refused this model. */
TEST(triesASpecialVehicleWithoutItsPartsWhenTheGameRefusedIt) {
    using Places = std::vector<uint32_t>;
    startSpecial();
    const auto before = script();
    CHECK(rows::choose(addRow));
    CHECK(test::choose("Yes"));
    test::frames(400);
    CHECK(isTold("without its parts"));

    added.clear();
    CHECK(rows::choose(addRow));
    CHECK(test::shows(">Add it without its parts?<"));
    CHECK(test::choose("Yes"));
    test::frames(3);
    CHECK(placesChanged() == Places({lookupPlace + 3, lookupPlace + 4, partsPlace + 10}));
    CHECK_EQUAL(added[10], 0U);
    CHECK(script() == before);
    /* The jump leads to where the script looks whether the vehicle keeps its plate. */
    CHECK_EQUAL(partsPlace + 10 + static_cast<uint8_t>((scriptMeanwhile[partsPlace + 10] ^ 0x85U) * 109U), platePlace);

    test::frames(400);
    sitIn(VehicleKind::Suv); /* the game may give another vehicle the same handle */
    CHECK(rows::choose(addRow));
    CHECK(test::shows(">Add it anyway?<"));
}

TEST(putsTheScriptBackWhenItDidNotComeToItsEnd) {
    startSpecial();
    const auto before = script();
    CHECK(rows::choose(addRow));
    CHECK(test::choose("Yes"));
    Objects::comesToAnEnd = false;
    test::frames(3);
    CHECK(script() == before);
}

TEST(refusesASpecialVehicleWithATracker) {
    startSpecial();
    wearTracker(true);
    CHECK(isRefusedWith("a tracker"));
    CHECK(!test::shows(">Add it anyway?<"));
}

TEST(stillRefusesASpecialVehicleWhenTheScriptIsAnotherOne) {
    for (const uint32_t place : {lookupPlace, partsPlace + 16, platePlace + 14}) {
        startSpecial();
        Objects::changeCode(place);
        const auto before = script();
        CHECK(isRefusedWith("does not let you"));
        CHECK(script() == before);
    }
    startSpecial();
    test::remove(menu::values::garageParts);
    CHECK(isRefusedWith("does not let you"));
}

TEST(refusesVehiclesThatNoGarageHasRoomFor) {
    start();
    for (const VehicleKind kind : {VehicleKind::Boat, VehicleKind::Helicopter, VehicleKind::Plane}) {
        sitIn(kind);
        CHECK(isRefusedWith("no place for this kind"));
    }
    isInside = false;
    CHECK(isRefusedWith("Get in the vehicle first"));
    CHECK_EQUAL(Objects::calls, 0);
}

TEST(refusesWhenTheGarageIsFull) {
    start();
    places = 2;
    CHECK(isRefusedWith("garage is full"));
    start();
    places = 3;
    agreeToAdd();
    CHECK(!added.empty());
}

TEST(refusesAtTheWrongTime) {
    start();
    Wanted::result = 2;
    CHECK(isRefusedWith("Lose the police"));
    Wanted::result = 0;
    missions->setState(missions->add("First Things First", FakeMissions::story, FakeMissions::open), 1);
    CHECK(isRefusedWith("Finish the current mission"));

    start();
    Objects::runNone();
    CHECK(isRefusedWith(""));
    CHECK(isTold("busy"));
    CHECK_EQUAL(Objects::calls, 0);
}

TEST(refusesAGameThatIsNotAsExpected) {
    start();
    Objects::changeCode(addPlace);
    CHECK(isRefusedWith("not as expected"));
    CHECK_EQUAL(Objects::calls, 0);

    start();
    FakeOwned::setStride(0x90);
    CHECK(isRefusedWith("not as expected"));
    CHECK_EQUAL(Objects::calls, 0);

    start();
    for (uint32_t id = 100; id < 140; id++) {
        FakeOwned::add(id, jason, 1, 1);
    }
    agreeToAdd();
    CHECK(isTold("not as expected"));
    CHECK_EQUAL(Objects::calls, 0);

    for (const uint64_t wrong : {uint64_t{0}, uint64_t{41}, ~uint64_t{0}}) {
        start();
        places = wrong;
        CHECK(isRefusedWith("not as expected"));
    }
    start();
    used = 3; /* more than there are */
    CHECK(isRefusedWith("not as expected"));

    start();
    Objects::comesToAnEnd = false;
    CHECK(isRefusedWith("not as expected"));
    CHECK_EQUAL(Objects::calls, 1);
}

TEST(refusesALookThatCannotBeSaved) {
    start();
    Variant::result = 0;
    CHECK(isRefusedWith("cannot save the look"));
    Variant::result = 6;
    Item_::result = 0;
    CHECK(isRefusedWith("cannot save the look"));
}

TEST(removesOnlyWhatTheMenuAdded) {
    start();
    CHECK(!test::shows(removeTitle));
    agreeToAdd();
    FakeOwned::add(newId, jason, 0, car->textKey);
    test::frames(20);
    CHECK(test::shows(removeTitle));
    const auto before = FakeOwned::bytes(2);

    const auto pressNext = [] {
        CHECK(rows::select(addRow));
        test::press(buttons::padDown);
        test::press(buttons::cross);
    };
    pressNext();
    CHECK(isTold("Get out"));
    isInside = false;
    test::press(buttons::cross);
    CHECK(test::shows(">Remove it from your garage?<"));
    CHECK(removed.empty());
    CHECK(test::choose("Yes"));
    test::frames(3);
    const std::vector<uint64_t> order = {removed[0], newId, 2};
    CHECK(removed == order);
    CHECK(isTold("no longer yours"));
    CHECK(FakeOwned::bytes(2) == before);
    test::frames(20);
    CHECK(!test::shows(removeTitle));
}

TEST(remembersWhatItAddedAfterARestart) {
    start();
    agreeToAdd();
    FakeOwned::add(newId, jason, 0, car->textKey);
    test::frames(5);
    test::press(test::openCombo);
    test::frames(5);
    const std::string saved = test::game.saved;

    start(saved.c_str());
    CHECK(!test::shows(removeTitle));
    FakeOwned::add(newId, jason, 0x1234, car->textKey + 1); /* the same id, but something else */
    test::frames(20);
    CHECK(!test::shows(removeTitle));

    start(saved.c_str());
    FakeOwned::add(newId, jason, 0x1234, car->textKey);
    test::frames(20);
    CHECK(test::shows(removeTitle));
}

TEST(doesNotTakeAVehicleOfAnotherSaveForItsOwn) {
    start();
    agreeToAdd();
    CHECK(!added.empty());
    FakeOwned::use(); /* another save */
    FakeOwned::add(77, jason, 0, car->textKey);
    test::frames(400);
    CHECK(isTold("did not add it"));
    CHECK(!test::shows(removeTitle));
}
