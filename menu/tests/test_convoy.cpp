#include "check.hpp"
#include "fake_plate.hpp"
#include "fake_street.hpp"
#include "groups.hpp"
#include "rows.hpp"

#include "bodyguard/bodyguard.hpp"
#include "bodyguard/trail.hpp"
#include "common/people.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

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
    test::putRest(needs<personNeeds, nearbyNeeds, Entity::moveNeeds, Person::followNeeds, Person::enterNeeds,
                        vehicleNeeds, Vehicle::engineNeeds, Entity::velocityNeeds, natives::pedAccuracy,
                        natives::entitySetPosition, menu::natives::pedDriverSkill, menu::natives::pedCombatFlag,
                        menu::natives::pedCombatAbility, menu::natives::pedCombatMovement, menu::natives::pedGroup,
                        menu::natives::pedIgnoreEvents, menu::addresses::waypoint>);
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

/* Where the menu made its cars, in turn. */
std::vector<Vec3> placesOfCars(int32_t firstCar, int32_t cars) {
    std::vector<Vec3> places;
    for (int32_t i = 0; i < cars; i++) {
        places.push_back(Entity(Street::Entities::handle(firstCar + i)).position());
    }
    return places;
}

bool areApart(const std::vector<Vec3> &places) {
    constexpr float carLength = 6.0F;
    for (size_t i = 0; i < places.size(); i++) {
        for (size_t j = 0; j < i; j++) {
            if (places[i].distance(places[j]) < carLength) {
                return false;
            }
        }
    }
    return true;
}

int32_t drivers(int32_t guards, int32_t firstCar, int32_t cars) {
    int32_t found = 0;
    for (int32_t guard = firstGuard; guard < firstGuard + guards; guard++) {
        for (int32_t car = firstCar; car < firstCar + cars; car++) {
            found += Street::isIn(Street::person(guard), Vehicle(Street::Entities::handle(car)), seats::driver) ? 1 : 0;
        }
    }
    return found;
}

int32_t carsLeft(int32_t firstCar) {
    int32_t left = 0;
    for (int32_t slot = firstCar; slot < Street::next; slot++) {
        left += Street::isGone(Entity(Street::Entities::handle(slot))) ? 0 : 1;
    }
    return left;
}

/* How far behind the player the last car is told to drive. */
int64_t farthestPlace(int32_t frames) {
    int64_t farthest = 0;
    for (int32_t i = 0; i < frames; i++) {
        test::frame();
        farthest = std::max(farthest, Street::Follow::args[8].i);
    }
    return farthest;
}

void changeNumber(int32_t steps) {
    CHECK(rows::select("How many vehicles"));
    for (int32_t i = 0; i < (steps < 0 ? -steps : steps); i++) {
        test::press(steps < 0 ? buttons::padLeft : buttons::padRight);
    }
}

} // namespace

TEST(remembersTheRoadBehind) {
    const auto anywhere = [](const Vec3 & /*place*/) { return true; };
    Trail trail;
    CHECK(!trail.behind({}, 10.0F, anywhere));
    for (int32_t i = 0; i <= 100; i++) {
        trail.follow({.position = {.x = static_cast<float>(i)}, .forward = {.x = 1.0F}});
    }
    const Trail::Point *const point = trail.behind({.x = 100.0F}, 25.0F, anywhere);
    CHECK(point != nullptr);
    CHECK_EQUAL(point->position.x, 70.0F);
    const auto farBack = [](const Vec3 &place) { return place.x < 55.0F; };
    CHECK_EQUAL(trail.behind({.x = 100.0F}, 25.0F, farBack)->position.x, 50.0F);
    CHECK(!trail.behind({.x = 100.0F}, 101.0F, anywhere));
    trail.follow({.position = {.x = 900.0F}, .forward = {.x = 1.0F}}); /* a teleport */
    CHECK(!trail.behind({.x = 910.0F}, 20.0F, anywhere));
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
    const std::string settings = "convoy_vehicles=2\ngarage_slot=2\ngarage0=" + saved(VehicleModel::Granger) +
                                 "\ngarage1=" + saved(VehicleModel::Baller) + "\ngarage_plate1=GUARDS\n";
    driveWithGuards(4, settings.c_str());
    FakePlate::use("CC9  91A");
    test::putRest(needs<Vehicle::partNeeds>);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    CHECK_EQUAL(Street::carModels.size(), 2);
    CHECK_EQUAL(Street::carModels.at(0), static_cast<uint64_t>(VehicleModel::Baller));
    CHECK_EQUAL(Street::carModels.at(1), static_cast<uint64_t>(VehicleModel::Granger));
    CHECK_EQUAL(FakePlate::kept(), "GUARDS");
    toggleConvoy();
    test::frames(60);
}

TEST(eightCarsFollowInALine) {
    constexpr int32_t cars = 8;
    constexpr int32_t firstCar = firstGuard + cars;
    driveWithGuards(cars, "convoy_amount=8\nconvoy_riders=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    const int64_t farthest = farthestPlace(1000);
    CHECK_EQUAL(Street::carModels.size(), cars);
    CHECK_EQUAL(drivers(cars, firstCar, cars), cars);
    CHECK(areApart(placesOfCars(firstCar, cars)));
    CHECK_EQUAL(Street::Follow::count, cars); /* one order each */
    CHECK_EQUAL(farthest, 80);
    test::frames(400);
    CHECK_EQUAL(Street::carModels.size(), cars);
    toggleConvoy();
    test::frames(60);
    CHECK_EQUAL(carsLeft(firstCar), 0);
}

TEST(aLongLineIsShortened) {
    constexpr int32_t cars = 8;
    driveWithGuards(cars, "convoy_amount=8\nconvoy_riders=1\nconvoy_spacing=40\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    CHECK_EQUAL(farthestPlace(1000), 160);
    toggleConvoy();
    test::frames(60);
}

TEST(aMixedConvoyHasDifferentCars) {
    constexpr int32_t cars = 6;
    driveWithGuards(cars, "convoy_amount=8\nconvoy_riders=1\nconvoy_vehicles=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(1000);
    CHECK_EQUAL(Street::carModels.size(), cars);
    bool areAlike = true;
    for (const uint64_t model : Street::carModels) {
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(model));
        CHECK(info && info->kind <= VehicleKind::Van);
        areAlike = areAlike && model == Street::carModels.front();
    }
    CHECK(!areAlike);
    toggleConvoy();
    test::frames(60);
}

TEST(theConvoyTakesAnyModelForRoads) {
    driveWithGuards(1);
    const CatalogGroup &pickups = groupOf(VehicleKind::Pickup);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    CHECK(rows::choose("What they drive"));
    CHECK(rows::choose(labelOf(pickups).c_str()));
    CHECK(rows::choose(pickups.entries[0].name));
    CHECK(test::game.message.find(pickups.entries[0].name) != std::string::npos);
    test::frames(400);
    CHECK_EQUAL(Street::carModels.back(), pickups.entries[0].id);

    /* Another choice replaces what they have. */
    CHECK(rows::choose("Convoy & chauffeur"));
    CHECK(rows::choose("What they drive"));
    const int32_t before = Street::next;
    CHECK(rows::choose("Same as mine"));
    test::frames(400);
    CHECK_EQUAL(Street::next, before + 1);
    CHECK(Street::isGone(Entity(Street::Entities::handle(before - 1))));
    test::frames(60);
}

TEST(aModelThatCannotDriveIsDropped) {
    const std::string settings = "convoy=1\nconvoy_vehicles=3\nconvoy_model=" + saved(VehicleModel::Marquis) + "\n";
    driveWithGuards(1, settings.c_str());
    test::frames(400);
    CHECK_EQUAL(Street::carModels.size(), 1);
    CHECK_EQUAL(Street::carModels.front(), static_cast<uint64_t>(VehicleModel::Granger));
}

TEST(theNumberOfCarsChangesWhileTheyDrive) {
    constexpr int32_t guards = 8;
    constexpr int32_t firstCar = firstGuard + guards;
    driveWithGuards(guards, "convoy_riders=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(800);
    CHECK_EQUAL(carsLeft(firstCar), 4); /* with two in each */
    changeNumber(-2);
    test::frames(800);
    CHECK_EQUAL(carsLeft(firstCar), 2);
    CHECK_EQUAL(drivers(guards, firstCar, 2), 2);
    changeNumber(6);
    test::frames(1500);
    CHECK_EQUAL(carsLeft(firstCar), guards); /* now everybody drives */
    CHECK_EQUAL(drivers(guards, firstCar, Street::next - firstCar), guards);
    toggleConvoy();
    test::frames(60);
    CHECK_EQUAL(carsLeft(firstCar), 0);
}

TEST(bodyguardsComeForAllSeats) {
    driveWithGuards(1, "convoy_amount=3\nconvoy_riders=2\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    CHECK(rows::choose("Get enough bodyguards"));
    CHECK_EQUAL(test::game.message, "5 bodyguards are coming.");
    test::frames(800);
    CHECK_EQUAL(Street::carModels.size(), 3);
    CHECK_EQUAL(Street::next, 1 + 6 + 3);
    CHECK(rows::choose("Get enough bodyguards"));
    CHECK_EQUAL(test::game.message, "You have enough bodyguards for these vehicles.");
    toggleConvoy();
    test::frames(60);
}

TEST(noCarStaysWhenTheMenuLeaves) {
    driveWithGuards(4);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    CHECK_EQUAL(carsLeft(5), 2);
    for (int32_t i = 0; i < 100 && !convoyFeature.stop(); i++) {
        test::frame();
    }
    CHECK(convoyFeature.stop());
    CHECK_EQUAL(carsLeft(5), 0);
}

TEST(noCarsComeForABoat) {
    const Vehicle boat = driveWithGuards(1);
    Street::useModel(VehicleModel::Marquis);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    CHECK(Street::carModels.empty());
    CHECK(!Street::isGone(boat));
    Street::useModel(VehicleModel::Granger);
    test::frames(100);
    CHECK_EQUAL(Street::carModels.size(), 1);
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

TEST(aBrokenCarIsReplaced) {
    driveWithGuards(1);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    const Vehicle broken(Street::Entities::handle(2));
    for (int32_t i = 0; i <= 20; i++) {
        Street::place(0, fake::playerPosition + Vec3{.x = 5.0F * static_cast<float>(i)});
        test::frames(5);
    }
    CHECK(!Street::isGone(broken));
    test::frames(2000);
    CHECK(Street::isGone(broken));
    CHECK_EQUAL(Street::next, 4);
    toggleConvoy();
    test::frames(60);
}

TEST(carsDoNotCatchUpWhereThePlayerLooks) {
    using Move = test::Recorded<natives::entitySetPosition>;
    static Vec3 looking;
    driveWithGuards(1);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    for (int32_t i = 0; i <= 20; i++) {
        Street::place(0, fake::playerPosition + Vec3{.x = 5.0F * static_cast<float>(i)});
        test::frames(5);
    }
    looking = {.x = -1.0F}; /* back along the road, from far ahead */
    test::put(addresses::cameraForward, &looking);
    test::put(
        natives::cameraPosition, +[](NativeContext *context) {
            const Vec3 place = fake::playerPosition + Vec3{.x = 105.0F};
            std::memcpy(context->result, &place, sizeof place);
        });
    Move::use();
    test::frames(600);
    CHECK_EQUAL(Move::count, 0);
    looking = {.x = 1.0F};
    test::frames(60);
    CHECK_EQUAL(Move::count, 1);
    toggleConvoy();
    test::frames(60);
}

TEST(anOrderThatIsForgottenIsGivenAgain) {
    constexpr uint64_t isOver = 7;
    driveWithGuards(1);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    test::frames(400);
    CHECK_EQUAL(Street::Follow::count, 1);
    Street::setObedient(false);
    test::frames(40);
    CHECK_EQUAL(Street::Follow::count, 2);
    test::frames(20); /* some time to begin */
    CHECK_EQUAL(Street::Follow::count, 2);
    Street::setObedient(true);
    test::frames(300);
    CHECK_EQUAL(Street::Follow::count, 2);
    Street::OrderState::result = isOver;
    test::frames(30);
    CHECK_EQUAL(Street::Follow::count, 3);
    Street::OrderState::result = 0;

    /* It has the order, but stands there while the player leaves. */
    Street::place(0, fake::playerPosition + Vec3{.x = 40.0F});
    test::frames(60);
    CHECK_EQUAL(Street::Follow::count, 3);
    test::frames(120);
    CHECK_EQUAL(Street::Follow::count, 4);
    toggleConvoy();
    test::frames(60);
}

TEST(guardsWaitForTheirCarWithoutTheCrew) {
    using Join = test::Recorded<natives::pedJoinCrew>;
    using Leave = test::Recorded<natives::pedLeaveCrew>;
    constexpr int32_t guards = 3;
    const Vehicle mine = driveWithGuards(guards, "convoy_amount=3\nconvoy_riders=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    Join::use();
    Leave::use();
    toggleConvoy();
    test::frames(30);
    CHECK_EQUAL(Leave::count, guards);
    CHECK_EQUAL(Join::count, 0);
    test::frames(600);
    CHECK_EQUAL(drivers(guards, firstGuard + guards, guards), guards);
    CHECK_EQUAL(Join::count, 0);
    CHECK(!Street::isIn(Street::person(firstGuard), mine, seats::passenger));
    toggleConvoy();
    test::frames(60);
}

TEST(guardsLeftBehindRideWithTheOthers) {
    constexpr int32_t firstCar = 3;
    driveWithGuards(2, "convoy_amount=2\nconvoy_riders=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    for (int32_t i = 0; i < 200 && Street::next == firstCar; i++) {
        test::frame();
    }
    CHECK_EQUAL(Street::next, firstCar + 1);
    test::Recorded<natives::modelLoaded>::result = 0; /* the next one takes long */
    test::frames(300);
    CHECK(!Street::person(firstGuard + 1).vehicle());
    Street::place(firstGuard + 1, fake::playerPosition + Vec3{.x = 60.0F});
    test::frames(300);
    const Vehicle car(Street::Entities::handle(firstCar));
    CHECK(Street::isIn(Street::person(firstGuard), car, seats::driver));
    CHECK(Street::isIn(Street::person(firstGuard + 1), car, seats::passenger));
    toggleConvoy();
    test::frames(60);
}

TEST(whoeverSitsAtTheWheelDrives) {
    constexpr int32_t firstCar = 3;
    driveWithGuards(2, "convoy_amount=2\nconvoy_riders=1\n");
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    for (int32_t i = 0; i < 200 && Street::next == firstCar; i++) {
        test::frame();
    }
    const Vehicle car(Street::Entities::handle(firstCar));
    Street::sit(Street::person(firstGuard + 1), car, seats::driver);
    test::frames(800);
    CHECK(Street::isIn(Street::person(firstGuard + 1), car, seats::driver));
    CHECK_EQUAL(drivers(2, firstCar, 2), 2);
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

TEST(guardsShareWhenACarDoesNotLoad) {
    driveWithGuards(4);
    CHECK(rows::choose("Convoy & chauffeur"));
    toggleConvoy();
    for (int32_t i = 0; i < 100 && Street::next < 6; i++) {
        test::frame();
    }
    CHECK_EQUAL(Street::next, 6);
    const Vehicle car(Street::Entities::handle(5));
    test::Recorded<natives::modelLoaded>::result = 0;
    test::frames(1000);
    CHECK_EQUAL(test::game.message, "Another vehicle did not load. Your bodyguards share the ones they have.");
    for (int32_t i = 0; i < 4; i++) {
        CHECK(Street::isIn(Street::person(firstGuard + i), car, seats::driver + i));
    }
    CHECK_EQUAL(Street::next, 6);
    toggleConvoy();
    test::frames(60);
    CHECK(Street::isGone(car));
}

TEST(theConvoyEndsWhenNoCarLoads) {
    driveWithGuards(2);
    CHECK(rows::choose("Convoy & chauffeur"));
    test::Recorded<natives::modelLoaded>::result = 0;
    toggleConvoy();
    test::frames(400);
    CHECK_EQUAL(test::game.message, "The vehicle for your bodyguards did not load. Try another one.");
    test::Recorded<natives::modelLoaded>::result = 1;
    test::frames(200);
    CHECK_EQUAL(Street::next, 3);
}
