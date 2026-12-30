#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/game_lists.hpp"
#include "common/people.hpp"
#include "core/search.hpp"
#include "ol/ol.hpp"
#include "teleport/locations.hpp"
#include "tree/tree.hpp"
#include "vehicle/vehicle.hpp"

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
    CHECK(rows::choose("Delights Cabaret"));
    test::frames(20);
    const CatalogEntry *cabaret = nullptr;
    for (const List<const CatalogGroup> &kind : placeGroups) {
        for (const CatalogGroup &group : kind) {
            for (const CatalogEntry &entry : group.entries) {
                cabaret = std::string_view(entry.name) == "Delights Cabaret" ? &entry : cabaret;
            }
        }
    }
    CHECK(cabaret);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, positionOf(*cabaret).x);
    CHECK_EQUAL(Place::argument<Vec3>(2).y, positionOf(*cabaret).y);
}

TEST(findsTheEntriesOfTheLongLists) {
    test::start();
    const int32_t first = locationsPage.items.size() - placeGroups.size(); /* below those used last */
    for (int32_t i = 0; i < placeGroups.size(); i++) {
        checkGroups(locationsPage.items[first + i].label(), placeGroups[i]);
    }
    checkGroups("Collectibles", cardGroups);
    checkGroups("Collectibles", collectibleGroups);
    checkGroups("Jumps & sights", sightGroups);
    checkGroups("All vehicles", vehicleGroups());
    checkGroups("Engine sound", vehicleGroups());
    checkGroups("Who they are", peopleGroups);
    checkGroups("Choose who", peopleGroups);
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
        const std::string heading = std::string("All vehicles: ") + nameOf(infoOf(model)->kind);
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

    /* The vehicles of a make come first, and the other rows with that word below them. */
    struct Headings {
        int32_t elsewhere = 0;
        bool areVehiclesFirst = true;
    };
    const auto headingsOf = [](const char *text) {
        Headings headings;
        for (const Item &item : search(menuDefinition.firstPage, text).items) {
            if (item.kind() != ItemKind::Section) {
                continue;
            }
            if (!std::string_view(item.label()).starts_with("Spawn Vehicle: ")) {
                headings.elsewhere++;
            } else if (headings.elsewhere > 0) {
                headings.areVehiclesFirst = false;
            }
        }
        return headings;
    };
    for (const char *const make : {"karin", "emperor"}) {
        CHECK(headingsOf(make).areVehiclesFirst);
        CHECK(headingsOf(make).elsewhere > 0);
    }
    CHECK(headingsOf("kari").elsewhere > 0);
    CHECK(headingsOf("car").elsewhere > 0);                      /* not only what Cartright makes */
    CHECK(timesFound("emperor", VehicleModel::Emperor85) > 100); /* by its name, also in other lists */
    CHECK_EQUAL(timesFound("emperor", VehicleModel::Sultan), 1);

    /* "Ready-made versions" has each vehicle too. A make finds them there when the search starts there or in one of its
     * groups, and each of them once. */
    const auto readyRows = [](const Page &from, const char *text, VehicleModel model) {
        const Page &all = search(from, text);
        const CatalogEntry *wanted = nullptr;
        for (const CatalogGroup &group : vehicleGroups()) {
            for (const CatalogEntry &entry : group.entries) {
                wanted = vehicleOf(entry) == model ? &entry : wanted;
            }
        }
        int32_t rows = 0;
        for (const Item &item : all.items) {
            rows += item.kind() == ItemKind::Submenu && &item.context<CatalogEntry>() == wanted ? 1 : 0;
        }
        return rows;
    };
    looksPage.opened(looksPage); /* the player is on it */
    CHECK_EQUAL(readyRows(looksPage, "karin", VehicleModel::Futo85), 1);
    CHECK_EQUAL(readyRows(looksPage, "futo karin", VehicleModel::Futo85), 1);
    CHECK_EQUAL(readyRows(looksPage, "karin", VehicleModel::Sultan), 0);
    CHECK_EQUAL(readyRows(looksPage, "futo", VehicleModel::Futo85), 1); /* by its name too */
    CHECK_EQUAL(readyRows(menuDefinition.firstPage, "futo", VehicleModel::Futo85), 0);
    CHECK_EQUAL(readyRows(menuDefinition.firstPage, "karin", VehicleModel::Futo85), 0);
    CHECK_EQUAL(readyRows(vehiclesTree, "karin", VehicleModel::Futo85), 0);
    const Page *futoGroup = nullptr;
    for (const Item &group : looksPage.items) {
        if (std::string_view(group.label()) == nameOf(infoOf(VehicleModel::Futo85)->kind)) {
            futoGroup = &group.page();
        }
    }
    CHECK(futoGroup != nullptr);
    if (futoGroup) {
        futoGroup->opened(*futoGroup); /* the player is on it */
        CHECK_EQUAL(readyRows(*futoGroup, "karin", VehicleModel::Futo85), 1);
        CHECK_EQUAL(readyRows(*futoGroup, "pegassi", VehicleModel::Futo85), 0);
    }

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
TEST(findsRowsByWordsThatOthersUseForThem) {
    test::start();
    constexpr const char *wanted[][2] = {
        {"noclip", "No clip"},
        {"qte", "Help with button prompts"},
        {"ragdoll", "Never fall over"},
        {"psychokinesis", "Vehicles float around me"},
        {"http", "Allow external apps"},
        {"spawn car", "Get a vehicle"},
        {"delete all", "Remove all bodyguards"},
    };
    for (const auto &[words, label] : wanted) {
        const Page &found = search(menuDefinition.firstPage, words);
        const bool isFound = std::ranges::any_of(
            found.items, [&](const Item &item) { return std::string(item.label()) == std::string(label); });
        if (!isFound) {
            check::fail(__FILE__, __LINE__, std::string(words) + " does not find " + label);
        }
    }
}

TEST(findsRowsOfPagesThatShowTheGame) {
    test::start();
    for (const char *label : {"Launch my vehicle into the sky", "Rainbow paint", "Clean me"}) {
        const Page &found = search(menuDefinition.firstPage, label);
        CHECK(found.items.size() >= 2);
        CHECK_EQUAL(std::string(found.items[1].label()), label);
    }
}
