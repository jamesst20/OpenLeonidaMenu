#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"

#include "misc/misc.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

/* How the picture looks: colours, lines, night vision and the camera of crashes. */

using namespace ol;

/* --- Colours --------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t colours = 989;
constexpr uint32_t warp = 824;

struct Number {
    uint32_t id;
    float value;
    float unknown;

    friend bool operator==(const Number &, const Number &) = default;
};

/* A change of the picture that sets nine numbers, which the menu borrows. */
struct FakeChange {
    struct Change {
        uint32_t capacity;
        uint32_t count;
        Number *numbers;
    };
    struct Entry {
        uint64_t name;
        Change *change;
    };

    static inline std::vector<Number> numbers;
    static inline Change change;
    static inline Entry entry;
    static inline struct {
        Entry *first;
        uint16_t count;
    } table;
    static inline uint64_t shown;

    static std::vector<Number> own() {
        std::vector<Number> all;
        for (const float value : {1.0F, 0.0F, 0.0F, 0.0F, 0.032F, 0.0F, 1.0F, 0.0F, 0.0F}) {
            all.push_back({.id = warp + static_cast<uint32_t>(all.size()), .value = value, .unknown = 1.0F});
        }
        return all;
    }

    static uint64_t show(uint32_t /*name*/, bool /*again*/, float /*strength*/) {
        shown |= 1U;
        return 1U;
    }

    static void use() {
        numbers = own();
        change = {.capacity = 9, .count = 9, .numbers = numbers.data()};
        entry = {.name = 0xf2bd9102, .change = &change};
        table = {.first = &entry, .count = 1};
        shown = 0;
        test::put(menu::addresses::pictureChanges, &table);
        test::put(menu::addresses::pictureChangeAdd, show);
        test::put(menu::addresses::pictureChangesShown, &shown);
        test::put(menu::values::pictureColors, colours);
        test::put(menu::values::pictureWarp, warp);
    }

    static float valueOf(uint32_t id) {
        for (uint32_t i = 0; i < change.count; i++) {
            if (numbers[i].id == id) {
                return numbers[i].value;
            }
        }
        return -1.0F;
    }

    static bool isAsItWas() { return shown == 0 && change.count == 9 && numbers == own(); }
};

} // namespace

TEST(changesTheColours) {
    test::start("colour_red=150");
    FakeChange::use();
    test::frame();
    CHECK_EQUAL(FakeChange::shown, 1U);
    CHECK_EQUAL(FakeChange::valueOf(colours), 1.0F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x10), 1.5F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x11), 1.0F);
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x13), -1.0F); /* left to its own slider */

    test::openMenu();
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Effects Menu"));
    CHECK(test::choose("Colours"));
    CHECK(test::select("Look"));
    test::press(buttons::padRight);
    CHECK(test::shows("Black and white"));
    CHECK_EQUAL(FakeChange::valueOf(colours + 0x13), 0.0F);

    CHECK(test::choose("Reset colours"));
    test::frame();
    CHECK(FakeChange::isAsItWas());
}

TEST(givesBorrowedColoursBackAfterAnEarlierMenu) {
    test::start();
    FakeChange::use();
    FakeChange::numbers[0] = {.id = colours, .value = 1.0F, .unknown = 1.0F};
    FakeChange::numbers[1] = {.id = colours + 0x10, .value = 2.0F, .unknown = 0.0F};
    FakeChange::change.count = 4;
    FakeChange::shown = 1;
    test::frame();
    CHECK(FakeChange::isAsItWas());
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
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Screen Effects"));
    CHECK(test::choose("Wireframe"));
    test::frame();
    CHECK_EQUAL(selected, 3);
    CHECK(test::choose("Wireframe"));
    test::frame();
    CHECK_EQUAL(selected, 0);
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
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Screen Effects"));
    CHECK(test::choose("Night vision goggles"));
    test::frames(enoughToDress);
    CHECK(std::ranges::count(town.wardrobe.worn(), Goggles) == 1);
    CHECK_EQUAL(Effect::args[0].u, 0x8655eac1U);

    town.wardrobe.wear({Tee, Chinos, Sneakers, Goggles}); /* the game does not let anybody wear both */
    CHECK(test::choose("Night vision goggles"));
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
