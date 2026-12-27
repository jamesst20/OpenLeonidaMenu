#include "check.hpp"
#include "common/game_lists.hpp"
#include "common/people.hpp"
#include "game.hpp"
#include "teleport/locations.hpp"

#include "ol/hash.hpp"

#include <map>
#include <string>
#include <utility>

/* Each entry of a list with favourites needs a name of its own in its group, or else two are favourites at once. */

using namespace ol;

namespace {

int32_t sameNames(List<const CatalogGroup> groups) {
    std::map<std::pair<uint32_t, uint32_t>, const char *> names;
    int32_t same = 0;
    for (const CatalogGroup &group : groups) {
        for (const CatalogEntry &entry : group.entries) {
            const bool isNew =
                names.emplace(std::pair{textKeyOf(group.name), textKeyOf(entry.name)}, entry.name).second;
            if (!isNew) {
                check::fail(__FILE__, __LINE__, std::string(group.name) + " has two of " + entry.name);
                same++;
            }
        }
    }
    return same;
}

} // namespace

TEST(favouritesAreTheOnlyOnesWithTheirName) {
    test::start();
    CHECK_EQUAL(sameNames(vehicleGroups()), 0);
    CHECK_EQUAL(sameNames(weaponGroups()), 0);
    CHECK_EQUAL(sameNames(peopleGroups), 0);
    CHECK_EQUAL(sameNames(placeGroups), 0);
}
