#include "check.hpp"
#include "fake_car.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "core/spawn.hpp"
#include "ol/ol.hpp"

#include <cstring>

/* Locked vehicles near the player. */

using namespace ol;

namespace {

using Vehicles = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Lock = test::Recorded<menu::natives::vehicleLock>;
using AllowEntry = test::Recorded<menu::natives::vehicleAllowEntry>;
using AllowPrompt = test::Recorded<menu::natives::entityAllowPrompt>;
using SetSeal = test::Recorded<menu::natives::vehicleSetSeal>;

constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t idField = 0x9c;
constexpr size_t flagsField = 0x10;
constexpr size_t lockField = 0x20;
constexpr size_t promptField = 0x24;

/* One place for all that the game keeps about the car. */
alignas(8) uint8_t data[0x40];

template <typename T> void setData(size_t place, const T &value) {
    std::memcpy(data + place, &value, sizeof value);
}

uintptr_t dataOf(uint32_t /*number*/) {
    return reinterpret_cast<uintptr_t>(data);
}

/* Next to a car that nothing keeps the player out of. */
void openProtection() {
    test::start();
    PedVehicle::use();
    Lock::use();
    AllowEntry::use();
    AllowPrompt::use();
    SetSeal::use();
    Vehicles::use(EntityKind::Vehicle);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityId, idField);
    test::put(addresses::vehicleRiders, dataOf);
    test::put(menu::addresses::entityPrompts, dataOf);
    test::put(menu::addresses::vehicleSeal, dataOf);
    test::put(menu::values::vehicleLockState, lockField);
    test::put(menu::values::promptAllowed, promptField);
    std::memset(data, 0, sizeof data);
    setData<uint32_t>(lockField, 1);
    setData<uint8_t>(promptField, 1);
    Vehicles::set(0, kindField, EntityKind::Vehicle);
    Vehicles::set(0, placeField, fake::playerPosition);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Protection"));
}

} // namespace

TEST(leavesOpenCarsAlone) {
    openProtection();
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(Lock::count, 0);
    CHECK_EQUAL(AllowEntry::count, 0);
    CHECK_EQUAL(AllowPrompt::count, 0);
    CHECK_EQUAL(SetSeal::count, 0);
    CHECK(rows::choose("Steal locked vehicles"));
}

TEST(opensALockedCarAndLocksItAgain) {
    openProtection();
    setData<uint32_t>(lockField, 3);
    setData<uint32_t>(flagsField, 1U << 27U);
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK(Lock::count > 0);
    CHECK_EQUAL(Lock::args[2].u, 1);
    CHECK_EQUAL(AllowEntry::args[2].u, 1);
    CHECK_EQUAL(AllowPrompt::count, 0);

    CHECK(rows::choose("Steal locked vehicles"));
    CHECK_EQUAL(Lock::args[2].u, 3);
    CHECK_EQUAL(AllowEntry::args[2].u, 0);
    CHECK_EQUAL(AllowPrompt::count, 0);
    CHECK_EQUAL(SetSeal::count, 0);
}

TEST(opensAParkedCarWithoutBreakingIn) {
    openProtection();
    setData<uint32_t>(lockField, 7);
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(Lock::args[2].u, 1);
    CHECK(rows::choose("Steal locked vehicles"));
    CHECK_EQUAL(Lock::args[2].u, 7);
}

TEST(startsACarWithoutHackingIt) {
    constexpr uint32_t needsHack = 1U << 19U;
    constexpr uint32_t other = 1U << 2U;
    openProtection();
    setData<uint32_t>(flagsField, needsHack | other);
    const auto flags = [] { return memory::read<uint32_t>(dataOf(0) + flagsField); };
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(flags(), other);
    CHECK_EQUAL(Lock::count, 0);
    CHECK(rows::choose("Steal locked vehicles"));
    CHECK_EQUAL(flags(), needsHack | other);
}

TEST(opensASealedCar) {
    openProtection();
    setData<uint32_t>(lockField, 20);
    setData<uint32_t>(flagsField, 1U << 13U);
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(Lock::args[2].u, 1);
    CHECK_EQUAL(SetSeal::args[2].u, 0);
    CHECK(rows::choose("Steal locked vehicles"));
    CHECK_EQUAL(Lock::args[2].u, 20);
    CHECK_EQUAL(SetSeal::args[2].u, 1);
}

TEST(leavesLocksAloneWhileDriving) {
    openProtection();
    setData<uint32_t>(lockField, 2);
    PedVehicle::result = Vehicles::handle(0).lo;
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(Lock::count, 0);
    CHECK(rows::choose("Steal locked vehicles"));
}

TEST(leavesAStolenCarOpen) {
    openProtection();
    setData<uint32_t>(lockField, 3);
    CHECK(rows::choose("Steal locked vehicles"));
    test::frames(20);
    CHECK_EQUAL(Lock::args[2].u, 1);
    setData<uint32_t>(lockField, 1); /* as the game does then */

    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            context->result[0].u = Vehicles::handle(0).lo;
            context->result[1].u = Vehicles::handle(0).hi;
        });
    test::frames(2);
    PedVehicle::use();
    CHECK(rows::choose("Steal locked vehicles"));
    CHECK_EQUAL(Lock::args[2].u, 1);
}

TEST(aSpawnedCarHasNoTracker) {
    constexpr uint32_t engine = 10;
    constexpr uint32_t tracker = 20;
    constexpr auto trackerSlot = static_cast<PartSlot>(textKeyOf("tracker"));
    test::start();
    FakeCar::use({{.id = engine, .slot = PartSlot::Engine}, {.id = tracker, .slot = trackerSlot}}, {engine, tracker});
    test::frames(40);
    CHECK(FakeCar::wears(tracker)); /* a car from the street keeps it */

    rememberMade(Player::current().vehicle());
    test::frames(40);
    CHECK(!FakeCar::wears(tracker));
    CHECK(FakeCar::wears(engine));
}

TEST(tellsWhetherATrailerIsOn) {
    using LastVehicle = test::Recorded<natives::lastVehicle>;
    using Attach = test::Recorded<natives::vehicleAttachTrailer>;
    using HasTrailer = test::Recorded<natives::vehicleHasTrailer>;
    openProtection();
    LastVehicle::use();
    LastVehicle::result = Vehicles::handle(1).lo;
    Vehicles::set(1, kindField, EntityKind::Vehicle);
    Attach::use();
    HasTrailer::use();
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            std::memcpy(context->result, &fake::playerPosition, sizeof fake::playerPosition);
        });
    test::press(buttons::circle);
    CHECK(rows::choose("Towing & carrying"));
    CHECK(rows::choose("Attach nearest trailer"));
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Attach::args[2].u, Vehicles::handle(0).lo);
    HasTrailer::result = 1;
    test::frames(25);
    CHECK(test::game.message != "The trailer is on.");
    test::frames(10);
    CHECK_EQUAL(test::game.message, "The trailer is on.");
}
