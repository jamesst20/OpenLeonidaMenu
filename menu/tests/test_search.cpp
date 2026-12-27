#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "common/game_lists.hpp"
#include "common/people.hpp"
#include "core/search.hpp"
#include "ol/ol.hpp"
#include "teleport/locations.hpp"

#include <algorithm>

using namespace ol;

namespace {

/* Whether a search on the first page finds the last entry of each group under this list, and gives back the same one.
 */
void checkGroups(const std::string &list, List<const CatalogGroup> groups) {
    for (const CatalogGroup &group : groups) {
        if (group.entries.size() == 0) {
            continue;
        }
        const CatalogEntry &entry = group.entries[std::min(group.entries.size(), Catalog::mostEntries) - 1];
        const Page &found = search(menuDefinition.firstPage, entry.name);
        const std::string heading = list + ": " + group.name;
        bool isUnderHeading = false;
        bool isFound = false;
        for (const Item &item : found.items) {
            if (item.kind() == ItemKind::Section) {
                isUnderHeading = heading == item.label();
            } else if (isUnderHeading && item.kind() == ItemKind::Action) {
                const PageRow row = openOriginOf(found, item);
                isFound = isFound || &row.item->context<CatalogEntry>() == &entry;
            }
        }
        if (!isFound) {
            check::fail(__FILE__, __LINE__, heading + " > " + entry.name + " is not found");
        }
    }
}

} // namespace

TEST(findsPlacesFromTheFirstPage) {
    using Place = test::Recorded<natives::entitySetPosition>;
    test::start();
    fake::Keyboard::use();
    Place::use();
    test::put(natives::surfaceHeight, +[](NativeContext *context) { context->result[0].u = 1; });
    test::putRest(needs<Player::teleportNeeds>);
    test::openMenu();
    test::press(buttons::r3);
    fake::Keyboard::confirm("delights cabaret");
    CHECK(test::choose("Delights Cabaret"));
    test::frames(20);
    const CatalogEntry *cabaret = nullptr;
    for (const CatalogGroup &group : placeGroups) {
        for (const CatalogEntry &entry : group.entries) {
            cabaret = std::string_view(entry.name) == "Delights Cabaret" ? &entry : cabaret;
        }
    }
    CHECK(cabaret);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, positionOf(*cabaret).x);
    CHECK_EQUAL(Place::argument<Vec3>(2).y, positionOf(*cabaret).y);
}

TEST(findsTheEntriesOfTheLongLists) {
    test::start();
    checkGroups("Places", placeGroups);
    checkGroups("Secrets", secretGroups);
    checkGroups("Spawn Vehicle", vehicleGroups());
    checkGroups("Engine sound", vehicleGroups());
    checkGroups("Pick model", peopleGroups);
    checkGroups("Peds & animals", peopleGroups);
}

/* They only look up their values when they are opened. */
TEST(findsRowsOfPagesThatShowTheGame) {
    test::start();
    for (const char *label : {"Launch vehicle up", "Rainbow paint", "Clean player"}) {
        const Page &found = search(menuDefinition.firstPage, label);
        CHECK(found.items.size() >= 2);
        CHECK_EQUAL(std::string(found.items[1].label()), label);
    }
}
