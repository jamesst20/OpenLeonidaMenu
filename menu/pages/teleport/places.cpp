#include "common/saved_list.hpp"
#include "teleport/saved_place.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

SavedPlace places[11];

constinit SavedList<count(places)> list({
    .useName = "Go there",
    .saveName = "Save the place where I am now",
    .saveAbout = "Your places stay in the settings of the menu",
    .use = [](int32_t slot) { Player::teleport(places[slot].position()); },
    .save = [](int32_t slot) { places[slot] = SavedPlace::of(Player::current().position()); },
    .clear = [](int32_t slot) { places[slot] = {}; },
    .isEmpty = [](int32_t slot) { return places[slot].isEmpty(); },
    .write = [](TextWriter &out, int32_t slot) { out.append(places[slot].x / 10, ", ", places[slot].y / 10); },
    .useNeeds = needs<Player::teleportNeeds>,
});

constexpr const IntRange &range = SavedPlace::range;

constexpr Setting settings[] = {
    {"place0_x", places[0].x, range},
    {"place0_y", places[0].y, range},
    {"place0_z", places[0].z, range},
    {"place1_x", places[1].x, range},
    {"place1_y", places[1].y, range},
    {"place1_z", places[1].z, range},
    {"place2_x", places[2].x, range},
    {"place2_y", places[2].y, range},
    {"place2_z", places[2].z, range},
    {"place3_x", places[3].x, range},
    {"place3_y", places[3].y, range},
    {"place3_z", places[3].z, range},
    {"place4_x", places[4].x, range},
    {"place4_y", places[4].y, range},
    {"place4_z", places[4].z, range},
    {"place5_x", places[5].x, range},
    {"place5_y", places[5].y, range},
    {"place5_z", places[5].z, range},
    {"place6_x", places[6].x, range},
    {"place6_y", places[6].y, range},
    {"place6_z", places[6].z, range},
    {"place7_x", places[7].x, range},
    {"place7_y", places[7].y, range},
    {"place7_z", places[7].z, range},
    {"place8_x", places[8].x, range},
    {"place8_y", places[8].y, range},
    {"place8_z", places[8].z, range},
    {"place9_x", places[9].x, range},
    {"place9_y", places[9].y, range},
    {"place9_z", places[9].z, range},
    {"saved_position_x", places[10].x, range},
    {"saved_position_y", places[10].y, range},
    {"saved_position_z", places[10].z, range},
    {"place_name0", list.name(0)},
    {"place_name1", list.name(1)},
    {"place_name2", list.name(2)},
    {"place_name3", list.name(3)},
    {"place_name4", list.name(4)},
    {"place_name5", list.name(5)},
    {"place_name6", list.name(6)},
    {"place_name7", list.name(7)},
    {"place_name8", list.name(8)},
    {"place_name9", list.name(9)},
    {"saved_position_name", list.name(10)},
};
static_assert(count(settings) == count(places) * 4, "three numbers and a name for each place");

} // namespace

const Feature placesFeature = {.settings = settings};

const Page placesPage = {
    .title = "My places",
    .items = list.rows(),
    .opened = [](const Page & /*page*/) { list.open(); },
    .hasFixedRows = true,
};
