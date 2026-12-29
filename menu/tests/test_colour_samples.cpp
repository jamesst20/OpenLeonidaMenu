#include "check.hpp"
#include "fake_car.hpp"
#include "fake_gun.hpp"
#include "fake_swatches.hpp"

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
    test::choose("Vehicle Menu");
    test::choose("Customize");

    test::choose("Wheels");
    test::choose("Rim colour (2)");
    CHECK_EQUAL(selectedSample(), noColor); /* None */
    test::select("Rim colour 1");
    CHECK_EQUAL(selectedSample(), 0x003366U);
    test::select("Rim colour 2");
    CHECK_EQUAL(selectedSample(), noColor);
    CHECK_EQUAL(FakeCar::wornParts(), 3U); /* looking changes nothing */
    test::press(buttons::circle);
    test::press(buttons::circle);

    test::choose("Bodywork");
    test::choose("Spoiler (1)");
    test::select("Spoiler 1");
    CHECK_EQUAL(selectedSample(), noColor);
    test::press(buttons::circle);
    test::press(buttons::circle);

    test::choose("Lights & Windows");
    test::select("Front neon");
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
    test::choose("Weapon Menu");
    test::choose("Weapon Editor (held gun)");
    CHECK(test::choose("Finishes"));
    CHECK(test::choose("Primary metal"));
    CHECK_EQUAL(selectedSample(), noColor);
    CHECK(test::select("Type 1"));
    CHECK_EQUAL(selectedSample(), 0xd4b044U);
}

TEST(readyPaintsShowTheirColour) {
    test::start();
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    test::choose("Vehicle Menu");
    test::choose("Paint");
    CHECK(test::choose("Colour"));
    CHECK(test::select("Navy blue"));
    CHECK_EQUAL(selectedSample(), 0x07143dU);
}

TEST(themesShowTheirColour) {
    test::start("accent=0\n");
    test::openMenu();
    test::choose("Settings Menu");
    CHECK(test::select("Theme"));
    CHECK_EQUAL(selectedSample(), accents[0].left);
    CHECK_EQUAL(nextSample(), accents[1].left);

    test::choose("Colours & Fonts");
    test::choose("Own colours");
    CHECK(test::select("Colour"));
    CHECK_EQUAL(selectedSample(), accents[1].left);
    CHECK(test::select("Red"));
    CHECK_EQUAL(selectedSample(), noColor);
}

/* What has no single colour shows none. */
TEST(choicesShowTheColourTheyStandFor) {
    test::start("laser=1\nesp_people=1\n");
    test::openMenu();
    test::choose("Weapon Menu");
    test::choose("Gun modes and aim");
    CHECK(test::select("Laser colour"));
    CHECK_EQUAL(selectedSample(), 0xff0000U);
    CHECK_EQUAL(nextSample(), 0x00ff00U);
    test::press(buttons::circle);
    test::press(buttons::circle);

    test::choose("Misc Menu");
    test::choose("ESP Menu");
    CHECK(test::select("Colour"));
    CHECK_EQUAL(selectedSample(), noColor); /* By kind */
    CHECK_EQUAL(nextSample(), noColor);     /* Friend or enemy */
    CHECK_EQUAL(nextSample(), 0xf2f2f2U);
}

TEST(particlesShowTheirColour) {
    CHECK_EQUAL(particleColorAt(0), noColor); /* Natural */
    CHECK_EQUAL(particleColorAt(1), 0xff1919U);
    CHECK_EQUAL(particleColorAt(5), 0xffbf19U);
    CHECK_EQUAL(particleColorAt(6), noColor); /* Rainbow */
}
