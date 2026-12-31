#include "check.hpp"
#include "fake_road.hpp"
#include "groups.hpp"
#include "rows.hpp"

#include "common/vehicle_swap.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/partner_seat.hpp"
#include "vehicle/vehicle.hpp"

#include <cstring>
#include <string>

/* Jason or Lucia comes along in a new vehicle. */

using namespace ol;

namespace {

using Road = FakeRoad;
using Street = FakeStreet;
using SetFlag = test::Recorded<natives::pedSetFlag>;

constexpr int32_t behindDriver = 1;
Person partner;

void openVehicles(const char *settings = "spawn_with_partner=1\n") {
    test::start((std::string("spawn_clean=0\n") + settings).c_str());
    Road::use();
    SetFlag::use();
    partner = Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
    test::put(
        menu::natives::partnerPed, +[](NativeContext *context) {
            const Handle handle = partner.handle();
            std::memcpy(context->result, &handle, sizeof handle);
        });
    test::putRest(needs<partnerSeat::needed, vehicleSwapNeeds, natives::vehicleHasTrailer, natives::vehicleKeepEngine,
                        savedVehicleNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
}

/* The one that comes next to the street. */
Vehicle nextOne() {
    return Vehicle(Street::person(Street::next).handle());
}

Vehicle get(VehicleKind kind = VehicleKind::Coupe) {
    const Vehicle vehicle = nextOne();
    CHECK(rows::choose("All vehicles"));
    CHECK(rows::choose(labelOf(groupOf(kind)).c_str()));
    CHECK(rows::choose(groupOf(kind).entries[0].name));
    test::frames(60);
    return vehicle;
}

Vehicle getAnother() {
    const Vehicle vehicle = nextOne();
    test::press(buttons::cross);
    test::frames(60);
    return vehicle;
}

} // namespace

TEST(thePartnerSitsBesideThePlayerInANewVehicle) {
    openVehicles();
    const Vehicle car = get();
    CHECK(Street::isIn(Player::current(), car, seats::driver));
    CHECK(Street::isIn(partner, car, seats::passenger));
}

TEST(thePartnerComesOutOfTheOldVehicleToo) {
    openVehicles();
    const Vehicle first = get();
    const Vehicle second = getAnother();
    CHECK(Street::isIn(Player::current(), second, seats::driver));
    CHECK(Street::isIn(partner, second, seats::passenger));
    CHECK(Street::isGone(first));
}

TEST(aVehicleWithThePartnerInItIsNotRemovedBeforeTheyAreOut) {
    openVehicles();
    const Vehicle first = get();
    Street::getOut(Player::current()); /* the partner still sits in it */
    const Vehicle second = nextOne();
    test::press(buttons::cross);
    CHECK(!Street::isGone(first));
    test::frames(60);
    CHECK(Street::isIn(partner, second, seats::passenger));
    CHECK(Street::isGone(first));
}

TEST(theLastOneIsNotRemovedWithThePartnerInIt) {
    openVehicles();
    const Vehicle car = get();
    Street::getOut(Player::current());
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Remove the last one I got"));
    CHECK(!Street::isGone(car));
    CHECK_EQUAL(test::game.message, "There is nothing to remove, or you or your partner are in it.");
    Street::getOut(partner);
    CHECK(rows::choose("Remove the last one I got"));
    CHECK(Street::isGone(car));
}

TEST(thePartnerIsNotLostWithoutASeat) {
    openVehicles();
    const Vehicle first = get();
    Road::seatsOfNew = 1;
    const Vehicle second = getAnother();
    CHECK(Street::isIn(Player::current(), second, seats::driver));
    CHECK_EQUAL(test::game.message, "There is no seat for your partner.");
    CHECK(Street::isIn(partner, first, seats::passenger));
    CHECK(!Street::isGone(first));
}

TEST(thePartnerStaysWhereTheyAreWhenNotWithThePlayer) {
    const auto staysOut = [] {
        const Vehicle car = get();
        CHECK(Street::isIn(Player::current(), car, seats::driver));
        CHECK(!Street::isIn(partner, car, seats::passenger));
    };
    openVehicles();
    Street::place(Road::slotOf(partner), fake::playerPosition + Vec3{.x = 60.0F});
    staysOut();

    openVehicles();
    Street::sit(partner, Road::addCar(VehicleModel::Baller, Road::car), seats::driver); /* on their own way */
    staysOut();

    openVehicles();
    test::Recorded<natives::entityHealth>::result = 0;
    staysOut();

    openVehicles("");
    staysOut();

    openVehicles();
    partner = {}; /* the story has none now */
    staysOut();
}

TEST(nobodyGetsInWhenThePlayerDoesNot) {
    openVehicles("spawn_inside=0\nspawn_with_partner=1\n");
    const Vehicle car = nextOne();
    CHECK(rows::choose("All vehicles"));
    CHECK(rows::choose(labelOf(groupOf(VehicleKind::Coupe)).c_str()));
    CHECK(rows::choose(groupOf(VehicleKind::Coupe).entries[0].name));
    test::frames(60);
    CHECK(car);
    CHECK(!Street::isIn(Player::current(), car, seats::driver));
    CHECK(!Street::isIn(partner, car, seats::passenger));
}

TEST(comesFromAnySeatOfAVehicleThatIsNotTheirs) {
    openVehicles();
    Street::sit(partner, Road::addCar(VehicleModel::Baller, Road::car), behindDriver);
    const Vehicle car = get();
    CHECK(Street::isIn(partner, car, seats::passenger));
}

TEST(thePartnerIsFreeToTakeTheWheelAfterGettingOut) {
    openVehicles();
    get();
    const int32_t calls = SetFlag::count;
    test::frames(3);
    CHECK_EQUAL(SetFlag::count, calls);
    Street::getOut(partner);
    test::frames(3);
    CHECK_EQUAL(SetFlag::count, calls + 1);
    CHECK_EQUAL(SetFlag::args[0].u, partner.handle().lo);
    CHECK_EQUAL(SetFlag::args[3].u, 0U);
}

TEST(thePartnerIsFreeToTakeTheWheelAfterTheMenuLeft) {
    openVehicles();
    get();
    const int32_t calls = SetFlag::count;
    CHECK(spawnFeature.stop());
    CHECK_EQUAL(SetFlag::count, calls + 1);
    CHECK_EQUAL(SetFlag::args[0].u, partner.handle().lo);
    CHECK_EQUAL(SetFlag::args[3].u, 0U);
}
