#include "check.hpp"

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
