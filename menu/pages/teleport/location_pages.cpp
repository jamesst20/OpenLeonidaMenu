#include "common/distance_text.hpp"
#include "common/fixed_list.hpp"
#include "teleport/found.hpp"
#include "teleport/locations.hpp"
#include "teleport/place_names.hpp"

using namespace ol;

namespace {

const char *placeNameOfCatalog(const CatalogEntry &entry) {
    if (const char *const text = placeGameText(entry.name)) {
        return text;
    }
    return secretNameOf(entry);
}

void go(const CatalogEntry &entry) {
    constexpr float middle = 1.0F; /* of the player, above the ground */
    Vec3 position = positionOf(entry);
    if (position.z <= unknownHeight) {
        Player::teleport(position, Arrival::Ground);
    } else {
        position.z += middle;
        Player::teleport(position, Arrival::Nearby);
    }
}

LastUsed lastPlaces;

constexpr Setting settings[] = {
    {"last_places", lastPlaces.numbers()},
};

void goToPlace(const CatalogEntry &entry) {
    lastPlaces.add(entry);
    go(entry);
}

/* --- What the player already has ------------------------------------------------------------- */

void writeProgress(TextWriter &out, List<const CatalogGroup> groups) {
    const found::Progress progress = found::progressOf(groups);
    if (progress.total > 0) {
        out.append(progress.count, "/", progress.total);
    }
}

void writeNearest(TextWriter &out, List<const CatalogGroup> groups) {
    if (found::progressOf(groups).total == 0) {
        out.write("Looking...");
        return;
    }
    const Vec3 here = Player::current().position();
    if (const CatalogEntry *nearest = found::nearestMissing(groups, here)) {
        const char *const gameName = secretNameOf(*nearest);
        out.append(gameName ? gameName : nearest->name, ", ");
        writeDistance(out, (positionOf(*nearest) - here).horizontal().length());
    } else {
        out.write("You have all");
    }
}

/* Each one is asked about again before, as the player may have it since it was seen last. */
void goToNearest(List<const CatalogGroup> groups) {
    const Vec3 here = Player::current().position();
    while (const CatalogEntry *nearest = found::nearestMissing(groups, here)) {
        switch (found::readState(*nearest)) {
        case found::State::Missing:
            go(*nearest);
            return;
        case found::State::Unknown:
            showProblem("The game does not tell what you have here.");
            return;
        case found::State::Found:
            break;
        }
    }
    showProblem("You have all of these.");
}

/* `groupsOf` gets the row and says what it is about. */
template <List<const CatalogGroup> (*groupsOf)(const Item &row)>
constexpr Item nearestItem = Info("Nearest one missing", nullptr)
                                 .shows([](TextWriter &out, const Item &row) { writeNearest(out, groupsOf(row)); })
                                 .onConfirm([](const Item &row) { goToNearest(groupsOf(row)); })
                                 .icon(icons::pin)
                                 .needs(needs<Player::teleportNeeds, found::stateNeeds>)
                                 .about("Teleports you to the nearest one that you do not have yet");

List<const CatalogGroup> groupOf(const Item &row) {
    return {&row.context<CatalogGroup>(), 1};
}

List<const CatalogGroup> allCards(const Item & /*row*/) {
    return cardGroups;
}

Item withProgress(const Item &row, const CatalogGroup &group) {
    if (!found::isCountedFor(group)) {
        return row;
    }
    return row.named(group.name).with(&group).shows([](TextWriter &out, const Item &item) {
        writeProgress(out, groupOf(item));
    });
}

Item withCheckMark(const Item &row, const CatalogEntry &entry) {
    if (!found::isKnown(entry)) {
        return row;
    }
    return row.checkedWhile(
        [](const Item &item) { return found::stateOf(item.context<CatalogEntry>()) == found::State::Found; });
}

Item nearestAbove(const CatalogGroup &group) {
    return found::isKnownFor(group) ? nearestItem<groupOf>.with(&group) : Catalog::noItem;
}

/* --- The pages ------------------------------------------------------------------------------- */

/* Each page has a catalog of its own, as one may be open while another one below it is. */
struct Places {
    Catalog catalog;

    void (*choose)(const CatalogEntry &entry) = go;

    void open(Page &page, List<const CatalogGroup> groups, const Item *above = nullptr) {
        catalog = {
            .groups = groups,
            .choose = choose,
            .needs = needs<Player::teleportNeeds>,
            .above = above,
            .areNames = true,
            .gameNameOf = placeNameOfCatalog,
            .groupRow = withProgress,
            .entryRow = withCheckMark,
            .aboveEntries = nearestAbove,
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
    "Shops",  "Food & nightlife", "Fun & sport",       "Vehicles & fuel",   "Homes & hotels",
    "Travel", "City & money",     "Police & no entry", "Industry & sights",
};
constexpr int32_t kindCount = count(kindNames);

template <int32_t kind> void openKind(const Page &page);

template <int32_t kind> Page kindPage = {.title = kindNames[kind], .opened = openKind<kind>, .keepsRows = true};

template <int32_t kind> void openKind(const Page & /*page*/) {
    static Places places = {.catalog = {}, .choose = goToPlace};
    places.open(kindPage<kind>, placeGroups[kind]);
}

template <int32_t kind> constexpr Item kindItem() {
    return Submenu(kindNames[kind], kindPage<kind>);
}

constexpr Item kindItems[] = {
    kindItem<0>(), kindItem<1>(), kindItem<2>(), kindItem<3>(), kindItem<4>(),
    kindItem<5>(), kindItem<6>(), kindItem<7>(), kindItem<8>(),
};
static_assert(count(kindItems) == kindCount, "each kind has its row");

/* Those used last, from any of the kinds, and the kinds below them. */
struct PlaceRows {
    constexpr PlaceRows() {
        for (int32_t i = 0; i < count(items); i++) {
            items[i] = i < LastUsed::rowCount ? LastUsed::emptyRow : kindItems[i - LastUsed::rowCount];
        }
    }

    Item items[LastUsed::rowCount + kindCount];
};
constinit PlaceRows placeRows;

void openPlaces(const Page & /*page*/) {
    static constexpr Catalog all = {
        .choose = goToPlace,
        .needs = needs<Player::teleportNeeds>,
        .areNames = true,
        .gameNameOf = placeNameOfCatalog,
    };
    CatalogBranch branches[kindCount];
    for (int32_t i = 0; i < kindCount; i++) {
        branches[i] = {.row = &kindItems[i], .groups = placeGroups[i]};
    }
    lastPlaces.writeRows({placeRows.items, LastUsed::rowCount}, all, branches);
}

/* --- Collectibles ---------------------------------------------------------------------------- */

Page cardsPage = {
    .title = "Cards",
    .opened = [](const Page & /*page*/) { cards.open(cardsPage, cardGroups, &nearestItem<allCards>); },
    .keepsRows = true,
};

constexpr Item cardsItem = Submenu("Cards", cardsPage)
                               .icon(icons::cards)
                               .shows([](TextWriter &out) { writeProgress(out, cardGroups); })
                               .about("All 480 cards, one page for each set");

/* --- Progress -------------------------------------------------------------------------------- */

constexpr Item wholeGameItem = Info("Whole game",
                                    [](TextWriter &out) {
                                        if (const float percent = found::wholeGame(); percent >= 0.0F) {
                                            out.appendFixed(percent, 1).append("%");
                                        }
                                    })
                                   .needs(needs<menu::natives::saveNumber>)
                                   .about("What the game itself counts, with the story and all side jobs");

constexpr Item allCardsItem = Info("Cards", [](TextWriter &out) {
                                  writeProgress(out, cardGroups);
                              }).needs(needs<menu::natives::collectibleFound>);

/* A row for each list that the game counts. */
void openProgress(const Page & /*page*/) {
    static FixedList<Item, Catalog::mostExtra + Catalog::mostGroups> rows;
    rows.clear();
    rows.add(wholeGameItem);
    rows.add(allCardsItem);
    const List<const CatalogGroup> all[] = {collectibleGroups, sightGroups};
    for (const List<const CatalogGroup> &groups : all) {
        for (const CatalogGroup &group : groups) {
            if (found::isCountedFor(group)) {
                rows.add(withProgress(Info(group.name, nullptr), group));
            }
        }
    }
    progressPage.items = rows;
}

} // namespace

const Feature locationsFeature = {.settings = settings};

const Page locationsPage = {
    .title = "Places",
    .items = placeRows.items,
    .opened = openPlaces,
    .hasFixedRows = true,
};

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

Page progressPage = {.title = "Progress", .opened = openProgress, .keepsRows = true};
