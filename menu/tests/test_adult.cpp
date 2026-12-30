#include "animations/clip.hpp"
#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_street.hpp"
#include "fake_wardrobe.hpp"
#include "misc/nearby_pick.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <bit>
#include <cstring>
#include <vector>

/* The Adult Menu: clothes, clips and nearby people. */

using namespace ol;

namespace {

using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Progress = test::Recorded<menu::natives::animationProgress>;
using Health = test::Recorded<natives::entityHealth>;
using Vehicle = test::Recorded<natives::pedVehicle>;

constexpr size_t originField = 0xe8;
constexpr uint32_t baseClip = 0x44e21c90;

Vec3 east(float metres) {
    return fake::playerPosition + Vec3{.x = metres};
}

struct Played {
    uint64_t person = 0;
    uint32_t file = 0;
    uint32_t clip = 0;
    uint64_t flags = 0;
};

std::vector<Played> played;

void animate(NativeContext *context) {
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    Played one = {.person = context->args[0].u};
    std::memcpy(&one.file, animation + 0x8, sizeof one.file);
    std::memcpy(&one.clip, animation + 0xc, sizeof one.clip);
    std::memcpy(&one.flags, animation + 0x38, sizeof one.flags);
    played.push_back(one);
}

void openAdult() {
    test::openMenu();
    CHECK(rows::choose("Animations"));
    CHECK(rows::choose("Adult"));
}

void openPlayerAdult() {
    test::openMenu();
    CHECK(rows::choose("Clothes & looks"));
    CHECK(rows::choose("Adult"));
}

void prepareAnimations() {
    Load::use();
    Loaded::use();
    Loaded::result = 1;
    Health::use();
    Health::result = 100;
    Vehicle::use();
    test::put(menu::natives::pedAnimate, animate);
    played.clear();
}

/* --- Clips ----------------------------------------------------------------------------------- */

TEST(showsTheAdultClipGroups) {
    test::start();
    openAdult();
    CHECK(test::shows("Stop animation"));
    CHECK(test::shows("People nearby"));
    CHECK(test::shows("Sexy (24)"));
    CHECK(test::shows("Strip club (34)"));
    CHECK(test::shows("Twerk (24)"));
    CHECK(test::shows("Private dance (3)"));
}

TEST(playsAClipFromTheAdultMenu) {
    test::start();
    prepareAnimations();
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    openAdult();
    CHECK(rows::choose("Sexy (24)"));
    CHECK(rows::choose("Sexy latin"));
    test::frame();
    CHECK_EQUAL(played.size(), 1U);
    CHECK_EQUAL(played[0].file, 0xc3f29f4fU);
    CHECK_EQUAL(played[0].clip, baseClip);
}

TEST(showsAnAdultClipInAnimationsPlayingNow) {
    test::start();
    prepareAnimations();
    Progress::use();
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    test::openMenu();
    CHECK(rows::choose("Animations"));
    CHECK(test::shows("Nothing"));
    CHECK(rows::choose("Adult"));
    CHECK(rows::choose("Sexy (24)"));
    CHECK(rows::choose("Sexy latin"));
    test::frame();
    CHECK_EQUAL(played.size(), 1U);
    test::press(buttons::circle);
    test::press(buttons::circle);
    Progress::result = std::bit_cast<uint32_t>(0.42F);
    test::frames(2);
    CHECK(test::shows("Sexy latin, 42 %"));
}

TEST(adultIsUnderPlayerModelMenu) {
    test::start();
    openPlayerAdult();
    CHECK(test::shows("Naked"));
    CHECK(test::shows("Put clothes back"));
    CHECK(test::shows("Allow partial nudity"));
    CHECK(!test::shows("People nearby"));
}

TEST(adultIsUnderBodyguardMenu) {
    test::start();
    test::openMenu();
    CHECK(rows::choose("People"));
    CHECK(rows::choose("Adult"));
    CHECK(test::shows("Naked"));
    CHECK(test::shows("Put clothes back"));
    CHECK(!test::shows("People nearby"));
}

TEST(stopsTheDanceFromTheAdultMenu) {
    test::start();
    FakeStreet::use();
    prepareAnimations();
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    openAdult();
    CHECK(rows::choose("Sexy (24)"));
    CHECK(rows::choose("Sexy latin"));
    test::frame();
    CHECK_EQUAL(played.size(), 1U);
    test::press(buttons::circle);
    CHECK(rows::choose("Stop animation"));
    CHECK_EQUAL(FakeStreet::StopTasks::count, 1);
}

/* --- Clothes --------------------------------------------------------------------------------- */

TEST(nakedTakesOffEveryGarmentButKeepsHairAndBodyParts) {
    test::start();
    Health::use();
    Health::result = 100;
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.sell(3, ClothesSlot::Hair, test::FakeWardrobe::men, test::FakeWardrobe::body);
    wardrobe.add(4, static_cast<ClothesSlot>(0x12345678U)); /* a body-part slot outside the catalog */
    wardrobe.wear({1, 2, 3, 4});
    test::putRest(needs<Clothes::needs>);
    openPlayerAdult();
    CHECK(rows::choose("Naked"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{3, 4}));
    CHECK(rows::choose("Put clothes back"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 2, 3, 4}));
}

TEST(putsBackClothesOfEverySlot) {
    test::start();
    Health::use();
    Health::result = 100;
    test::FakeWardrobe wardrobe;
    wardrobe.add(1, ClothesSlot::TShirts);
    wardrobe.add(2, ClothesSlot::Trousers);
    wardrobe.add(3, ClothesSlot::Undies);
    wardrobe.add(4, ClothesSlot::Towel);
    wardrobe.add(5, ClothesSlot::BackPacks);
    wardrobe.add(6, ClothesSlot::Hair);
    wardrobe.wear({1, 2, 3, 4, 5, 6});
    test::putRest(needs<Clothes::needs>);
    openPlayerAdult();
    CHECK(rows::choose("Naked"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{6}));
    CHECK(rows::choose("Put clothes back"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 2, 3, 4, 5, 6}));
}

TEST(remembersTheClothesOfBothCharacters) {
    test::start();
    Health::use();
    Health::result = 100;
    static Handle current;
    current = fake::player;
    constexpr auto playsAs = [](NativeContext *context) { std::memcpy(context->result, &current, sizeof current); };
    test::put(natives::playerHandle, +playsAs);
    FakeStreet::use();
    FakeStreet::addPerson();
    const Handle other = FakeStreet::Entities::handle(0);
    test::FakeWardrobe wardrobe;
    wardrobe.add(1, ClothesSlot::TShirts);
    wardrobe.add(2, ClothesSlot::Trousers);
    wardrobe.add(3, ClothesSlot::Shorts);
    test::putRest(needs<Clothes::needs, nearbyNeeds>);
    openPlayerAdult();
    const auto changeClothes = [](const char *row) {
        CHECK(rows::choose(row));
        test::frames(3);
    };

    wardrobe.wear({1, 2});
    changeClothes("Naked");
    current = other;
    wardrobe.wear({1, 3});
    changeClothes("Naked");
    changeClothes("Put clothes back");
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 3}));

    current = fake::player;
    wardrobe.wear({});
    changeClothes("Put clothes back");
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 2}));
}

TEST(stripsAPieceThatIsNotInTheItemCatalog) {
    test::start();
    Health::use();
    Health::result = 100;
    test::FakeWardrobe wardrobe;
    wardrobe.add(10, ClothesSlot::TShirts);
    wardrobe.wear({10});
    test::putRest(needs<Clothes::needs>);
    openPlayerAdult();
    CHECK(rows::choose("Naked"));
    test::frames(3);
    CHECK(wardrobe.worn().empty());
}

TEST(stripsTheMarkedPersonNearby) {
    test::start();
    Health::use();
    Health::result = 100;
    FakeStreet::use();
    FakeStreet::addPerson();
    FakeStreet::Entities::listAs(EntityKind::Person);
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.wear({1, 2});
    test::putRest(needs<nearbyPick::needed, Clothes::needs, nearbyNeeds>);
    openAdult();
    CHECK(rows::choose("People nearby"));
    CHECK(rows::choose("Strip"));
    test::frames(3);
    CHECK(wardrobe.worn().empty());
    CHECK(rows::choose("Put clothes back"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 2}));
}

TEST(stripLoopDoesNotReStripAlreadyNakedPed) {
    test::start();
    Health::use();
    Health::result = 100;
    FakeStreet::use();
    FakeStreet::addPerson();
    FakeStreet::Entities::listAs(EntityKind::Person);
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.wear({1, 2});
    test::putRest(needs<nearbyPick::needed, Clothes::needs, nearbyNeeds>);
    openAdult();
    CHECK(rows::choose("People nearby"));
    CHECK(rows::choose("Strip (loop)"));
    test::frames(5);
    CHECK(wardrobe.worn().empty());
    const int32_t draftsBefore = wardrobe.drafts;
    test::frames(90);
    CHECK_EQUAL(wardrobe.drafts, draftsBefore);
    CHECK(rows::choose("Strip (loop)"));
}

/* --- Twerk ----------------------------------------------------------------------------------- */

TEST(twerksTheMarkedPersonAndCanBeStopped) {
    test::start();
    FakeStreet::use();
    const Person person = FakeStreet::addPerson(east(5.0F));
    FakeStreet::Entities::listAs(EntityKind::Person);
    prepareAnimations();
    test::put(values::entityOrigin, originField);
    test::putRest(needs<nearbyNeeds, nearbyPick::needed, clipNeeds, natives::pedStopTasks>);
    openAdult();
    CHECK(rows::choose("People nearby"));
    CHECK(rows::choose("Twerk"));
    test::frame();
    CHECK_EQUAL(played.size(), 1U);
    CHECK_EQUAL(played[0].person, person.handle().lo);
    CHECK_EQUAL(played[0].file, 0x2bab5202U);
    CHECK_EQUAL(played[0].clip, baseClip);
    CHECK((played[0].flags & 1U) != 0); /* loop */
    test::press(buttons::circle);
    CHECK(rows::choose("Stop animation"));
    CHECK(FakeStreet::StopTasks::count > 0);
}

TEST(allowPartialNudityLetsTakeOffBottomsInWardrobe) {
    test::start();
    Health::use();
    Health::result = 100;
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.sell(3, ClothesSlot::Underwear, test::FakeWardrobe::men);
    wardrobe.name(1, "Plain tee", "Red");
    wardrobe.name(2, "Chinos", "Beige");
    wardrobe.name(3, "Boxers", "Black");
    wardrobe.wear({1, 2});
    test::putRest(needs<Clothes::needs>);
    openPlayerAdult();
    CHECK(rows::choose("Allow partial nudity"));
    test::press(buttons::circle);
    CHECK(rows::choose("Clothes"));
    CHECK(rows::choose("Take off"));
    CHECK(rows::choose("Chinos"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1}));
    test::press(buttons::circle);
    CHECK(rows::choose("Lingerie & underwear"));
    CHECK(rows::choose("Underwear"));
    CHECK(rows::choose("Boxers"));
    test::frames(3);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1, 3}));
}

} // namespace
