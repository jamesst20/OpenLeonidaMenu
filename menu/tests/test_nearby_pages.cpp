#include "check.hpp"
#include "fake_arrows.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

/* People, Vehicles and Objects nearby in the Inspector Menu. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Flee = test::Recorded<menu::natives::pedFlee>;
using Freeze = test::Recorded<natives::entityFreeze>;
using Group = test::Recorded<menu::natives::pedGroup>;
using Honk = test::Recorded<menu::natives::vehicleHonk>;
using StopHonking = test::Recorded<menu::natives::vehicleStopHonking>;
using Move = test::Recorded<natives::entityMove>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Attack = Street::Attack;

constexpr uint64_t playerGroup = 0x6f0783f5;

Vec3 east(float metres) {
    return fake::playerPosition + Vec3{.x = metres};
}

template <typename Fill> void openPage(const char *page, Fill fill) {
    test::start();
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Flee::use();
    Freeze::use();
    Group::use();
    Honk::use();
    StopHonking::use();
    SetVelocity::use();
    Move::use();
    FakeArrows::use();
    test::putRest(
        needs<nearbyNeeds, menu::addresses::entityAttachment, menu::natives::pedSeat, menu::natives::pedLeaveVehicle,
              menu::natives::pedIgnoreEvents, Entity::velocityNeeds, natives::entitySpin, natives::rayStart,
              natives::rayResult, natives::cameraPosition, addresses::cameraForward, natives::entityHealth,
              natives::pedSetGroup, natives::pedStopTasks, menu::natives::pedCombatFlag,
              menu::natives::pedCombatAbility, menu::natives::pedCombatMovement>);
    fill();
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("What I look at"));
    CHECK(rows::choose(page));
}

void chooseAll() {
    CHECK(rows::select("Use on"));
    test::press(buttons::padRight);
}

void chooseMarked() {
    CHECK(rows::select("Use on"));
    test::press(buttons::padLeft);
}

} // namespace

TEST(worksOnTheNearestPersonFirst) {
    openPage("People near me", [] {
        Street::addPerson(east(9.0F));
        Street::addPerson(east(3.0F));
        Street::addPerson(east(6.0F));
    });
    CHECK(rows::choose("Run away from me"));
    CHECK_EQUAL(Flee::args[0].u, Street::person(1).handle().lo);
    CHECK(rows::choose("Which one"));
    test::press(buttons::padDown); /* from the nearest one to the next */
    test::press(buttons::cross);
    test::frames(2);
    CHECK(rows::choose("Run away from me"));
    CHECK_EQUAL(Flee::args[0].u, Street::person(2).handle().lo);
    CHECK_EQUAL(Flee::count, 2);
}

TEST(listsWhoIsNear) {
    openPage("People near me", [] {
        Street::addPerson(east(9.0F));
        Street::addPerson(east(3.0F));
    });
    CHECK(rows::choose("Which one"));
    CHECK(test::shows("(3 m)"));
    CHECK(test::shows("(9 m)"));
    CHECK(test::shows(">1/3<"));
    CHECK(rows::select("Look again"));
    Street::Entities::object(0);
    Street::addPerson(east(1.0F));
    test::press(buttons::cross);
    CHECK(test::shows("(1 m)"));
    test::press(buttons::circle);
    chooseAll();
    CHECK(!test::shows(">Which one<"));
    CHECK(test::shows(">All 3<"));
    chooseMarked();
}

TEST(pointsAtWhomTheRowsAreAbout) {
    openPage("People near me", [] {
        Street::addPerson(east(6.0F));
        Street::addPerson(east(3.0F));
    });
    CHECK_EQUAL(FakeArrows::inAFrame(), 1);
    CHECK_EQUAL(FakeArrows::shown.front().place.x, fake::playerPosition.x + 3.0F);
    chooseAll();
    CHECK_EQUAL(FakeArrows::inAFrame(), 2);
    chooseMarked();
    CHECK_EQUAL(FakeArrows::inAFrame(), 1);
    test::press(test::openCombo);
    test::frame();
    CHECK_EQUAL(FakeArrows::inAFrame(), 0);
}

TEST(friendsLoseTheirArrowAtOnce) {
    openPage("People near me", [] {
        Street::addPerson(east(3.0F));
        Group::result = playerGroup;
    });
    constexpr int32_t framesBetween = 15;
    for (int32_t i = 0; i < framesBetween; i++) {
        CHECK_EQUAL(FakeArrows::inAFrame(), 1);
        chooseAll();
        CHECK_EQUAL(FakeArrows::inAFrame(), 0);
        chooseMarked();
    }
}

TEST(leavesFriendsOutOfAll) {
    openPage("People near me", [] {
        Street::addPerson(east(3.0F));
        Street::addPerson(east(6.0F));
    });
    chooseAll();
    CHECK(rows::choose("Run away from me"));
    CHECK_EQUAL(Flee::count, 2);
    Group::result = playerGroup;
    CHECK(rows::choose("Run away from me"));
    CHECK_EQUAL(Flee::count, 2);
    chooseMarked();
    CHECK(rows::choose("Run away from me"));
    CHECK_EQUAL(Flee::count, 3);
}

TEST(remembersWhoIsFrozen) {
    openPage("People near me", [] {
        Street::addPerson(east(3.0F));
        Street::addPerson(east(6.0F));
    });
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Freeze::args[0].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Freeze::args[2].u, 1);

    /* The switch is off for the other one. */
    CHECK(rows::choose("Which one"));
    test::press(buttons::padDown); /* from the nearest one to the next */
    test::press(buttons::cross);
    test::frames(2);
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Freeze::args[0].u, Street::person(1).handle().lo);
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Freeze::args[2].u, 0);

    /* The first one stays frozen, until all are let go. */
    chooseAll();
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Freeze::args[0].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Freeze::args[2].u, 0);
    const int32_t before = Freeze::count;
    test::frames(150);
    CHECK_EQUAL(Freeze::count, before);
    chooseMarked();
}

TEST(theyFightTwoByTwo) {
    openPage("People near me", [] {
        for (int32_t i = 1; i <= 4; i++) {
            Street::addPerson(east(static_cast<float>(i)));
        }
    });
    chooseAll();
    CHECK(rows::choose("Fight each other"));
    CHECK_EQUAL(Attack::count, 4);
    CHECK_EQUAL(Attack::args[0].u, Street::person(3).handle().lo);
    CHECK_EQUAL(Attack::args[2].u, Street::person(2).handle().lo);
    chooseMarked();
}

TEST(theDriverComesToThePlayer) {
    openPage("Vehicles near me", [] {
        const Vehicle car = Street::addCar(east(5.0F));
        const Vehicle other = Street::addCar(east(20.0F));
        Street::sit(Street::addPerson(east(5.0F)), car, seats::passenger);
        Street::sit(Street::addPerson(east(5.0F)), car, seats::driver);
        Street::sit(Street::addPerson(east(20.0F)), other, seats::driver);
    });
    CHECK(rows::choose("Drive to me"));
    CHECK_EQUAL(Street::DriveTo::count, 1);
    CHECK_EQUAL(Street::DriveTo::args[0].u, Street::person(3).handle().lo);
    CHECK_EQUAL(Street::DriveTo::args[2].u, Street::person(0).handle().lo);
    CHECK(rows::choose("Everyone out"));
    CHECK(!Street::person(2).vehicle());
    CHECK(!Street::person(3).vehicle());
    CHECK(Street::person(4).vehicle());
}

TEST(whoStaysInTheCarIsPutBesideIt) {
    openPage("Vehicles near me", [] {
        const Vehicle car = Street::addCar(east(5.0F));
        Street::sit(Street::addPerson(east(5.0F)), car, seats::driver);
    });
    test::Recorded<menu::natives::pedLeaveVehicle>::use(); /* does nothing */
    CHECK(rows::choose("Everyone out"));
    test::frames(30);
    CHECK_EQUAL(Move::count, 0);
    test::frames(60);
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::args[0].u, Street::person(1).handle().lo);
}

TEST(honksUntilItIsSwitchedOff) {
    openPage("Vehicles near me", [] { Street::addCar(east(5.0F)); });
    CHECK(rows::choose("Honk"));
    test::frames(200);
    CHECK_EQUAL(Honk::count, 1);
    CHECK_EQUAL(Honk::args[2].i, -1);
    CHECK(rows::choose("Honk"));
    CHECK_EQUAL(StopHonking::count, 1);
}

TEST(aDeletedCarIsForgotten) {
    openPage("Vehicles near me", [] { Street::addCar(east(5.0F)); });
    CHECK(rows::choose("No gravity"));
    test::frames(5);
    CHECK(SetVelocity::count > 0);
    Street::Entities::object(0);
    CHECK(rows::choose("Remove"));
    CHECK(Street::isGone(Street::person(0)));
    const int32_t before = SetVelocity::count;
    test::frames(10);
    CHECK_EQUAL(SetVelocity::count, before);
}
