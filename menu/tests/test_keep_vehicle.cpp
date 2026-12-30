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
    places = 3; /* the game would give the last place away by itself */
    CHECK(isRefusedWith("garage is full"));
    start();
    places = 4;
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
