#include "check.hpp"
#include "fake_car.hpp"
#include "fake_gun.hpp"
#include "fake_swatches.hpp"
#include "rows.hpp"

/* The samples on rows that stand for a colour. */

using namespace ol;
using test::selectedSample;

namespace {

/* Goes to the next value of the selected row. */
uint32_t nextSample() {
    test::press(buttons::padRight);
    return selectedSample();
}

} // namespace

TEST(partsOfACarShowTheirColour) {
    enum Item : uint32_t { RedNeon = 1, Blue, Camouflage };
    enum Part : uint32_t { Neon = 10, Paint = 20, Pattern = 30, Wing = 40 };

    test::start();
    test::FakeSwatches swatches;
    swatches.add(RedNeon, {.color = 0x960101ff});
    swatches.add(Blue, {.color = 0xff663300});
    swatches.add(Camouflage, {.color = 0xff112233, .pictures = &swatches});
    FakeCar::use({{.id = Neon, .slot = PartSlot::FrontNeonColour, .item = RedNeon},
                  {.id = Paint, .slot = PartSlot::RimColour, .item = Blue},
                  {.id = Pattern, .slot = PartSlot::RimColour, .item = Camouflage},
                  {.id = Wing, .slot = PartSlot::Spoiler, .item = Blue}},
                 {Paint, Pattern, Wing});
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    rows::choose("Vehicles");
    rows::choose("Parts");

    rows::choose("Wheels");
    rows::choose("Rim colour (2)");
    CHECK_EQUAL(selectedSample(), noColor); /* None */
    rows::select("Rim colour 1");
    CHECK_EQUAL(selectedSample(), 0x003366U);
    rows::select("Rim colour 2");
    CHECK_EQUAL(selectedSample(), noColor);
    CHECK_EQUAL(FakeCar::wornParts(), 3U); /* looking changes nothing */
    test::press(buttons::circle);
    test::press(buttons::circle);

    rows::choose("Bodywork");
    rows::choose("Spoiler (1)");
    rows::select("Spoiler 1");
    CHECK_EQUAL(selectedSample(), noColor);
    test::press(buttons::circle);
    test::press(buttons::circle);

    rows::choose("Lights & windows");
    rows::select("Front neon");
    CHECK_EQUAL(selectedSample(), noColor);
    CHECK_EQUAL(nextSample(), 0xff0101U);
}

TEST(finishesOfAGunShowTheirColour) {
    constexpr uint32_t gold = 0x10ada8f2;
    constexpr uint32_t magazine = 50;

    test::start();
    test::FakeSwatches swatches;
    swatches.add(gold, {.color = 0xff44b0d4});
    test::FakeGun gun(Weapon::KloseK17);
    gun.sell(magazine, WeaponSlot{0x30}, test::FakeGun::attachment, {0x79ff1c54});
    gun.sell(gold, WeaponSlot::PrimaryMetalFinish, test::FakeGun::look);
    gun.wear({magazine});
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { *static_cast<Weapon *>(context->args[2].p) = Weapon::KloseK17; });
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("Customize a gun");
    CHECK(rows::choose("Finishes"));
    CHECK(rows::choose("Primary metal"));
    CHECK_EQUAL(selectedSample(), noColor);
    CHECK(rows::select("Type 1"));
    CHECK_EQUAL(selectedSample(), 0xd4b044U);
}

TEST(readyPaintsShowTheirColour) {
    test::start();
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    rows::choose("Vehicles");
    rows::choose("Paint");
    CHECK(rows::choose("Colour"));
    CHECK(rows::select("Navy blue"));
    CHECK_EQUAL(selectedSample(), 0x07143dU);
}

TEST(themesShowTheirColour) {
    test::start();
    test::openMenu();
    rows::choose("Settings");
    CHECK(rows::select("Theme"));
    CHECK_EQUAL(selectedSample(), builtInThemes[0].look.message.background.from);
    CHECK_EQUAL(nextSample(), builtInThemes[1].look.message.background.from);

    rows::choose("Colours & fonts");
    rows::choose("Own colours");
    CHECK(rows::select("Title bar"));
    CHECK_EQUAL(selectedSample(), builtInThemes[1].look.title.bar.background.from);
}

/* What has no single colour shows none. */
TEST(choicesShowTheColourTheyStandFor) {
    test::start("laser=1\nesp_people=1\n");
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("Aim & sight");
    CHECK(rows::select("Laser colour"));
    CHECK_EQUAL(selectedSample(), 0xff0000U);
    test::press(buttons::circle);
    test::press(buttons::circle);

    rows::choose("Screen & sound");
    rows::choose("ESP");
    CHECK(rows::select("Colour"));
    CHECK_EQUAL(selectedSample(), noColor); /* By kind */
    CHECK_EQUAL(nextSample(), noColor);     /* Friend or enemy */
    CHECK_EQUAL(nextSample(), 0xf2f2f2U);
}

/* The row for it is only there when it is chosen, and shows what the menu uses. */
TEST(anOwnColourCanBePicked) {
    test::start("esp_people=1\n");
    test::openMenu();
    rows::choose("Screen & sound");
    rows::choose("ESP");
    CHECK(!test::shows(">Own colour<"));
    CHECK(test::select("Colour"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(selectedSample(), 0xff60c0U);
    CHECK_EQUAL(nextSample(), 0x00e5ffU);
    test::press(buttons::padDown);
    CHECK_EQUAL(selectedSample(), 0x00e5ffU);
    test::press(buttons::cross);
    test::press(buttons::padDown);
    const uint32_t picked = selectedSample();
    CHECK(picked != 0x00e5ffU);
    test::press(buttons::cross);
    test::press(buttons::padUp);
    CHECK_EQUAL(selectedSample(), picked);
}

TEST(particlesShowTheirColour) {
    CHECK_EQUAL(particleColorAt(0), noColor); /* Natural */
    CHECK_EQUAL(particleColorAt(1), 0xff1919U);
    CHECK_EQUAL(particleColorAt(5), 0xffbf19U);
    CHECK_EQUAL(particleColorAt(6), noColor); /* Rainbow */
}
