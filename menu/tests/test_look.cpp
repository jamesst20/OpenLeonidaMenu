#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "misc/misc.hpp"
#include "misc/screen_effects.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

/* How the picture looks: colours, lines, night vision and the camera of crashes. */

using namespace ol;

/* --- Colours --------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t colours = 989;

struct Number {
    uint32_t id;
    float value;
    float unknown;

    friend bool operator==(const Number &, const Number &) = default;
};

/* A change of the picture that the menu borrows. */
struct FakeChange {
    struct Change {
        uint32_t capacity;
        uint32_t count;
        Number *numbers;
        uint8_t unknown[0x38];
        uint32_t flags;
        uint32_t unknown2;
    };
    struct Entry {
        uint64_t name;
        const Change *change;
    };

    static constexpr uint32_t name = 0x4d613fa2;
    static constexpr uint32_t switchedOff = 0x4de35220; /* the effect "PartyMode 01" */

    static_assert(offsetof(Change, flags) == 0x48);

    static inline std::vector<Number> numbers;
    static inline Change changes[2];
    static inline Entry entries[2];
    static inline struct {
        const Entry *first;
        uint16_t count;
    } table;
    static inline uint64_t shown;

    static std::vector<Number> own() {
        std::vector<Number> all(7);
        for (Number &number : all) {
            number = {.id = 153 + static_cast<uint32_t>(&number - all.data()), .value = 0.5F, .unknown = 1.0F};
        }
        return all;
    }

    static uint64_t show(uint32_t wanted, bool /*again*/, float /*strength*/) {
        const uint64_t place = wanted == name ? 1U : 2U;
        shown |= place;
        return place;
    }

    static void use() {
        numbers = own();
        changes[0] = {.capacity = 9, .count = 0, .flags = 0x50};
        changes[1] = {.capacity = 9, .count = 7, .numbers = numbers.data()};
        entries[0] = {.name = name, .change = &changes[1]};
        entries[1] = {.name = switchedOff, .change = &changes[0]};
        table = {.first = entries, .count = 2};
        shown = 0;
        test::put(menu::addresses::pictureChanges, &table);
        test::put(menu::addresses::pictureChangeAdd, show);
        test::put(menu::addresses::pictureChangesShown, &shown);
        test::put(menu::values::pictureColors, colours);
    }

    /* -1 when it is not set. */
    static float valueOf(uint32_t id) {
        const auto number = std::ranges::find(numbers, id, &Number::id);
        return number == numbers.end() ? -1.0F : number->value;
    }
};

} // namespace

TEST(changesTheColours) {
    test::start("colour_red=150");
    FakeChange::use();
    test::frame();
    CHECK_EQUAL(FakeChange::shown, 1U);
    CHECK_EQUAL(FakeChange::valueOf(colours), 1.0F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x8), 1.5F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x9), 1.0F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x13), -1.0F); /* left to its own slider */

    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Picture"));
    CHECK(rows::choose("Colours"));
    CHECK(rows::select("Look"));
    test::press(buttons::padRight);
    CHECK(test::shows("Black and white"));
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x13), 0.0F);

    CHECK(rows::choose("Reset colours"));
    test::frame();
    CHECK_EQUAL(FakeChange::shown, 0U);
    CHECK(FakeChange::numbers == FakeChange::own());
}

TEST(takesAwayColoursOfAnEarlierMenu) {
    test::start();
    FakeChange::use();
    FakeChange::numbers.assign(7, {.id = colours, .value = 1.0F, .unknown = 1.0F});
    FakeChange::numbers[1] = {.id = colours + 0x8, .value = 2.0F, .unknown = 0.0F};
    FakeChange::shown = 1;
    test::frame();
    CHECK_EQUAL(FakeChange::shown, 0U);
    CHECK_EQUAL(FakeChange::valueOf(colours), 0.0F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x8), -1.0F);
}

/* --- Lines ----------------------------------------------------------------------------------- */

TEST(drawsTheWorldAsLines) {
    constexpr size_t pointers = 0x10;
    constexpr size_t states = 0x36c;
    alignas(8) static uint8_t table[0x400];
    static uint8_t selected;
    const uint8_t known[][16] = {{3, 3, 1}, {3, 1, 1}, {2, 1, 1}, {2, 3, 1}};
    const void *const made = table;
    for (size_t i = 0; i < std::size(known); i++) {
        std::memcpy(table + pointers + (i * sizeof made), &made, sizeof made);
        std::memcpy(table + states + (i * sizeof known[i]), known[i], sizeof known[i]);
    }
    test::start();
    selected = 3; /* as an earlier menu left it */
    test::put(menu::addresses::rasterStates, &table);
    test::put(menu::addresses::worldRasterState, &selected);
    test::frame();
    CHECK_EQUAL(selected, 0);

    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Screen effects"));
    CHECK(rows::choose("Wireframe"));
    test::frame();
    CHECK_EQUAL(selected, 3);
    CHECK(rows::choose("Wireframe"));
    test::frame();
    CHECK_EQUAL(selected, 0);
}

/* --- The camera of crashes ------------------------------------------------------------------- */

namespace {

constexpr uint32_t sceneCameras = 0xbf3144a0;

/* The table with how cameras behave, which only has those of scenes. */
struct FakeCameras {
    struct Slot {
        uint32_t key;
        const void *data;
    };
    struct Group {
        uint8_t tags[16];
        Slot slots[16];
    };

    static inline Group group;
    static inline struct {
        uint32_t groups;
        uint32_t slots;
        Group *first;
    } table;
    alignas(8) static inline uint8_t cameras[0xf0];

    static uint8_t &flagsOf(size_t index) { return cameras[0x3c + (index * 0x40)]; }

    static void use() {
        const uint32_t names[] = {0xbaee1cd8, 0x8edaeadb, 0xce4830cb};
        for (size_t i = 0; i < std::size(names); i++) {
            std::memcpy(cameras + 0x30 + (i * 0x40), &names[i], sizeof names[i]);
            flagsOf(i) = 0x10;
        }
        std::ranges::fill(group.tags, uint8_t{0x80});
        group.tags[2] = sceneCameras & 0x7fU;
        group.slots[2] = {.key = sceneCameras, .data = cameras};
        table = {.groups = 1, .slots = 1, .first = &group};
        test::put(menu::addresses::cameraData, &table);
    }
};

} // namespace

TEST(slowsTheGameDownWhileTheMenuIsOpen) {
    using TimeScale = test::Recorded<menu::natives::timeScale>;
    test::start();
    TimeScale::use();
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::select("Slow motion while menu is open"));
    test::frames(2);
    CHECK_EQUAL(TimeScale::count, 0);
    for (const float scale : {0.5F, 0.25F, 0.1F}) {
        test::press(buttons::padRight);
        test::frames(2);
        CHECK_EQUAL(TimeScale::args[0].f, scale);
    }
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frames(2);
    CHECK_EQUAL(TimeScale::args[0].f, 1.0F);
}

TEST(leavesOutTheCameraOfCrashes) {
    constexpr int32_t enough = 40;
    test::start("no_crash_camera=1");
    FakeCameras::use();
    test::frames(enough);
    CHECK_EQUAL(FakeCameras::flagsOf(0), 0x10);
    CHECK_EQUAL(FakeCameras::flagsOf(1), 0x14);
    CHECK_EQUAL(FakeCameras::flagsOf(2), 0x10);

    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Camera"));
    CHECK(rows::choose("Camera"));
    CHECK(rows::choose("No slow-motion camera in crashes"));
    test::frames(enough);
    CHECK_EQUAL(FakeCameras::flagsOf(1), 0x10);

    FakeCameras::flagsOf(1) = 0x14; /* a mission does the same */
    test::frames(enough);
    CHECK_EQUAL(FakeCameras::flagsOf(1), 0x14);
}

/* --- The list of effects ---------------------------------------------------------------------- */

namespace {

/* Whether the page has a group with this many of the missions. */
bool listsMissions(int32_t effects) {
    const std::string label = "Missions & games (" + std::to_string(effects) + ")";
    test::putRest(needs<effectNeeds>);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Screen effects"));
    CHECK(rows::choose("All screen effects"));
    return rows::choose(label.c_str());
}

int32_t missionEffects() {
    for (const CatalogGroup &group : screenEffectGroups) {
        if (sameText(group.name, "Missions & games")) {
            return group.entries.size();
        }
    }
    return 0;
}

} // namespace

TEST(showsTheChosenEffectOnTheRow) {
    test::start();
    FakeChange::use();
    FakeChange::changes[0].flags = 0x10;
    CHECK(listsMissions(missionEffects()));
    CHECK(rows::choose("PartyMode 01"));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">PartyMode 01<"));
    CHECK(rows::choose("Stop screen effect"));
    test::frame();
    CHECK(test::shows(">None<"));
}

TEST(leavesOutEffectsThatAreSwitchedOff) {
    test::start();
    FakeChange::use();
    CHECK(listsMissions(missionEffects() - 1));
    CHECK(!rows::select("PartyMode 01"));

    test::start();
    FakeChange::use();
    FakeChange::changes[0].flags = 0x10;
    CHECK(listsMissions(missionEffects()));
    CHECK(rows::select("PartyMode 01"));
}

/* --- Night vision goggles -------------------------------------------------------------------- */

namespace {

using test::FakeWardrobe;
using Ids = std::vector<uint32_t>;
using Effect = test::Recorded<menu::natives::screenEffect>;
using ClearEffect = test::Recorded<menu::natives::screenEffectClear>;

constexpr int32_t enoughToDress = 70;

enum Piece : uint32_t { Tee = 20, Shades = 30, Chinos = 40, Sneakers = 50, Goggles = 0x94cb20e2 };

struct Town {
    Town() {
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Shades, ClothesSlot::Sunglasses, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Sneakers, ClothesSlot::Shoes, FakeWardrobe::men);
        wardrobe.add(Goggles, ClothesSlot::Goggles);
        Effect::use();
        ClearEffect::use();
        test::putRest(needs<effectNeeds>);
    }

    FakeWardrobe wardrobe;
};

} // namespace

TEST(wearsGogglesForNightVision) {
    test::start();
    Town town;
    town.wardrobe.wear({Tee, Shades, Chinos, Sneakers});
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Screen effects"));
    CHECK(rows::choose("Night vision goggles"));
    test::frames(enoughToDress);
    CHECK(std::ranges::count(town.wardrobe.worn(), Goggles) == 1);
    CHECK_EQUAL(Effect::args[0].u, 0x8655eac1U);

    town.wardrobe.wear({Tee, Chinos, Sneakers, Goggles}); /* the game does not let anybody wear both */
    CHECK(rows::choose("Night vision goggles"));
    test::frames(enoughToDress);
    CHECK(town.wardrobe.worn() == Ids({Tee, Shades, Chinos, Sneakers}));
    CHECK_EQUAL(ClearEffect::count, 1);
}

TEST(takesOffGogglesOfAnEarlierMenu) {
    test::start();
    Town town;
    town.wardrobe.wear({Tee, Chinos, Sneakers, Goggles});
    test::frames(enoughToDress);
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));
}
