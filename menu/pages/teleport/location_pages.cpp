#include "teleport/locations.hpp"

using namespace ol;

namespace {

void go(const CatalogEntry &entry) {
    constexpr float middle = 1.0F; /* of the player, above the ground */
    Vec3 position = positionOf(entry);
    if (position.z <= unknownHeight) {
        Player::teleport(position, Arrival::Ground);
    } else {
        position.z += middle;
        Player::teleport(position);
    }
}

/* Each page has a catalog of its own, as one may be open while another one below it is. */
struct Places {
    Catalog catalog;

    void open(Page &page, List<const CatalogGroup> groups, const Item *above = nullptr) {
        catalog = {
            .groups = groups,
            .choose = go,
            .needs = needs<Player::teleportNeeds>,
            .above = above,
            .gameNameOf = secretNameOf,
        };
        catalog.open(page);
    }
};

Places cards;
Places collectibles;
Places sights;

/* --- Places ---------------------------------------------------------------------------------- */

/* The order of placeKinds */
constexpr const char *kindNames[] = {
    "Shops",  "Food & nightlife", "Fun & sport",       "Cars & fuel",       "Homes & hotels",
    "Travel", "City & money",     "Police & no entry", "Industry & sights",
};
constexpr int32_t kindCount = count(kindNames);
Places placesOf[kindCount];

template <int32_t kind> void openKind(const Page &page);

template <int32_t kind> Page kindPage = {.title = kindNames[kind], .opened = openKind<kind>, .keepsRows = true};

template <int32_t kind> void openKind(const Page & /*page*/) {
    placesOf[kind].open(kindPage<kind>, placeGroups[kind]);
}

template <int32_t kind> constexpr Item kindItem() {
    return Submenu(kindNames[kind], kindPage<kind>);
}

constexpr Item kindItems[] = {
    kindItem<0>(), kindItem<1>(), kindItem<2>(), kindItem<3>(), kindItem<4>(),
    kindItem<5>(), kindItem<6>(), kindItem<7>(), kindItem<8>(),
};
static_assert(count(kindItems) == kindCount, "each kind has its row");

/* --- Collectibles ---------------------------------------------------------------------------- */

Page cardsPage = {
    .title = "Cards",
    .opened = [](const Page & /*page*/) { cards.open(cardsPage, cardGroups); },
    .keepsRows = true,
};

constexpr Item cardsItem = Submenu("Cards", cardsPage).icon(icons::cards).about("All 480 cards, one page for each set");

} // namespace

const Page locationsPage = {.title = "Places", .items = kindItems};

Page collectiblesPage = {
    .title = "Collectibles",
    .opened = [](const Page & /*page*/) { collectibles.open(collectiblesPage, collectibleGroups, &cardsItem); },
    .keepsRows = true,
};

Page sightsPage = {
    .title = "Jumps & sights",
    .opened = [](const Page & /*page*/) { sights.open(sightsPage, sightGroups); },
    .keepsRows = true,
};
