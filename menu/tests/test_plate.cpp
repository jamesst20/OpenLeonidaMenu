#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_keyboard.hpp"
#include "fake_plate.hpp"
#include "fake_script.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "vehicle/crowd.hpp"
#include "vehicle/personal.hpp"
#include "vehicle/plate.hpp"

/* The license plate, the personal vehicle and driving through others. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<3>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using AddMark = test::Recorded<menu::natives::markAddFor>;
using Keep = test::Recorded<natives::entityKeep>;
using RemoveMark = test::Recorded<menu::natives::markRemove>;
using PassThrough = test::Recorded<menu::natives::entityPassThrough>;
using PassThroughNone = test::Recorded<menu::natives::entityPassThroughNone>;

constexpr size_t idField = 0x9c;

void openMenuInCar() {
    test::start();
    PedVehicle::use();
    AddMark::use();
    RemoveMark::use();
    PassThrough::use();
    PassThroughNone::use();
    Cars::use(EntityKind::Vehicle);
    test::put(values::entityId, idField);
    FakePlate::use("CC9  91A");
    for (int32_t i = 0; i < 3; i++) {
        Cars::set(i, idField, static_cast<uint32_t>(i));
    }
    PedVehicle::result = Cars::handle(0).lo;
    Keep::use();
    fake::MainScript::use();
    test::putRest(needs<personalNeeds, noContactNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
}

} // namespace

TEST(writesInTheMiddleOfThePlate) {
    openMenuInCar();
    const Vehicle car = Player::current().vehicle();
    CHECK(plate::write(car, "AB 1"));
    CHECK_EQUAL(FakePlate::shown(), "__AB_1__");

    FakePlate::isThere(false);
    CHECK(!plate::write(car, "HELLO"));
    CHECK_EQUAL(FakePlate::shown(), "__AB_1__");
}

TEST(theGameKeepsTheTextOfThePlate) {
    openMenuInCar();
    const Vehicle car = Player::current().vehicle();
    CHECK(!FakePlate::isNew());
    CHECK(plate::write(car, "BYE BYE"));
    CHECK_EQUAL(FakePlate::kept(), "BYE BYE");
    CHECK(FakePlate::isNew());
    CHECK_EQUAL(FakePlate::Random::count, 1); /* no part with another text is left */
    CHECK(plate::write(car, "BYE BYE"));
    CHECK_EQUAL(FakePlate::Random::count, 1);
    CHECK(plate::write(car, "00000000"));
    CHECK_EQUAL(FakePlate::kept(), "00000000");
}

TEST(readsThePlateOfTheGame) {
    openMenuInCar();
    const Vehicle car = Player::current().vehicle();
    CHECK_EQUAL(std::string(plate::textOf(car).letters), "CC9  91A");
    FakePlate::keep("AB 1");
    CHECK_EQUAL(std::string(plate::textOf(car).letters), "AB 1");
    FakePlate::keep("");
    CHECK(plate::textOf(car).isEmpty());
    CHECK(plate::textOf(Vehicle()).isEmpty());
    test::put(addresses::vehicleLook, +[](uint32_t /*number*/) -> uintptr_t { return 0; });
    CHECK(plate::textOf(car).isEmpty());
    CHECK(!plate::write(car, "HELLO"));
}

TEST(writesOnANewVehicleOnceItsPlateIsThere) {
    openMenuInCar();
    const Vehicle car = Player::current().vehicle();
    FakePlate::isThere(false);
    plate::writeWhenReady(car, {"HELLO"});
    test::frames(60);
    CHECK_EQUAL(FakePlate::kept(), "CC9  91A");
    FakePlate::isThere(true);
    test::frames(3);
    CHECK_EQUAL(FakePlate::kept(), "HELLO");

    FakePlate::keep("CC9  91A"); /* only once */
    test::frames(60);
    CHECK_EQUAL(FakePlate::kept(), "CC9  91A");
}

TEST(givesUpOnANewVehicleWithoutAPlate) {
    openMenuInCar();
    FakePlate::isThere(false);
    test::game.message.clear();
    plate::writeWhenReady(Player::current().vehicle(), {"HELLO"});
    test::frames(700);
    CHECK_EQUAL(test::game.message, "");
    FakePlate::isThere(true);
    test::frames(30);
    CHECK_EQUAL(FakePlate::kept(), "CC9  91A");
}

TEST(writesWhatThePlayerTypes) {
    openMenuInCar();
    fake::Keyboard::use();
    CHECK(rows::choose("Write my own plate"));
    CHECK(fake::Keyboard::title == u"License plate");
    fake::Keyboard::confirm("zi\u00e9-06 and more");
    CHECK_EQUAL(FakePlate::shown(), "ZI__06_A");
    CHECK(rows::choose("Write my own plate"));
    CHECK(fake::Keyboard::start == u"ZI  06 A");
    fake::Keyboard::confirm("vice");
    CHECK_EQUAL(FakePlate::shown(), "__VICE__");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("own_plate=VICE\n") != std::string::npos);
}

TEST(marksThePersonalVehicle) {
    openMenuInCar();
    AddMark::result = 7;
    CHECK(rows::choose("Make this my personal vehicle"));
    CHECK_EQUAL(AddMark::args[1].u, Cars::handle(0).lo);
    CHECK_EQUAL(RemoveMark::count, 0);
    CHECK_EQUAL(Keep::args[0].u, Cars::handle(0).lo);

    const int32_t before = Keep::count;
    test::frames(60);
    CHECK(Keep::count > before); /* the game may have taken it back */

    CHECK(rows::choose("Forget my personal vehicle"));
    CHECK_EQUAL(RemoveMark::count, 1);
    const int32_t after = Keep::count;
    test::frames(60);
    CHECK_EQUAL(Keep::count, after);
}

TEST(endsDrivingThroughOthersFromAnEarlierStart) {
    openMenuInCar();
    test::frames(10);
    CHECK_EQUAL(PassThroughNone::count, 1);
    CHECK_EQUAL(PassThroughNone::args[0].u, Cars::handle(0).lo);
    CHECK_EQUAL(PassThrough::count, 0);
}

TEST(drivesThroughOthersUntilItIsOff) {
    openMenuInCar();
    CHECK(rows::choose("Boost, jump & fly"));
    CHECK(rows::choose("Drive through vehicles"));
    test::frames(5);
    CHECK(PassThrough::count > 0);
    CHECK_EQUAL(PassThrough::args[0].u, Cars::handle(0).lo);
    CHECK(PassThrough::args[2].u != Cars::handle(0).lo);
    CHECK_EQUAL(PassThrough::args[4].u, 0U); /* it lasts until it is ended */

    static int32_t pairs;
    pairs = 0;
    test::put(menu::natives::entityPassThrough, +[](NativeContext * /*context*/) { pairs++; });
    test::put(menu::natives::entityPassThroughNone, +[](NativeContext * /*context*/) { pairs = 0; });
    test::frames(5);
    CHECK(pairs > 0);
    CHECK(rows::choose("Drive through vehicles"));
    test::frames(10);
    CHECK_EQUAL(pairs, 0);
}
