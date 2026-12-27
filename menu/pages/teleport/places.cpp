#include "common/slot_names.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

/* Positions are kept in tenths of a metre. All zero is an empty place. */
struct SavedPlace {
    static constexpr float unit = 0.1F;

    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;

    static SavedPlace of(const Vec3 &position) {
        return {
            .x = static_cast<int32_t>(position.x / unit),
            .y = static_cast<int32_t>(position.y / unit),
            .z = static_cast<int32_t>(position.z / unit),
        };
    }

    [[nodiscard]] bool isEmpty() const { return x == 0 && y == 0 && z == 0; }

    [[nodiscard]] Vec3 position() const {
        return Vec3{.x = static_cast<float>(x), .y = static_cast<float>(y), .z = static_cast<float>(z)} * unit;
    }
};

SavedPlace places[10];
SlotName names[count(places)];
char labels[count(places)][64];
Item items[count(places) + 2];
bool replace;
bool rename;

void writeLabel(int32_t index) {
    const SavedPlace &place = places[index];
    TextWriter label(labels[index]);
    label.append(index + 1, ": ");
    if (place.isEmpty()) {
        label.append("empty, X saves here");
    } else if (names[index][0] != '\0') {
        label.append(names[index]);
    } else {
        label.append(place.x / 10, ", ", place.y / 10);
    }
}

void writeLabels() {
    for (int32_t i = 0; i < count(places); i++) {
        writeLabel(i);
    }
}

void choose(const Item &item) {
    const auto index = static_cast<int32_t>(&item.context<SavedPlace>() - places);
    SavedPlace &place = places[index];
    if (rename && !place.isEmpty()) {
        rename = false;
        typeSlotName(names[index], writeLabels);
        return;
    }
    if (!place.isEmpty() && !replace) {
        Player::teleport(place.position());
        return;
    }
    place = SavedPlace::of(Player::current().position());
    replace = false;
    writeLabel(index);
    showHelp("Position saved.");
}

void open(const Page & /*page*/) {
    writeLabels();
    for (int32_t i = 0; i < count(places); i++) {
        items[i] = Action(labels[i], choose).with(&places[i]).needs(needs<Player::teleportNeeds>);
    }
    items[count(places)] =
        Toggle("Save over the next one I choose", replace).about("The next place you choose gets your position now");
    items[count(places) + 1] = Toggle("Name the next one I choose", rename)
                                   .needs(needs<typingNeeds>)
                                   .about("The next place you choose asks for a name, instead of taking you there");
}

constexpr IntRange range = {.min = -200000, .max = 200000, .step = 1, .initial = 0};

constexpr Setting settings[] = {
    {"place0_x", places[0].x, range}, {"place0_y", places[0].y, range}, {"place0_z", places[0].z, range},
    {"place1_x", places[1].x, range}, {"place1_y", places[1].y, range}, {"place1_z", places[1].z, range},
    {"place2_x", places[2].x, range}, {"place2_y", places[2].y, range}, {"place2_z", places[2].z, range},
    {"place3_x", places[3].x, range}, {"place3_y", places[3].y, range}, {"place3_z", places[3].z, range},
    {"place4_x", places[4].x, range}, {"place4_y", places[4].y, range}, {"place4_z", places[4].z, range},
    {"place5_x", places[5].x, range}, {"place5_y", places[5].y, range}, {"place5_z", places[5].z, range},
    {"place6_x", places[6].x, range}, {"place6_y", places[6].y, range}, {"place6_z", places[6].z, range},
    {"place7_x", places[7].x, range}, {"place7_y", places[7].y, range}, {"place7_z", places[7].z, range},
    {"place8_x", places[8].x, range}, {"place8_y", places[8].y, range}, {"place8_z", places[8].z, range},
    {"place9_x", places[9].x, range}, {"place9_y", places[9].y, range}, {"place9_z", places[9].z, range},
    {"place_name0", names[0]},        {"place_name1", names[1]},        {"place_name2", names[2]},
    {"place_name3", names[3]},        {"place_name4", names[4]},        {"place_name5", names[5]},
    {"place_name6", names[6]},        {"place_name7", names[7]},        {"place_name8", names[8]},
    {"place_name9", names[9]},
};

} // namespace

const Feature placesFeature = {.settings = settings};

const Page placesPage = {.title = "Saved locations", .items = items, .opened = open};
