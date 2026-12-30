#include "check.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include "bodyguard/trail.hpp"
#include "common/people.hpp"

#include <string>

/* Guards in cars of their own, and the chauffeur. */

using namespace ol;

namespace {

using Street = FakeStreet;

constexpr int32_t firstGuard = 1; /* the slot after the player's car */

Player player() {
    return Player::current();
}

/* The player drives the first car, with some guards next to it. */
Vehicle driveWithGuards(int32_t guards, const char *settings = nullptr) {
    test::start(settings);
    Street::use();
    test::openMenu();
    CHECK(rows::choose("People"));
    test::putRest(
        needs<personNeeds, nearbyNeeds, Entity::moveNeeds, Person::followNeeds, Person::enterNeeds, vehicleNeeds,
              Vehicle::engineNeeds, natives::pedAccuracy, natives::entitySetPosition, menu::natives::pedDriverSkill,
              menu::natives::pedCombatFlag, menu::natives::pedCombatAbility, menu::natives::pedCombatMovement,
              menu::natives::pedGroup, menu::natives::pedIgnoreEvents, menu::addresses::waypoint>);
    const Vehicle car = Street::addCar();
    for (int32_t i = 0; i < guards; i++) {
        CHECK(rows::choose("Get bodyguards"));
        test::frames(10);
    }
    CHECK_EQUAL(Street::next, guards + 1);
    Street::sit(player(), car, seats::driver);
    return car;
}

/* A model as the settings keep it. */
std::string saved(VehicleModel model) {
    const std::string digits = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
    std::string text;
    for (const uint32_t half :
         {static_cast<uint32_t>(model), static_cast<uint32_t>(static_cast<uint64_t>(model) >> 32U)}) {
        for (int32_t shift = 30; shift >= 0; shift -= 6) {
            text += digits[(half >> static_cast<uint32_t>(shift)) & 0x3fU];
        }
    }
    return text;
}

void toggleConvoy() {
    CHECK(rows::choose("Follow me in their own vehicles"));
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
    CHECK(rows::choose("Convoy & chauffeur"));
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
    CHECK(rows::choose("Convoy & chauffeur"));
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

TEST(guardsTakeACarFromTheStreet) {
    const Vehicle mine = driveWithGuards(2);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    CHECK(rows::choose("Take the nearest empty vehicle"));
    CHECK_EQUAL(test::game.message, "There is no empty vehicle nearby.");
    test::frames(400);
    const Vehicle first(Street::Entities::handle(3));
    CHECK(Street::isIn(Street::person(firstGuard), first, seats::driver));

    const Vec3 near = fake::playerPosition + Vec3{.x = 10.0F};
    const Vehicle parked = Street::addParkedCar(near);
    CHECK(rows::choose("Take the nearest empty vehicle"));
    test::frames(400);
    CHECK(Street::isGone(first));
    CHECK(Street::isIn(Street::person(firstGuard), parked, seats::driver));
    CHECK(Street::isIn(Street::person(firstGuard + 1), parked, seats::passenger));
    CHECK_EQUAL(Street::Follow::args[2].u, parked.handle().lo);
    CHECK_EQUAL(Street::Follow::args[4].u, mine.handle().lo);

    CHECK(rows::choose("Take the nearest empty vehicle"));
    CHECK_EQUAL(test::game.message, "You need another bodyguard for another vehicle.");

    /* It stays on the street. */
    toggleConvoy();
    test::frames(60);
    CHECK(!Street::person(firstGuard).vehicle());
    CHECK(!Street::isGone(parked));
}

TEST(guardsTakeCarsFromTheGarage) {
    const std::string settings = "convoy_model=7\ngarage_slot=2\ngarage0=" + saved(VehicleModel::Granger) +
                                 "\ngarage1=" + saved(VehicleModel::Baller) + "\n";
    driveWithGuards(4, settings.c_str());
    test::put(addresses::vehicleLook, +[](uint32_t) -> uintptr_t { return 0; });
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    CHECK_EQUAL(Street::carModels.size(), 2);
    CHECK_EQUAL(Street::carModels.at(0), static_cast<uint64_t>(VehicleModel::Baller));
    CHECK_EQUAL(Street::carModels.at(1), static_cast<uint64_t>(VehicleModel::Granger));
    toggleConvoy();
    test::frames(60);
}

TEST(lostCarsCatchUpOnlyWhenTheyShould) {
    using Move = test::Recorded<natives::entitySetPosition>;
    driveWithGuards(1);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    CHECK(rows::choose("Catch up when they fall behind"));
    test::frames(400);
    for (int32_t i = 0; i <= 60; i++) { /* the player drives away */
        Street::place(0, fake::playerPosition + Vec3{.x = 5.0F * static_cast<float>(i)});
        test::frames(5);
    }
    Move::use();
    test::frames(400);
    CHECK_EQUAL(Move::count, 0);
    CHECK(rows::choose("Catch up when they fall behind"));
    test::frames(60);
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::args[0].u, Street::Entities::handle(2).lo);
    toggleConvoy();
    test::frames(60);
}

TEST(aStuckCarCatchesUpEarlier) {
    using Move = test::Recorded<natives::entitySetPosition>;
    driveWithGuards(1);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    for (int32_t i = 0; i <= 20; i++) { /* only 100 metres */
        Street::place(0, fake::playerPosition + Vec3{.x = 5.0F * static_cast<float>(i)});
        test::frames(5);
    }
    Move::use();
    test::frames(120);
    CHECK_EQUAL(Move::count, 0);
    test::frames(400);
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::args[0].u, Street::Entities::handle(2).lo);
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
    test::put(menu::addresses::crewMember, +[](uint32_t /*id*/) { return reinterpret_cast<uintptr_t>(member.data()); });
    test::put(menu::values::crewMemberCrew, 0x14);
    test::put(menu::values::crewMemberCrews, 0x18);
    Leave::use();
    Wander::use();
    Invincible::use();
    CHECK(rows::choose("Send everybody away"));
    CHECK_EQUAL(Leave::args[0].u, Street::person(firstGuard).handle().lo);
    CHECK_EQUAL(Wander::args[0].u, Street::person(firstGuard).handle().lo);
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK(!Street::isGone(Street::person(firstGuard)));

    CHECK(rows::choose("Remove all bodyguards"));
    CHECK(!Street::isGone(Street::person(firstGuard)));
}

TEST(theChauffeurTakesTheWheelAndGivesItBack) {
    const Vehicle car = driveWithGuards(0);
    CHECK(rows::choose("Convoy & chauffeur"));
    CHECK(rows::select("Drive me"));
    test::press(buttons::padRight);
    CHECK(rows::choose("Call a chauffeur"));
    test::frames(40);
    const Person driver = Street::person(1);
    CHECK(Street::isIn(driver, car, seats::driver));
    CHECK(Street::isIn(player(), car, 1));
    CHECK_EQUAL(Street::DriveAround::count, 1);
    CHECK(rows::select("Driving style"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Street::DriveAround::count, 2);
    CHECK_EQUAL(Street::DriveAround::args[4].f, 25.0F);

    CHECK(rows::choose("Send the chauffeur away"));
    test::frames(40);
    CHECK(Street::isGone(driver));
    CHECK(Street::isIn(player(), car, seats::driver));
}

TEST(everybodyGetsOutWhenACarDoesNotLoad) {
    driveWithGuards(4);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    for (int32_t i = 0; i < 100 && Street::next < 6; i++) {
        test::frame();
    }
    CHECK_EQUAL(Street::next, 6);
    const Vehicle car(Street::Entities::handle(5));
    test::Recorded<natives::modelLoaded>::result = 0;
    Street::sit(Street::person(firstGuard), car, seats::driver);
    test::frames(600);
    CHECK_EQUAL(test::game.message, "The vehicle for your bodyguards did not load. Try another one.");
    CHECK(!Street::person(firstGuard).vehicle());
    CHECK(Street::isGone(car));
}
