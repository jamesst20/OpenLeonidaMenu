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

/* Several lists have all vehicles. A make finds each vehicle once, among those to spawn and under its kind. */
TEST(findsVehiclesByTheirMake) {
    test::start();
    const auto timesFound = [](const char *text, VehicleModel model) {
        const Page &found = search(menuDefinition.firstPage, text);
        const CatalogEntry *wanted = nullptr;
        for (const CatalogGroup &group : vehicleGroups()) {
            for (const CatalogEntry &entry : group.entries) {
                wanted = vehicleOf(entry) == model ? &entry : wanted;
            }
        }
        const std::string heading = std::string("Spawn Vehicle: ") + nameOf(infoOf(model)->kind);
        bool isUnderHeading = false;
        int32_t times = 0;
        for (const Item &item : found.items) {
            if (item.kind() == ItemKind::Section) {
                isUnderHeading = heading == item.label();
            } else if (item.kind() == ItemKind::Action && &item.context<CatalogEntry>() == wanted) {
                times += isUnderHeading ? 1 : 100;
            }
        }
        return times;
    };
    CHECK_EQUAL(timesFound("karin", VehicleModel::Futo85), 1);
    CHECK_EQUAL(timesFound("Karin", VehicleModel::Intruder), 1);
    CHECK_EQUAL(timesFound("futo karin", VehicleModel::Futo85), 1);
    CHECK_EQUAL(timesFound("karin", VehicleModel::Sultan), 0);
    CHECK_EQUAL(timesFound("ubermacht", VehicleModel::FCR1000), 1); /* without its dots */
    CHECK_EQUAL(timesFound("karin futo x", VehicleModel::Futo85), 0);
    CHECK(timesFound("futo", VehicleModel::Futo85) > 100); /* by its name, it is in each list */

    /* Nothing else is shown for a make, and everything for a part of one. */
    const auto headingsElsewhere = [](const char *text) {
        const Page &all = search(menuDefinition.firstPage, text);
        int32_t elsewhere = 0;
        for (const Item &item : all.items) {
            if (item.kind() == ItemKind::Section && !std::string_view(item.label()).starts_with("Spawn Vehicle: ")) {
                elsewhere++;
            }
        }
        return elsewhere;
    };
    CHECK_EQUAL(headingsElsewhere("karin"), 0);
    CHECK_EQUAL(headingsElsewhere("pegassi"), 0);
    CHECK(headingsElsewhere("kari") > 0);
    CHECK(headingsElsewhere("car") > 0);                            /* not only what Cartright makes */
    CHECK_EQUAL(timesFound("emperor", VehicleModel::Emperor85), 1); /* by its name, beside those that Emperor makes */
    CHECK_EQUAL(timesFound("emperor", VehicleModel::Sultan), 1);

    /* The biggest make fits. */
    const Page &found = search(menuDefinition.firstPage, "vapid");
    CHECK(std::string(found.items[found.items.size() - 1].label()) != "There is more: add a word");
    for (const VehicleInfo &vehicle : allVehicles()) {
        if (std::string_view(vehicle.make) == "Vapid") {
            CHECK_EQUAL(timesFound("vapid", vehicle.model), 1);
        }
    }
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
