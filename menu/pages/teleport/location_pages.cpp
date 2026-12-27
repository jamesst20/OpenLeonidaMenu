#include "teleport/locations.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

constexpr int32_t stripClubs = 0;
constexpr int32_t nightclubs = 1;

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

Catalog catalogOf(List<const CatalogGroup> groups) {
    return {.groups = groups, .choose = go, .needs = needs<Player::teleportNeeds>};
}

uint32_t favourites[50];

constexpr Setting settings[] = {
    {"favourite_places", favourites},
};

Catalog places;
Catalog secrets;

const Catalog &allPlaces() {
    places = catalogOf(placeGroups);
    places.favourites = favourites;
    return places;
}

} // namespace

const Feature locationsFeature = {.settings = settings};

Page locationsPage = {
    .title = "Places",
    .opened = [](const Page & /*page*/) { allPlaces().open(locationsPage); },
    .keepsRows = true,
};

Page stripClubsPage = {
    .title = "Strip clubs",
    .opened = [](const Page & /*page*/) { allPlaces().openGroup(stripClubsPage, stripClubs); },
};

Page nightclubsPage = {
    .title = "Nightclubs",
    .opened = [](const Page & /*page*/) { allPlaces().openGroup(nightclubsPage, nightclubs); },
};

Page secretsPage = {
    .title = "Secrets",
    .opened =
        [](const Page & /*page*/) {
            secrets = catalogOf(secretGroups);
            secrets.open(secretsPage);
        },
    .keepsRows = true,
};
