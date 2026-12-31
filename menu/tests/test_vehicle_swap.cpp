#include "check.hpp"
#include "fake_owned.hpp"
#include "fake_road.hpp"
#include "groups.hpp"
#include "rows.hpp"

#include "common/arrow.hpp"
#include "common/bring_vehicle.hpp"
#include "common/vehicle_swap.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/vehicle.hpp"

/* Another vehicle in the place of one that drives. */

using namespace ol;

namespace {

using Road = FakeRoad;
using Street = FakeStreet;

constexpr int32_t behindDriver = 1;
constexpr uint32_t ofStreet = 1;
constexpr uint32_t ofMission = 6;
constexpr Vec3 fast = {.y = 30.0F};

VehicleModel firstOf(VehicleKind kind) {
    return vehicleOf(groupOf(kind).entries[0]);
}

void putRest() {
    test::putRest(needs<vehicleSwapNeeds, natives::vehicleHasTrailer, natives::vehicleKeepEngine, savedVehicleNeeds,
                        Vehicle::partNeeds>);
}

/* The player in a car, with the page about new ones open. */
Vehicle driveA(VehicleKind kind, const Vec3 &speed, const char *settings = "spawn_keeps_driving=1\nspawn_clean=0\n") {
    test::start(settings);
    Road::use();
    putRest();
    const Vehicle vehicle = Road::addCar(firstOf(kind), Road::car);
    Street::sit(Player::current(), vehicle, seats::driver);
    Road::speeds[vehicle.handle().lo] = speed;
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    return vehicle;
}

/* The one that comes next to the street. */
Vehicle nextOne() {
    return Vehicle(Street::person(Street::next).handle());
}

void pick(VehicleKind kind) {
    CHECK(rows::choose("All vehicles"));
    CHECK(rows::choose(labelOf(groupOf(kind)).c_str()));
    CHECK(rows::choose(groupOf(kind).entries[0].name));
}

/* Longer than a change takes, and than it waits for room. */
void wait() {
    test::frames(300);
}

Person addRider(const Vehicle &vehicle, int32_t seat, uint32_t origin) {
    const Person rider = Street::addPerson();
    Road::setOrigin(rider, origin);
    Street::sit(rider, vehicle, seat);
    return rider;
}

bool tells(const char *text) {
    return test::game.message.find(text) != std::string::npos;
}

/* The old one drives on as if nothing had happened. */
void checkUnchanged(const Vehicle &old) {
    CHECK(Road::isThere(old));
    CHECK(Street::isIn(Player::current(), old, seats::driver));
    CHECK_EQUAL(Road::speedOf(old).y, fast.y);
    CHECK_EQUAL(old.position().y, fake::playerPosition.y);
}

} // namespace

TEST(aNewVehicleTakesOverOnTheMove) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    test::frames(12);
    checkUnchanged(old);
    CHECK(!Road::isThere(after)); /* it is not finished yet */
    CHECK(after.position().z > old.position().z + 10.0F);
    wait();
    CHECK(Street::isGone(old));
    CHECK(Road::isThere(after));
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK_EQUAL(Road::speedOf(after).y, fast.y);
    CHECK_EQUAL(after.position().x, fake::playerPosition.x);
    CHECK_EQUAL(after.position().y, fake::playerPosition.y);
    CHECK_EQUAL(after.position().z, fake::playerPosition.z);
    CHECK_EQUAL(static_cast<int32_t>(Street::carModels.size()), 1);
}

TEST(theNextOneTakesOverToo) {
    driveA(VehicleKind::Sedan, fast);
    const Vehicle second = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    const Vehicle third = nextOne();
    test::press(buttons::cross);
    wait();
    CHECK(Street::isGone(second));
    CHECK(Street::isIn(Player::current(), third, seats::driver));
    CHECK_EQUAL(Road::speedOf(third).y, fast.y);
}

TEST(standsAheadUnlessThePlayerDrives) {
    const auto standsAhead = [](const Vehicle &old) {
        const Vehicle after = nextOne();
        pick(VehicleKind::Coupe);
        wait();
        CHECK(!Street::isGone(old));
        CHECK(after.position().y > old.position().y + 5.0F);
        CHECK_EQUAL(Road::speedOf(after).y, 0.0F);
        CHECK(Street::isIn(Player::current(), after, seats::driver));
    };
    standsAhead(driveA(VehicleKind::Sedan, {}));
    standsAhead(driveA(VehicleKind::Sedan, {.y = 1.0F}));
    standsAhead(driveA(VehicleKind::Sedan, fast, "spawn_clean=0\n")); /* the switch is off at first */

    const Vehicle parked = driveA(VehicleKind::Sedan, {});
    Street::getOut(Player::current());
    standsAhead(parked);

    const Vehicle taxi = driveA(VehicleKind::Sedan, fast);
    Street::sit(Player::current(), taxi, behindDriver);
    standsAhead(taxi);
}

TEST(everybodyKeepsTheSeat) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Person beside = addRider(old, seats::passenger, ofMission);
    const Person behind = addRider(old, behindDriver, ofStreet);
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(Street::isIn(beside, after, seats::passenger));
    CHECK(Street::isIn(behind, after, behindDriver));
    CHECK(Street::isGone(old));
}

TEST(movesUpToAFreeSeat) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Person behind = addRider(old, behindDriver, ofStreet);
    Road::seatsOfNew = 2;
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(behind, after, seats::passenger));
    CHECK(Street::isGone(old));
}

TEST(strangersWithoutASeatGoWithTheOldOne) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Person stranger = addRider(old, seats::passenger, ofStreet);
    Road::seatsOfNew = 1;
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(Street::isGone(stranger));
    CHECK(Street::isGone(old));
}

TEST(friendsWithoutASeatStayInTheOldOne) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Person partner = addRider(old, seats::passenger, ofMission);
    Road::seatsOfNew = 1;
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(Street::isIn(partner, old, seats::passenger));
    CHECK(Road::isThere(old));
    CHECK_EQUAL(Road::speedOf(old).y, 0.0F);
    CHECK(old.position().y < after.position().y - 5.0F);
    CHECK(old.position().x > after.position().x);
}

TEST(stepsAsideWhenTheOtherSideHasNoRoom) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::sizeOfNew(Road::bus);
    const Vec3 middle = fake::playerPosition;
    /* A long wall just left of the old one. */
    Road::walls.push_back({
        .min = {.x = middle.x - 1.3F, .y = -100.0F, .z = 0.0F},
        .max = {.x = middle.x - 1.2F, .y = 100.0F, .z = 100.0F},
    });
    const Vehicle after = nextOne();
    pick(VehicleKind::Service);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(Street::isGone(old));
    CHECK(after.position().x - Road::bus.width > middle.x - 1.2F);
    CHECK(after.position().x < middle.x + 2.0F);
}

TEST(keepsTheOldOneWithoutRoom) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::sizeOfNew(Road::bus);
    /* Under a low bridge. */
    Road::walls.push_back({
        .min = {.x = -100.0F, .y = -100.0F, .z = Road::groundHeight + 2.5F},
        .max = {.x = 100.0F, .y = 100.0F, .z = Road::groundHeight + 3.0F},
    });
    const Vehicle after = nextOne();
    pick(VehicleKind::Service);
    wait();
    CHECK(tells("no room"));
    checkUnchanged(old);
    CHECK(Street::isGone(after));

    /* A smaller one always has room. */
    Road::sizeOfNew(Road::car);
    const Vehicle small = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), small, seats::driver));
}

TEST(waitsForRoom) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::sizeOfNew(Road::bus);
    Road::walls.push_back({
        .min = {.x = -100.0F, .y = -100.0F, .z = Road::groundHeight + 2.5F},
        .max = {.x = 100.0F, .y = 100.0F, .z = Road::groundHeight + 3.0F},
    });
    const Vehicle after = nextOne();
    pick(VehicleKind::Service);
    test::frames(45);
    CHECK(!Street::isGone(old));
    Road::walls.clear();
    wait();
    CHECK(Street::isGone(old));
    CHECK(Street::isIn(Player::current(), after, seats::driver));
}

TEST(keepsTheOldOneWhenTheNewOneDoesNotLoad) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    test::Recorded<natives::modelLoaded>::result = 0;
    pick(VehicleKind::Coupe);
    test::frames(700);
    CHECK(tells("did not load"));
    checkUnchanged(old);
    CHECK(Street::carModels.empty());
}

TEST(keepsTheOldOneWhenThePlayerCannotChangeOver) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    test::put(natives::pedIntoVehicle, +[](NativeContext * /*context*/) {});
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(tells("did not work"));
    checkUnchanged(old);
    CHECK(Street::isGone(after));
}

TEST(keepsNothingWhenThePlayerGetsOutMeanwhile) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    test::frames(12);
    Street::getOut(Player::current());
    wait();
    CHECK(Street::isGone(after));
    CHECK(Road::isThere(old));
    CHECK(!Player::current().vehicle());
}

TEST(aVehicleOfAMissionStaysBehind) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::setOrigin(old, ofMission);
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(Road::isThere(old));
    CHECK_EQUAL(Road::speedOf(old).y, 0.0F);
    CHECK(old.position().y < after.position().y - 5.0F);
}

TEST(theOldOneIsLeftWhereNothingElseStands) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::setOrigin(old, ofMission);
    const Vec3 start = old.position();
    const Vehicle follower = Road::addCar(firstOf(VehicleKind::Sedan), Road::car);
    follower.setPosition(start + Vec3{.y = -8.0F}); /* just behind */
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(old.position().y < start.y - 5.0F);
    CHECK_EQUAL(old.position().x, start.x + 3.5F);
}

TEST(changesNothingWhenTheOldOneCannotStayAnywhere) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    Road::setOrigin(old, ofMission);
    Road::walls.push_back(
        {.min = {.x = -100.0F, .y = -100.0F}, .max = {.x = 100.0F, .y = old.position().y - 3.0F, .z = 100.0F}});
    const Vehicle after = nextOne();
    pick(VehicleKind::Coupe);
    wait();
    CHECK(tells("no room"));
    checkUnchanged(old);
    CHECK(Street::isGone(after));
}

TEST(aSavedVehicleStaysBehind) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    test::put(
        natives::lastVehicle, +[](NativeContext *context) {
            const Handle first = Street::person(0).handle();
            std::memcpy(context->result, &first, sizeof first);
        });
    CHECK(rows::choose("Keep this vehicle"));
    CHECK(rows::choose("All vehicles"));
    pick(VehicleKind::Coupe);
    wait();
    CHECK(Road::isThere(old));
    CHECK(isSavedVehicle(old));
}

TEST(anOwnedVehicleStaysBehind) {
    constexpr uint32_t jason = 0x072b3ff4;
    const auto isLeft = [](uint32_t garage) {
        const Vehicle old = driveA(VehicleKind::Sedan, fast);
        FakeOwned::use();
        FakeOwned::add(5, jason, garage, infoOf(firstOf(VehicleKind::Sedan))->textKey);
        pick(VehicleKind::Coupe);
        wait();
        return !Street::isGone(old);
    };
    CHECK(isLeft(0));
    CHECK(!isLeft(1)); /* that one is in the garage, so this is another one */
}

TEST(aBoatDoesNotTakeOverOnARoad) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    pick(VehicleKind::Boat);
    wait();
    CHECK(tells("cannot go on from here"));
    checkUnchanged(old);
    CHECK(Street::carModels.empty());
}

TEST(aBoatTakesOverOnTheWater) {
    const Vehicle old = driveA(VehicleKind::Boat, fast);
    Road::hasGround = false;
    const Vehicle after = nextOne();
    pick(VehicleKind::Boat);
    wait();
    CHECK(Street::isGone(old));
    CHECK_EQUAL(Road::OnGround::count, 0);
    CHECK_EQUAL(after.position().z, fake::playerPosition.z);
    CHECK_EQUAL(Road::speedOf(after).y, fast.y);
}

TEST(aHelicopterDoesNotFallWhileItStarts) {
    const Vehicle old = driveA(VehicleKind::Helicopter, fast);
    Road::hasGround = false;
    pick(VehicleKind::Coupe);
    wait();
    CHECK(tells("cannot go on from here"));
    const Vehicle after = nextOne();
    pick(VehicleKind::Helicopter);
    test::frames(100);
    CHECK(Street::isGone(old));
    CHECK_EQUAL(Road::OnGround::count, 0);
    Road::speeds[after.handle().lo] = {.y = 30.0F, .z = -5.0F};
    test::frames(2);
    CHECK_EQUAL(Road::speedOf(after).z, 0.0F);
    CHECK_EQUAL(Road::speedOf(after).y, 30.0F);
    test::frames(600);
    Road::speeds[after.handle().lo] = {.y = 30.0F, .z = -5.0F};
    test::frames(2);
    CHECK_EQUAL(Road::speedOf(after).z, -5.0F);
}

TEST(aPlaneStartsHighAboveTheRoad) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast, "spawn_keeps_driving=1\nspawn_clean=0\nspawn_in_air=1\n");
    const Vehicle after = nextOne();
    pick(VehicleKind::Plane);
    wait();
    CHECK(Street::isGone(old));
    CHECK(Street::isIn(Player::current(), after, seats::driver));
    CHECK(after.position().z > fake::playerPosition.z + 90.0F);
    CHECK_EQUAL(Road::speedOf(after).y, 50.0F);
}

TEST(letsGoOfATrailerFirst) {
    const Vehicle old = driveA(VehicleKind::Sedan, fast);
    test::Recorded<natives::vehicleHasTrailer>::use();
    test::Recorded<natives::vehicleHasTrailer>::result = 1;
    pick(VehicleKind::Coupe);
    wait();
    CHECK(tells("Let go"));
    checkUnchanged(old);
}

/* --- For other drivers ----------------------------------------------------------------------- */

namespace {

struct Traffic {
    Vehicle car;
    Person driver;
};

Traffic openPage(uint32_t origin = ofStreet) {
    test::start();
    Road::use();
    putRest();
    test::putRest(needs<nearbyNeeds, arrowNeeds, menu::addresses::entityAttachment, menu::natives::pedDriveAround,
                        menu::natives::pedDriveTo>);
    const Vehicle car = Road::addCar(firstOf(VehicleKind::Sedan), Road::car);
    Road::setOrigin(car, origin);
    Road::speeds[car.handle().lo] = fast;
    const Person driver = addRider(car, seats::driver, ofStreet);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("What I look at"));
    CHECK(rows::choose("Vehicles near me"));
    return {.car = car, .driver = driver};
}

} // namespace

TEST(othersDriveOnInAnotherVehicle) {
    const Traffic traffic = openPage();
    const Person passenger = addRider(traffic.car, seats::passenger, ofStreet);
    const Vehicle after = nextOne();
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK(Street::isGone(traffic.car));
    CHECK(Street::isIn(traffic.driver, after, seats::driver));
    CHECK(Street::isIn(passenger, after, seats::passenger));
    CHECK_EQUAL(Road::speedOf(after).y, fast.y);
    CHECK_EQUAL(Street::DriveAround::count, 1);
    CHECK_EQUAL(Street::DriveAround::args[0].u, traffic.driver.handle().lo);
    CHECK_EQUAL(Street::DriveAround::args[2].u, after.handle().lo);

    /* The game counts it as one of a mission now, but it may change again. */
    Road::setOrigin(after, ofMission);
    const Vehicle third = nextOne();
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK(Street::isGone(after));
    CHECK(Street::isIn(traffic.driver, third, seats::driver));
}

TEST(othersGetTheChosenVehicle) {
    openPage();
    const CatalogGroup &trucks = groupOf(VehicleKind::Truck);
    CHECK(rows::choose("Their new vehicle"));
    CHECK(!test::shows(labelOf(groupOf(VehicleKind::Boat)).c_str()));
    CHECK(rows::choose(labelOf(trucks).c_str()));
    CHECK(rows::choose(trucks.entries[0].name));
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK_EQUAL(static_cast<int32_t>(Street::carModels.size()), 1);
    CHECK_EQUAL(Street::carModels[0], trucks.entries[0].id);
    CHECK(rows::choose("Their new vehicle"));
    CHECK(rows::choose("Random"));
    test::press(buttons::circle);
    CHECK(test::shows(">Random<"));
}

TEST(saysWhyTheVehicleOfAnotherStays) {
    const Traffic needed = openPage(ofMission);
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK(tells("a mission needs it"));
    CHECK(Street::isIn(needed.driver, needed.car, seats::driver));

    const Traffic parked = openPage();
    Street::getOut(parked.driver);
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK(tells("Nobody drives it"));
    CHECK(!Street::isGone(parked.car));

    const Traffic withFriend = openPage();
    addRider(withFriend.car, seats::passenger, ofMission);
    CHECK(rows::choose("Change their vehicle"));
    wait();
    CHECK(tells("a friend of yours"));
    CHECK(Street::carModels.empty());
}
