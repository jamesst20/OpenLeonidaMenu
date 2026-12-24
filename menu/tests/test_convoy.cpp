#include "check.hpp"
#include "fake_street.hpp"

#include "bodyguard/trail.hpp"
#include "common/people.hpp"

/* Guards in cars of their own, and the chauffeur. */

using namespace ol;

namespace {

using Street = FakeStreet;

constexpr int32_t firstGuard = 1; /* the slot after the player's car */

Player player() {
    return Player::current();
}

/* The player drives the first car, with some guards next to it. */
Vehicle driveWithGuards(int32_t guards) {
    test::start();
    Street::use();
    test::openMenu();
    CHECK(test::choose("Bodyguard Menu"));
    test::putRest(needs<personNeeds, Person::followNeeds, Person::enterNeeds, vehicleNeeds, Vehicle::engineNeeds,
                        natives::pedAccuracy, natives::entitySetPosition, menu::natives::pedDriverSkill,
                        menu::natives::pedCombatFlag, menu::natives::pedCombatMovement, menu::natives::pedGroup,
                        menu::natives::pedIgnoreEvents, menu::addresses::waypoint>);
    const Vehicle car = Street::addCar();
    for (int32_t i = 0; i < guards; i++) {
        CHECK(test::choose("Spawn bodyguard(s)"));
        test::frames(10);
    }
    CHECK_EQUAL(Street::next, guards + 1);
    Street::sit(player(), car, seats::driver);
    return car;
}

void toggleConvoy() {
    CHECK(test::choose("Follow my car in their own"));
}

} // namespace

TEST(remembersTheRoadBehind) {
    Trail trail;
    CHECK(!trail.behind({}, 10.0F));
    for (int32_t i = 0; i <= 100; i++) {
        trail.follow({.position = {.x = static_cast<float>(i)}, .forward = {.x = 1.0F}});
    }
    const Trail::Point *const point = trail.behind({.x = 100.0F}, 25.0F);
    CHECK(point != nullptr);
    CHECK_EQUAL(point->position.x, 70.0F);
    CHECK(!trail.behind({.x = 100.0F}, 101.0F));
    trail.follow({.position = {.x = 900.0F}, .forward = {.x = 1.0F}}); /* a teleport */
    CHECK(!trail.behind({.x = 910.0F}, 20.0F));
}

TEST(guardsFollowInTheirOwnCar) {
    const Vehicle mine = driveWithGuards(2);
    CHECK(test::choose("Convoy"));
    toggleConvoy();
    test::frames(60);
    CHECK_EQUAL(Street::next, 4);
    const Vehicle car(Street::Entities::handle(3));
    test::frames(400);
    CHECK_EQUAL(Street::next, 4);
    CHECK(Street::isIn(Street::person(firstGuard), car, seats::driver));
    CHECK(Street::isIn(Street::person(firstGuard + 1), car, seats::passenger));
    CHECK_EQUAL(Street::Follow::count, 1);
    CHECK_EQUAL(Street::Follow::args[0].u, Street::person(firstGuard).handle().lo);
    CHECK_EQUAL(Street::Follow::args[2].u, car.handle().lo);
    CHECK_EQUAL(Street::Follow::args[4].u, mine.handle().lo);

    /* They get out with the player, and in again. */
    Street::getOut(player());
    test::frames(60);
    CHECK(!Street::person(firstGuard).vehicle());
    CHECK(!Street::isGone(car));
    Street::sit(player(), mine, seats::driver);
    test::frames(400);
    CHECK(Street::isIn(Street::person(firstGuard), car, seats::driver));
    CHECK_EQUAL(Street::Follow::count, 2);

    toggleConvoy();
    test::frames(60);
    CHECK(!Street::person(firstGuard).vehicle());
    CHECK(Street::isGone(car));
    CHECK(!Street::isGone(mine));
}

TEST(aCarWithoutItsDriverIsReplaced) {
    driveWithGuards(2);
    CHECK(test::choose("Convoy"));
    toggleConvoy();
    test::frames(400);
    const Vehicle first(Street::Entities::handle(3));
    Street::person(firstGuard).remove();
    test::frames(400);
    CHECK(Street::isGone(first));
    CHECK_EQUAL(Street::next, 5);
    CHECK(Street::isIn(Street::person(firstGuard + 1), Vehicle(Street::Entities::handle(4)), seats::driver));
    toggleConvoy();
    test::frames(60);
}

TEST(guardsWalkOffWhenTheyAreSentAway) {
    using Leave = test::Recorded<natives::pedLeaveCrew>;
    using Wander = test::Recorded<menu::natives::pedWander>;
    using Invincible = test::Recorded<natives::entityInvincible>;
    static std::array<uint8_t, 0x20> member;
    driveWithGuards(1);
    Street::Entities::listAs(EntityKind::Person);
    member = {};
    member[0x18] = 1; /* in the crew with the number 0, like the player */
    test::put(menu::addresses::crewMember, +[](uint32_t /*id*/) { return member.data(); });
    test::put(menu::values::crewMemberCrew, 0x14);
    test::put(menu::values::crewMemberCrews, 0x18);
    Leave::use();
    Wander::use();
    Invincible::use();
    CHECK(test::choose("Send away"));
    CHECK_EQUAL(Leave::args[0].u, Street::person(firstGuard).handle().lo);
    CHECK_EQUAL(Wander::args[0].u, Street::person(firstGuard).handle().lo);
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK(!Street::isGone(Street::person(firstGuard)));

    CHECK(test::choose("Delete all bodyguards"));
    CHECK(!Street::isGone(Street::person(firstGuard)));
}

TEST(theChauffeurTakesTheWheelAndGivesItBack) {
    const Vehicle car = driveWithGuards(0);
    CHECK(test::choose("Chauffeur"));
    CHECK(test::select("Drive me"));
    test::press(buttons::padRight);
    CHECK(test::choose("Call a chauffeur"));
    test::frames(40);
    const Person driver = Street::person(1);
    CHECK(Street::isIn(driver, car, seats::driver));
    CHECK(Street::isIn(player(), car, 1));
    CHECK_EQUAL(Street::DriveAround::count, 1);
    CHECK(test::select("Driving style"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Street::DriveAround::count, 2);
    CHECK_EQUAL(Street::DriveAround::args[4].f, 25.0F);

    CHECK(test::choose("Send away"));
    test::frames(40);
    CHECK(Street::isGone(driver));
    CHECK(Street::isIn(player(), car, seats::driver));
}
