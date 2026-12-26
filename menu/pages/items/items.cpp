#include "items/items.hpp"

#include "common/common.hpp"
#include "items/item_pickups.hpp"

using namespace ol;

namespace {

constexpr const char *amountNames[] = {"1", "5", "10", "25", nullptr};
constexpr int32_t amounts[] = {1, 5, 10, 25};
int32_t amount;

void give(const CatalogEntry &entry) {
    const Inventory inventory = Player::current().inventory();
    const auto item = static_cast<ItemId>(entry.id);
    if (!inventory.giveItem(item, amounts[amount])) {
        showHelp("The game refused it. There may be no room for more.");
        return;
    }
    /* It arrives some frames later. */
    Scheduler::later({.seconds = 0.5F}, [item] {
        static char text[48];
        showHelp(TextWriter(text).append("You have ", Player::current().inventory().amountOf(item), " now.").text());
    });
}

const char *gameNameOf(const CatalogEntry &entry) {
    return nameOf(ClothesPiece{.id = static_cast<uint32_t>(entry.id)}); /* the same for every item that is no garment */
}

constexpr Item amountItem = Choice("How many", amount, amountNames).withoutPosition().about("The game may give fewer when there is no room.");

extern Page listPage;

void openList(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = itemGroups,
        .choose = give,
        .needs = needs<Inventory::itemNeeds>,
        .above = &amountItem,
        .gameNameOf = gameNameOf,
    };
    catalog.open(listPage);
}

Page listPage = {.title = "All items", .opened = openList};

extern Page dropPage;

constexpr Item wayItem = Choice("Way", pickupWay, pickupWayNames)
    .withoutPosition()
    .about("Try A, B and C with the same item, and see which one ends up in your backpack.");

void openDrops(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = itemGroups,
        .choose = [](const CatalogEntry &entry) { dropItem(static_cast<uint32_t>(entry.id)); },
        .needs = needs<pickupNeeds>,
        .above = &wayItem,
        .gameNameOf = gameNameOf,
    };
    catalog.open(dropPage);
}

Page dropPage = {.title = "Put an item on the ground", .opened = openDrops};

void giveKit() {
    constexpr uint32_t kit[] = {0xd2801c3f, 0x5d2bdb2e, 0x11b52f05, 0x54e65fba, 0x291f11d3}; /* First Aid Kit, Trauma Kit, Adrenaline, Lockpick, Bolt Cutters */
    const Inventory inventory = Player::current().inventory();
    int32_t given = 0;
    for (const uint32_t item : kit) {
        given += inventory.giveItem(static_cast<ItemId>(item)) ? 1 : 0;
    }
    static char text[48];
    showHelp(TextWriter(text).append("Items added: ", given, " of ", count(kit)).text());
}

constexpr Setting settings[] = {{"items_amount", amount, amountNames, 0}, {"items_pickup_way", pickupWay, pickupWayNames, 0}};

constexpr Item items[] = {
    Submenu("All items", listPage).icon(icons::backpack).about("Save your game before you try new ones."),
    Submenu("Put an item on the ground (test)", dropPage)
        .icon(icons::pin)
        .about("As a real pickup, for items that the game does not let you be given. Save your game first.")
        .needs(needs<pickupNeeds>),
    Action("Give a starter kit", giveKit)
        .icon(icons::toolbox)
        .about("First aid kit, trauma kit, adrenaline, lockpick and bolt cutters.")
        .needs(needs<Inventory::itemNeeds>),
};

} // namespace

const Feature itemsFeature = {.settings = settings};

const Page itemsPage = {.title = "Items", .items = items};
