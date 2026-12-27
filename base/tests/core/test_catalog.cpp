#include "check.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

constexpr CatalogEntry cars[] = {
    {.name = "Fast car", .id = 0x11, .picture = {.name = 0xA1}},
    {.name = "Slow car", .id = 0x22, .picture = {}},
};
constexpr CatalogEntry boats[] = {
    {.name = "Boat", .id = 0x33, .picture = {.name = 0xB1, .square = true}},
};
constexpr CatalogGroup groups[] = {
    {.name = "Cars", .icon = icons::car, .entries = cars},
    {.name = "Boats", .icon = icons::boat, .entries = boats},
};

uint64_t chosen;

void choose(const CatalogEntry &entry) {
    chosen = entry.id;
}

constexpr Item lastOne = Action("Last one", [] {});

} // namespace

TEST(aCatalogListsItsGroups) {
    constexpr Catalog all = {.groups = groups, .choose = choose};
    Page page = {.title = "All"};
    all.open(page);
    CHECK_EQUAL(page.items.size(), 2);
    CHECK_EQUAL(page.items[0].label(), "Cars (2)");
    CHECK_EQUAL(page.items[1].label(), "Boats (1)");
    CHECK_EQUAL(page.items[1].currentIcon().texture, icons::boat);

    constexpr Catalog more = {.groups = groups, .choose = choose, .above = &lastOne};
    more.open(page);
    CHECK_EQUAL(page.items.size(), 3);
    CHECK_EQUAL(page.items[0].label(), "Last one");
    CHECK_EQUAL(page.items[1].label(), "Cars (2)");
}

TEST(aCatalogGroupListsItsEntries) {
    constexpr Catalog all = {.groups = groups, .choose = choose};
    Page page = {.title = "Boats"};
    all.openGroup(page, 1);
    CHECK_EQUAL(page.items.size(), 1);
    const Item &boat = page.items[0];
    CHECK_EQUAL(boat.label(), "Boat");
    CHECK_EQUAL(page.picture(boat).name, 0xB1);
    CHECK(page.picture(boat).square);
    boat.action()(boat);
    CHECK_EQUAL(chosen, 0x33);
}

TEST(aCatalogHasFavourites) {
    static uint32_t kept[2];
    kept[0] = kept[1] = 0;
    constexpr Catalog all = {.groups = groups, .choose = choose, .favourites = kept};
    test::start();
    Page page = {.title = "All"};
    all.open(page);
    CHECK_EQUAL(page.items.size(), 3);
    CHECK_EQUAL(page.items[0].label(), "Favourites (0)");
    const Page &favourites = page.items[0].page();
    favourites.opened(favourites);
    CHECK_EQUAL(favourites.items.size(), 1);
    CHECK(!favourites.square->name(favourites.items[0]));

    const Page &cars = page.items[1].page();
    cars.opened(cars);
    CHECK_EQUAL(cars.square->name(cars.items[1]), "Favourite");
    cars.square->use(cars.items[1]);
    CHECK_EQUAL(cars.square->name(cars.items[1]), "Not favourite");
    const Page &boats = page.items[2].page();
    boats.opened(boats);
    boats.square->use(boats.items[0]);
    CHECK(kept[0] != 0 && kept[1] != 0 && kept[0] != kept[1]);
    cars.opened(cars);
    cars.square->use(cars.items[0]);
    CHECK(test::game.help.find("no room") != std::string::npos);

    all.open(page);
    CHECK_EQUAL(page.items[0].label(), "Favourites (2)");
    favourites.opened(favourites);
    CHECK_EQUAL(favourites.items.size(), 2);
    CHECK_EQUAL(favourites.items[0].label(), "Slow car");
    CHECK_EQUAL(favourites.items[1].label(), "Boat");
    CHECK_EQUAL(favourites.picture(favourites.items[1]).name, 0xB1);
    favourites.items[1].action()(favourites.items[1]);
    CHECK_EQUAL(chosen, 0x33);
    favourites.square->use(favourites.items[0]);
    CHECK_EQUAL(favourites.items.size(), 1);
    CHECK_EQUAL(favourites.items[0].label(), "Boat");
    CHECK_EQUAL(kept[1], 0);
}

TEST(aCatalogPrefersTheGamesNames) {
    static constexpr CatalogEntry boats[] = {
        {.name = "Boat", .id = 1}, {.name = "Boat (old)", .id = 2}, {.name = "Raft"}};
    static constexpr CatalogGroup group = {.name = "Boats", .entries = boats};
    static char fromTheGame[] = "Bateau";
    constexpr Catalog all = {
        .groups = {&group, 1},
        .choose = choose,
        .gameNameOf = [](const CatalogEntry &entry) -> const char * { return entry.id != 0 ? fromTheGame : nullptr; },
    };
    Page page = {.title = "Boats"};
    all.openGroup(page, 0);
    fromTheGame[0] = 'X';
    CHECK_EQUAL(page.items[0].label(), "Bateau");
    CHECK_EQUAL(page.items[1].label(), "Bateau (old)");
    CHECK_EQUAL(page.items[2].label(), "Raft");
}
