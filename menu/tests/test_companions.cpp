#include "check.hpp"
#include "common/parts_abi.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include "common/fight.hpp"
#include "common/parts.hpp"

#include <map>

/* Clones of the player, and people who ride along. */

using namespace ol;

namespace {

using Street = FakeStreet;
using CopyWorn = test::Recorded<menu::natives::partListCopyWorn>;
using CloseList = test::Recorded<menu::natives::partListClose>;
using Wear = test::Recorded<natives::pedWear>;
using SetGroup = test::Recorded<natives::pedSetGroup>;
using Follow = test::Recorded<natives::pedJoinCrew>;
using Wander = test::Recorded<menu::natives::pedWander>;

/* Where the game keeps the list of parts with the number 0. */
alignas(8) uint8_t partList[0x80];
constexpr uint64_t look = 0x77;

using Unused = menu::abi::PartListLoadOptions;

bool loadList(uint32_t /*list*/, int32_t /*flags*/, Unused /*options*/) {
    __builtin_memcpy(partList, &look, sizeof look);
    return true;
}

void openCompanions() {
    test::start();
    Street::use();
    CopyWorn::use();
    CloseList::use();
    Wear::use();
    SetGroup::use();
    Follow::use();
    Wander::use();
    test::put(menu::addresses::partLists, partList);
    test::put(menu::addresses::partListLoad, loadList);
    test::Recorded<natives::playerCrew>::use();
    test::Recorded<natives::playerCrew>::result = 1;
    test::putRest(needs<personNeeds, fightNeeds, Person::followNeeds, Person::enterNeeds, partListNeeds,
                        Vehicle::seatNeeds, Entity::moveNeeds, natives::pedStopTasks, natives::pedAccuracy>);
    Street::addCar();
    test::openMenu();
    CHECK(rows::choose("People"));
    CHECK(rows::choose("Company & pets"));
}

Person makeClone(int32_t role) {
    CHECK(rows::select("Clone of me"));
    for (int32_t i = 0; i < role; i++) {
        test::press(buttons::padRight);
    }
    test::press(buttons::cross);
    test::frames(20);
    return Street::person(Street::next - 1);
}

} // namespace

TEST(aCloneLooksLikeThePlayerAndFollows) {
    openCompanions();
    const Person clone = makeClone(0);
    CHECK_EQUAL(Street::next, 2);
    CHECK_EQUAL(CopyWorn::args[0].u, Player::current().handle().lo);
    CHECK_EQUAL(Wear::args[0].u, clone.handle().lo);
    CHECK_EQUAL(Wear::args[2].u, look);
    CHECK_EQUAL(CloseList::count, 1);
    CHECK_EQUAL(Follow::args[0].u, clone.handle().lo);

    CHECK(rows::choose("Remove clones"));
    CHECK(Street::isGone(clone));
}

TEST(anEnemyCloneAttacks) {
    openCompanions();
    const Person clone = makeClone(1);
    CHECK_EQUAL(Follow::count, 0);
    CHECK_EQUAL(static_cast<uint32_t>(SetGroup::args[2].u), static_cast<uint32_t>(PersonGroup::HatesPlayer));
    CHECK_EQUAL(Street::Attack::args[0].u, clone.handle().lo);
    CHECK_EQUAL(Street::Attack::args[2].u, Player::current().handle().lo);
    CHECK(rows::choose("Remove clones"));
}

TEST(passengersRideAlongUntilTheyAreLetOut) {
    openCompanions();
    const Vehicle car(Street::Entities::handle(0));
    CHECK(rows::choose("Fill my vehicle with passengers"));
    CHECK(test::game.message == "Get in a vehicle first.");

    Street::sit(Player::current(), car, seats::driver);
    CHECK(rows::choose("Fill my vehicle with passengers"));
    test::frames(60);
    CHECK_EQUAL(Street::next, 4);
    for (int32_t seat = seats::passenger; seat < 3; seat++) {
        CHECK(Street::isIn(Street::person(seat + 1), car, seat));
    }
    CHECK_EQUAL(Wander::count, 0);

    CHECK(rows::choose("Let them out"));
    test::frames(60);
    CHECK(!Street::person(1).vehicle());
    CHECK_EQUAL(Wander::count, 3);
    CHECK(Street::isIn(Player::current(), car, seats::driver));
}

TEST(onlyTheOnesInsideLeaveByTheDoor) {
    openCompanions();
    const Vehicle car(Street::Entities::handle(0));
    test::put(natives::vehicleInsideSeats, +[](NativeContext *context) { context->result[0].i = 2; });
    Street::sit(Player::current(), car, seats::driver);
    CHECK(rows::choose("Also on the roof and hood"));
    CHECK(rows::choose("Fill my vehicle with passengers"));
    test::frames(60);

    static std::map<uint64_t, int32_t> asked;
    static std::map<uint64_t, int32_t> stopped;
    asked.clear();
    stopped.clear();
    test::put(menu::natives::pedLeaveVehicle, +[](NativeContext *context) { asked[context->args[0].u]++; });
    test::put(natives::pedStopTasks, +[](NativeContext *context) { stopped[context->args[0].u]++; });
    CHECK(rows::choose("Let them out"));
    CHECK_EQUAL(asked.size(), 1);
    CHECK_EQUAL(asked[Street::person(1).handle().lo], 1);
    CHECK_EQUAL(stopped.size(), 2);
    CHECK_EQUAL(stopped[Street::person(2).handle().lo], 1);
    CHECK_EQUAL(stopped[Street::person(3).handle().lo], 1);
    CHECK(rows::choose("Also on the roof and hood"));
}

TEST(passengersLeaveACarThatThePlayerLeftBehind) {
    openCompanions();
    const Vehicle car(Street::Entities::handle(0));
    Street::sit(Player::current(), car, seats::driver);
    CHECK(rows::choose("Fill my vehicle with passengers"));
    test::frames(60);
    Street::getOut(Player::current());
    test::frames(60);
    CHECK_EQUAL(Wander::count, 0);
    Street::place(0, {.x = 500.0F});
    test::frames(90);
    CHECK_EQUAL(Wander::count, 3);
}

TEST(asksOnePassengerForEachSeatEvenWhenNobodyGetsIn) {
    openCompanions();
    const Vehicle car(Street::Entities::handle(0));
    test::put(natives::pedIntoVehicle, +[](NativeContext * /*context*/) {});
    Street::sit(Player::current(), car, seats::driver);
    CHECK(rows::choose("Fill my vehicle with passengers"));
    test::frames(60);
    CHECK_EQUAL(Street::next, 4);
}
