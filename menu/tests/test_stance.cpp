#include "check.hpp"
#include "fake_car.hpp"
#include "recorded.hpp"
#include "rows.hpp"

/* Stance & Wheels, the neon and the other pages that work with parts of the car. */

using namespace ol;

namespace {

using Wake = test::Recorded<menu::natives::entityWake>;

constexpr uint32_t higher1 = textKeyOf("cmn_statmod_suspension_raise_01");
constexpr uint32_t higher2 = textKeyOf("cmn_statmod_suspension_raise_02");
constexpr uint32_t lower1 = textKeyOf("cmn_statmod_suspension_lower_01");
constexpr uint32_t frontWidth3 = textKeyOf("cmn_statmod_wheel_width_front_increase_03");
constexpr uint32_t frontWidth4 = textKeyOf("cmn_statmod_wheel_width_front_increase04");
constexpr uint32_t whiteTyres = 0xfdd197a6;
constexpr uint32_t purpleNeon[] = {0x3526364f, 0x924557af, 0x2ec0e71f};
constexpr uint32_t rims = 5;

constexpr auto frontWidth = PartSlot{textKeyOf("wheel_width_front")};

const std::vector<VehiclePart> known = {
    {.id = higher1, .slot = PartSlot::Suspension},
    {.id = higher2, .slot = PartSlot::Suspension},
    {.id = lower1, .slot = PartSlot::Suspension},
    {.id = frontWidth3, .slot = frontWidth},
    {.id = frontWidth4, .slot = frontWidth},
    {.id = whiteTyres, .slot = PartSlot{0xf3bd038d}},
    {.id = purpleNeon[0], .slot = PartSlot::FrontNeonColour},
    {.id = purpleNeon[1], .slot = PartSlot::SideNeonColour},
    {.id = purpleNeon[2], .slot = PartSlot::RearNeonColour},
    {.id = rims, .slot = PartSlot::Rims},
};

void openVehicleMenu(const std::vector<uint32_t> &worn) {
    test::start();
    FakeCar::use(known, worn);
    Wake::use();
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
}

} // namespace

TEST(startsWithTheStanceOfTheCar) {
    openVehicleMenu({higher1, rims});
    CHECK(rows::choose("Stance & Wheels"));
    rows::select("Ride height");
    test::press(buttons::padRight);
    CHECK(FakeCar::wears(higher2));
    CHECK(!FakeCar::wears(higher1));
    CHECK(FakeCar::wears(rims));
    test::frames(20);
    CHECK(Wake::count > 0);
}

TEST(resetsTheStanceToWhatTheCarHad) {
    openVehicleMenu({higher1});
    CHECK(rows::choose("Stance & Wheels"));
    rows::select("Ride height");
    test::press(buttons::padLeft);
    CHECK_EQUAL(FakeCar::wornParts(), 0U);
    test::press(buttons::padLeft);
    CHECK(FakeCar::wears(lower1));
    rows::select("Tyre colour");
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK(FakeCar::wears(whiteTyres));

    CHECK(rows::choose("Reset stance & tyres"));
    CHECK(FakeCar::wears(higher1));
    CHECK_EQUAL(FakeCar::wornParts(), 1U);
}

TEST(changesOneAxle) {
    openVehicleMenu({frontWidth3});
    CHECK(rows::choose("Stance & Wheels"));
    rows::select("Wheels");
    test::press(buttons::padRight);
    rows::select("Wheel width");
    test::press(buttons::padRight);
    CHECK(FakeCar::wears(frontWidth4));
    CHECK(!FakeCar::wears(frontWidth3));
}

TEST(lightsAllSidesInOneColour) {
    openVehicleMenu({});
    CHECK(rows::choose("Doors, lights & seats"));
    rows::select("Neon underglow");
    test::press(buttons::padRight); /* white, which this game does not have */
    test::press(buttons::padRight);
    for (const uint32_t part : purpleNeon) {
        CHECK(FakeCar::wears(part));
    }
    test::press(buttons::circle);
    rows::choose("Doors, lights & seats");
    rows::select("Neon underglow");
    CHECK(test::shows("Purple"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(FakeCar::wornParts(), 0U);
}
