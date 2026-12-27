#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/nav.hpp"
#include "core/search.hpp"

#include <algorithm>

using namespace ol;
using fake::Keyboard;

namespace {

void startWithKeyboard(const char *settings = nullptr) {
    test::start(settings);
    Keyboard::use();
    test::openMenu();
}

void searchFor(const char *text) {
    test::press(buttons::r3);
    Keyboard::confirm(text);
}

} // namespace

TEST(findsRowsOnThePageAndBelowIt) {
    startWithKeyboard();
    searchFor("car");
    CHECK(test::shows(">Search: car<"));
    CHECK(test::shows(">Cars<")); /* the page they are on */
    CHECK(test::shows(">Car A<"));
    CHECK(test::shows(">Car C<"));
    CHECK(!test::shows(">Scale<"));
    CHECK(test::shows(">1/4<"));

    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(aFoundRowWorks) {
    startWithKeyboard();
    searchFor("flag");
    const bool before = test::flag;
    test::press(buttons::cross);
    CHECK_EQUAL(test::flag, !before);
}

TEST(aFoundRowKeepsItsPicture) {
    startWithKeyboard();
    searchFor("car b");
    CHECK_EQUAL(selectedItem()->context<Texture>().name, 0xB1U);
    CHECK(test::shows(">Car B<"));
}

TEST(searchingAgainStartsAtTheSamePage) {
    startWithKeyboard();
    searchFor("car");
    test::press(buttons::padDown);
    searchFor("speed");
    CHECK(Keyboard::start == u"car");
    CHECK(test::shows(">Speed<"));
    CHECK(!test::shows(">Car A<"));
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(tellsWhenNothingIsFound) {
    startWithKeyboard();
    searchFor("xyz");
    CHECK(test::shows(">Nothing found<"));
    test::press(buttons::cross);
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(theMenuWaitsForTheKeyboard) {
    startWithKeyboard();
    test::press(buttons::r3);
    CHECK_EQUAL(Keyboard::opened, 1);
    test::press(buttons::circle); /* on the keyboard */
    CHECK(isMenuOpen());

    /* The HUD may be gone behind the keyboard. */
    test::game.isHudVisible = false;
    test::frames(100);
    CHECK(isMenuOpen());
    Keyboard::cancel();
    test::frame(buttons::circle);
    CHECK(isMenuOpen());
    test::game.isHudVisible = true;
    test::frames(3);
    CHECK(test::shows("Main Page"));
    test::press(buttons::circle);
    CHECK(!isMenuOpen());
}

TEST(theOpenComboEndsALostKeyboard) {
    startWithKeyboard();
    test::press(buttons::r3);
    test::frames(3);
    CHECK(isTyping());
    test::press(test::openCombo);
    CHECK(!isTyping());
    CHECK(!isMenuOpen());
}

TEST(onlyATapSearches) {
    startWithKeyboard();
    CHECK_EQUAL(test::frame(buttons::r3) & buttons::r3, buttons::r3);
    for (int32_t i = 0; i < 40; i++) {
        test::frame(buttons::r3);
    }
    test::frame();
    CHECK_EQUAL(Keyboard::opened, 0);

    test::frame(buttons::r3);
    test::frame(buttons::r3 | buttons::padRight); /* closes the menu */
    test::frame();
    CHECK(!isMenuOpen());
    CHECK_EQUAL(Keyboard::opened, 0);
}

TEST(searchingCanBeSwitchedOff) {
    startWithKeyboard("search_r3=0\n");
    CHECK_EQUAL(test::frame(buttons::r3) & buttons::r3, 0U);
    test::frame();
    CHECK_EQUAL(Keyboard::opened, 0);
}

/* --- What is found --------------------------------------------------------------------------- */

namespace {

constexpr CatalogEntry boats[] = {{.name = "Caf\u00c9 Racer"}, {.name = "Barge"}};
constexpr CatalogEntry bikes[] = {{.name = "Racer 500"}, {.name = "Old bike"}};
constexpr CatalogGroup groups[] = {{.name = "Boats", .entries = boats}, {.name = "Bikes", .entries = bikes}};
const char *chosen;
constexpr Catalog catalog = {
    .groups = groups,
    .choose = [](const CatalogEntry &entry) { chosen = entry.name; },
};
Page catalogPage = {.title = "Spawn"};

int32_t openings;
constexpr Item hiddenItems[] = {Info("Racer details", nullptr)};
constexpr Page hiddenPage = {
    .title = "Hidden",
    .items = hiddenItems,
    .opened = [](const Page & /*page*/) { openings++; },
};
extern const Page loopPage;
constexpr Item loopItems[] = {
    Section("Racer"),
    Submenu("Loop", loopPage),
    Submenu("Racers", hiddenPage),
};
constexpr Page loopPage = {.title = "Loop", .items = loopItems};

} // namespace

TEST(findsTheEntriesOfACatalog) {
    catalog.open(catalogPage);
    const Page &found = search(catalogPage, "RACER");
    CHECK_EQUAL(found.items.size(), 4); /* with the names of both groups */
    CHECK_EQUAL(std::string(found.items[0].label()), "Boats");
    CHECK_EQUAL(std::string(found.items[3].label()), "Racer 500");
    found.items[3].action()(found.items[3]);
    CHECK_EQUAL(std::string(chosen), "Racer 500");
    CHECK_EQUAL(found.picture(found.items[3]).name, 0U);

    CHECK_EQUAL(search(catalogPage, " cafe  ra ").items.size(), 2);
    CHECK_EQUAL(std::string(search(catalogPage, "racer x").items[0].label()), "Nothing found");
}

/* The groups of a catalog share their rows, so the last one that was searched is not the one of the row. */
TEST(aFoundEntryOfACatalogIsTheOneThatIsUsed) {
    static Page page = {.title = "Spawn"};
    catalog.open(page);
    Navigation navigation(page, 10, test::openCombo);
    Input input;
    const auto tap = [&](uint32_t button) {
        input = nextInput(input, button, button, {}, {});
        navigation.update(input);
        input = nextInput(input, 0, 0, {}, {});
        navigation.update(input);
    };
    tap(test::openCombo);
    navigation.show(search(page, "racer"));
    chosen = "";
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Caf\u00c9 Racer");
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Racer 500");
}

TEST(aFoundEntryKeepsTheNameOfTheGame) {
    static constexpr Catalog translated = {
        .groups = groups,
        .choose = [](const CatalogEntry &entry) { chosen = entry.name; },
        .gameNameOf = [](const CatalogEntry &entry) { return &entry == &boats[0] ? "Bateau" : "Velo"; },
    };
    static Page page = {.title = "Spawn"};
    translated.open(page);
    const Page &found = search(page, "bateau");
    CHECK_EQUAL(found.items.size(), 2);
    CHECK_EQUAL(std::string(found.items[1].label()), "Bateau");
}

/* Two catalogs in one menu use the same pages for their groups. */
TEST(findsTheEntriesOfAllLists) {
    static Page spawnPage;
    static Page soundPage;
    static const char *sound;
    static constexpr Catalog sounds = {
        .groups = groups,
        .choose = [](const CatalogEntry &entry) { sound = entry.name; },
        .gameNameOf = [](const CatalogEntry &entry) { return &entry == &bikes[1] ? "Vieux velo" : nullptr; },
    };
    spawnPage = {
        .title = "Spawn",
        .opened = [](const Page & /*page*/) { catalog.open(spawnPage); },
        .keepsRows = true,
    };
    soundPage = {
        .title = "Sound",
        .opened = [](const Page & /*page*/) { sounds.open(soundPage); },
        .keepsRows = true,
    };
    static constexpr Item items[] = {
        Submenu("Spawn", spawnPage),
        Submenu("Sound", soundPage),
        Info("Old bikes", nullptr),
    };
    static constexpr Page first = {.title = "First", .items = items};
    Navigation navigation(first, 10, test::openCombo);
    Input input;
    const auto tap = [&](uint32_t button) {
        input = nextInput(input, button, button, {}, {});
        navigation.update(input);
        input = nextInput(input, 0, 0, {}, {});
        navigation.update(input);
    };
    tap(test::openCombo);
    const Page &found = search(first, "bike");
    navigation.show(found);
    const char *const expected[] = {"Old bikes", "Spawn", "Bikes (2)", "Spawn: Bikes",
                                    "Old bike",  "Sound", "Bikes (2)"};
    CHECK_EQUAL(found.items.size(), count(expected));
    for (int32_t i = 0; i < std::min(found.items.size(), count(expected)); i++) {
        CHECK_EQUAL(std::string(found.items[i].label()), expected[i]);
    }
    chosen = sound = "";
    tap(buttons::padDown);
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Old bike");
    CHECK_EQUAL(std::string(sound), "");

    /* A group opens with its own entries. */
    tap(buttons::padUp);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(navigation.top().page->items[1].label()), "Old bike");
    tap(buttons::circle);
    tap(buttons::padDown);
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(navigation.top().page->items[1].label()), "Vieux velo");
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(sound), "Old bike");
}

TEST(findsRowsThatAreAlwaysThere) {
    static int32_t value;
    static constexpr IntRange values = {.min = 0, .max = 100, .step = 1, .initial = 0};
    static constexpr Item timeItems[] = {Number("Hour", value, values)};
    static constexpr Page timePage = {
        .title = "Time",
        .items = timeItems,
        .opened = [](const Page & /*page*/) { value = 12; },
        .hasFixedRows = true,
    };
    static constexpr Item items[] = {Submenu("Clock", timePage)};
    static constexpr Page first = {.title = "First", .items = items};
    const Page &found = search(first, "hour");
    CHECK_EQUAL(found.items.size(), 2);
    value = 3;
    const PageRow row = openOriginOf(found, found.items[1]);
    CHECK_EQUAL(value, 12);
    CHECK(row.page == &timePage && row.item == &timeItems[0]);
}

TEST(tellsWhenThereAreMoreRowsThanFit) {
    static CatalogEntry entries[Catalog::mostEntries];
    for (CatalogEntry &entry : entries) {
        entry.name = "Entry";
    }
    static constexpr CatalogGroup many[] = {{.name = "Many", .entries = entries}};
    static constexpr Catalog full = {.groups = many, .choose = [](const CatalogEntry & /*entry*/) {}};
    static Page page = {.title = "Full"};
    full.open(page);
    const Page &found = search(page, "entry");
    CHECK_EQUAL(std::string(found.items[found.items.size() - 1].label()), "There is more: add a word");
    CHECK_EQUAL(std::string(found.items[found.items.size() - 2].label()), "Entry");
    CHECK_EQUAL(search(page, "nothing like it").items.size(), 1);
}

TEST(aSearchLeavesPagesAloneThatHaveToBeOpened) {
    openings = 0;
    const Page &found = search(loopPage, "racer");
    CHECK_EQUAL(found.items.size(), 1);
    CHECK_EQUAL(std::string(found.items[0].label()), "Racers");
    CHECK_EQUAL(openings, 0);
}
