#pragma once

#include "ol/menu.hpp"

/* Pages for a long list in groups, such as the vehicles: one page with the groups, and one for each
 * group with its entries and their pictures. */

namespace ol {

struct CatalogEntry {
    const char *name = "";
    uint64_t id = 0;
    Texture picture;
};

struct CatalogGroup {
    const char *name = "";
    uint32_t icon = 0;
    List<const CatalogEntry> entries;
};

struct Catalog {
    static constexpr int32_t mostGroups = 51;
    static constexpr int32_t mostEntries = 400; /* in one group */

    List<const CatalogGroup> groups;
    void (*choose)(const CatalogEntry &entry) = nullptr;
    const OffsetId *needs = nullptr;
    const Item *above = nullptr; /* one more item, above the groups */

    /* The game's own name for an entry in the player's language, or nullptr to show the name in the list. A note at
     * the end of that name, such as "(old)", stays behind the game's name. */
    const char *(*gameNameOf)(const CatalogEntry &entry) = nullptr;

    /* The player's favourites, as numbers that a setting keeps. Square on an entry adds it or takes it off again, and
     * they have a page of their own above the groups. An entry is known by its name in the list and that of its group,
     * so a favourite is lost when one of them changes. */
    List<uint32_t> favourites;

    /* Fills the page with the groups. Call it from the page's `opened`. */
    void open(Page &page) const;

    /* Fills the page with the entries of one group. */
    void openGroup(Page &page, int32_t group) const;
};

} // namespace ol
