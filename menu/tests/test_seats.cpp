#include "check.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

/* Moving to another seat of the same vehicle. */

using namespace ol;

namespace {

using ShiftSeat = test::Recorded<menu::natives::pedShiftSeat>;
using SetFlag = test::Recorded<natives::pedSetFlag>;

constexpr int32_t behindDriver = 1;
constexpr int32_t behindPassenger = 2;

/* In a car with four seats, with the page about them open. */
Vehicle sitAt(int32_t seat) {
    test::start();
    FakeStreet::use();
    ShiftSeat::use();
    SetFlag::use();
    test::putRest(needs<Person::enterNeeds, Vehicle::seatNeeds>);
    const Vehicle car = FakeStreet::addCar();
    FakeStreet::sit(Player::current(), car, seat);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Vehicles"));
    return car;
}

void putSomebodyAt(const Vehicle &car, int32_t seat) {
    FakeStreet::next++;
    FakeStreet::sit(FakeStreet::person(FakeStreet::next - 1), car, seat);
}

} // namespace

TEST(climbsOverToTheSeatBeside) {
    constexpr int32_t seatsAndBeside[][2] = {
        {seats::driver, seats::passenger},
        {seats::passenger, seats::driver},
        {behindDriver, behindPassenger},
        {behindPassenger, behindDriver},
    };
    for (const auto &[seat, beside] : seatsAndBeside) {
        const Vehicle car = sitAt(seat);
        CHECK(rows::choose("Climb over to the seat beside me"));
        CHECK_EQUAL(ShiftSeat::count, 1);
        CHECK_EQUAL(ShiftSeat::args[2].u, car.handle().lo);
        CHECK_EQUAL(ShiftSeat::args[4].i, beside);
    }
}

TEST(staysAPassengerUntilThePlayerGetsOut) {
    const Vehicle car = sitAt(seats::driver);
    CHECK(rows::choose("Climb over to the seat beside me"));
    CHECK_EQUAL(SetFlag::args[3].u, 1);
    FakeStreet::sit(Player::current(), car, seats::passenger);
    const int32_t calls = SetFlag::count;
    test::frames(3);
    CHECK_EQUAL(SetFlag::count, calls);
    FakeStreet::getOut(Player::current());
    test::frame();
    CHECK_EQUAL(SetFlag::args[3].u, 0);
    test::frame();
    CHECK_EQUAL(SetFlag::count, calls + 1);
}

TEST(isFreeToGoWhenTakingTheWheelAgain) {
    sitAt(seats::passenger);
    CHECK(rows::choose("Climb over to the seat beside me"));
    CHECK_EQUAL(ShiftSeat::args[4].i, seats::driver);
    CHECK_EQUAL(SetFlag::args[3].u, 0);
    FakeStreet::getOut(Player::current());
    test::frame();
}

TEST(staysWhenSomebodySitsBeside) {
    const Vehicle car = sitAt(seats::driver);
    putSomebodyAt(car, seats::passenger);
    CHECK(rows::choose("Climb over to the seat beside me"));
    CHECK_EQUAL(ShiftSeat::count, 0);
    CHECK(test::game.message == "There is no free seat.");
}

TEST(sitsInTheBack) {
    const Vehicle car = sitAt(seats::driver);
    putSomebodyAt(car, behindDriver);
    CHECK(rows::choose("Sit in the back"));
    CHECK(FakeStreet::isIn(Player::current(), car, behindPassenger));
    CHECK(rows::choose("Sit in the back"));
    CHECK(FakeStreet::isIn(Player::current(), car, behindPassenger));
    CHECK(rows::choose("Next seat"));
    CHECK(FakeStreet::isIn(Player::current(), car, seats::driver));
}
