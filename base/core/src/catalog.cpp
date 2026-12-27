#include "ol/catalog.hpp"

#include "ol/game.hpp"
#include "ol/hash.hpp"
#include "ol/icons.hpp"

namespace ol {

namespace {

/* One catalog is open at a time, so all of them share these. */
const Catalog *current;
Item groupItems[Catalog::mostGroups + 2]; /* with the item above them, and the favourites */
char groupLabels[Catalog::mostGroups][64];
Page groupPages[Catalog::mostGroups];
Item entryItems[Catalog::mostEntries];
char gameNames[4096]; /* one after the other */
size_t gameNamesLength;

Texture pictureOf(const Item &item) {
    return item.context<CatalogEntry>().picture;
}

void choose(const Item &item) {
    current->choose(item.context<CatalogEntry>());
}

/* The items of a group, without the entries there is no room for. */
List<const Item> itemsOf(const CatalogGroup &group) {
    return {entryItems, clamp(group.entries.size(), 0, Catalog::mostEntries)};
}

/* --- Favourites ------------------------------------------------------------------------------ */

char favouritesLabel[32];

uint32_t keyOf(const CatalogGroup &group, const CatalogEntry &entry) {
    const uint32_t key = (textKeyOf(group.name) * 31U) + textKeyOf(entry.name);
    return key != 0 ? key : 1; /* 0 is a free place */
}

const CatalogGroup *groupOf(const CatalogEntry &entry) {
    for (const CatalogGroup &group : current->groups) {
        if (&entry >= group.entries.begin() && &entry < group.entries.end()) {
            return &group;
        }
    }
    return nullptr;
}

/* The place of a key, or that of the first free one for 0. -1 when it is not there. */
int32_t placeOf(uint32_t key) {
    const List<uint32_t> all = current->favourites;
    for (int32_t i = 0; i < all.size(); i++) {
        if (all[i] == key) {
            return i;
        }
    }
    return -1;
}

bool isFavourite(const CatalogEntry &entry) {
    const CatalogGroup *const group = groupOf(entry);
    return group && placeOf(keyOf(*group, entry)) >= 0;
}

/* Calls the function with each favourite that the catalog still has, in the order of the groups. */
template <typename Function> void eachFavourite(Function function) {
    if (current->favourites.size() == 0 || current->favourites[0] == 0) {
        return;
    }
    for (const CatalogGroup &group : current->groups) {
        for (const CatalogEntry &entry : group.entries) {
            if (placeOf(keyOf(group, entry)) >= 0) {
                function(entry);
            }
        }
    }
}

/* The free places stay at the end. */
void takeOff(int32_t place) {
    const List<uint32_t> all = current->favourites;
    for (int32_t i = place; i < all.size() - 1; i++) {
        all[i] = all[i + 1];
    }
    all[all.size() - 1] = 0;
}

const char *favouriteAction(const Item &item) {
    if (item.kind() != ItemKind::Action) {
        return nullptr; /* the text on an empty page */
    }
    return isFavourite(item.context<CatalogEntry>()) ? "Not favourite" : "Favourite";
}

void changeFavourite(const Item &item) {
    const auto &entry = item.context<CatalogEntry>();
    const CatalogGroup *const group = groupOf(entry);
    if (!group) {
        return;
    }
    const uint32_t key = keyOf(*group, entry);
    if (const int32_t place = placeOf(key); place >= 0) {
        takeOff(place);
        showHelp("It is not a favourite any more.");
    } else if (const int32_t free = placeOf(0); free >= 0) {
        current->favourites[free] = key;
        showHelp("It is a favourite now.");
    } else {
        showHelp("There is no room for more favourites.");
    }
}

constexpr SquareAction changesFavourites = {.use = changeFavourite, .name = favouriteAction};

/* What stands in brackets at the end of a name, with the space before it. */
const char *noteOf(const char *name) {
    while (*name != '\0' && (name[0] != ' ' || name[1] != '(')) {
        name++;
    }
    return name;
}

/* Copied when it comes from the game, which may move its texts. */
const char *nameOf(const CatalogEntry &entry) {
    const char *const name = current->gameNameOf ? current->gameNameOf(entry) : nullptr;
    constexpr size_t longest = 64;
    if (!name || gameNamesLength + longest > sizeof gameNames) {
        return entry.name;
    }
    TextWriter copy(&gameNames[gameNamesLength], longest);
    copy.append(name, noteOf(entry.name));
    gameNamesLength += copy.length() + 1;
    return copy.text();
}

/* --- The pages ------------------------------------------------------------------------------- */

Page favouritesPage;

void openFavourites(const Page & /*page*/) {
    int32_t used = 0;
    gameNamesLength = 0;
    eachFavourite([&used](const CatalogEntry &entry) {
        if (used < Catalog::mostEntries) {
            entryItems[used++] = Action(nameOf(entry), choose).with(&entry).needs(current->needs);
        }
    });
    if (used == 0) {
        entryItems[used++] = Info("Square on a row of the lists adds it", nullptr);
    }
    favouritesPage.items = {entryItems, used};
}

Texture pictureOfFavourite(const Item &item) {
    return item.kind() == ItemKind::Action ? pictureOf(item) : Texture{};
}

constexpr SquareAction changesAndShowsFavourites = {
    .use =
        [](const Item &item) {
            changeFavourite(item);
            openFavourites(favouritesPage);
        },
    .name = favouriteAction,
};

Item favouritesItem() {
    int32_t size = 0;
    eachFavourite([&size](const CatalogEntry & /*entry*/) { size++; });
    TextWriter(favouritesLabel).append("Favourites (", size, ")");
    favouritesPage.title = "Favourites";
    favouritesPage.opened = openFavourites;
    favouritesPage.picture = pictureOfFavourite;
    favouritesPage.square = &changesAndShowsFavourites;
    return Submenu(favouritesLabel, favouritesPage)
        .icon(icons::star)
        .about("Square on a row of the lists adds it here");
}

void writeEntries(const CatalogGroup &group) {
    gameNamesLength = 0;
    for (int32_t i = 0; i < itemsOf(group).size(); i++) {
        const CatalogEntry &entry = group.entries[i];
        entryItems[i] = Action(nameOf(entry), choose).with(&entry).needs(current->needs);
    }
}

void openGroupPage(const Page &page) {
    writeEntries(current->groups[static_cast<int32_t>(&page - groupPages)]);
}

} // namespace

void Catalog::openGroup(Page &page, int32_t group) const {
    current = this;
    page.items = itemsOf(groups[group]);
    page.picture = pictureOf;
    page.square = favourites.size() > 0 ? &changesFavourites : nullptr;
    writeEntries(groups[group]);
}

void Catalog::open(Page &page) const {
    current = this;
    int32_t used = 0;
    if (above) {
        groupItems[used++] = *above;
    }
    if (favourites.size() > 0) {
        groupItems[used++] = favouritesItem();
    }
    for (int32_t i = 0; i < groups.size() && i < mostGroups; i++) {
        const CatalogGroup &group = groups[i];
        TextWriter(groupLabels[i]).append(group.name, " (", group.entries.size(), ")");
        groupPages[i] = {
            .title = group.name,
            .items = itemsOf(group),
            .opened = openGroupPage,
            .picture = pictureOf,
            .square = favourites.size() > 0 ? &changesFavourites : nullptr,
            .keepsRows = true,
        };
        groupItems[used++] = Submenu(groupLabels[i], groupPages[i]).icon(group.icon);
    }
    page.items = {groupItems, used};
}

} // namespace ol
