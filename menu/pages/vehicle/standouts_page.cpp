#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"
#include "vehicle/looks.hpp"

/* Standout vehicles: the ready-made looks that the game has a name for, which are the one-of-a-kind vehicles of its
 * Progress menu. The names come from the game, in the player's language. */

using namespace ol;

namespace {

constexpr int32_t mostStandouts = 120; /* of one kind of vehicle */

/* The key of the text with the name of a look. The game calls it like the look, with "_name" behind. A look is known
 * by the key of its own name, so this takes that key back to where its last letter left it, and goes on from there. */
constexpr uint32_t nameKeyOf(uint32_t look) {
    uint32_t hash = look * 0x3fff8001U; /* undoes hash + (hash << 15) */
    const uint32_t mixed = hash;
    for (int32_t i = 0; i < 3; i++) {
        hash = mixed ^ (hash >> 11U);
    }
    hash *= 0x38e38e39U; /* undoes hash + (hash << 3) */
    constexpr char ending[] = "_name";
    for (int32_t i = 0; ending[i] != '\0'; i++) {
        hash += static_cast<uint32_t>(ending[i]);
        hash += hash << 10U;
        hash ^= hash >> 6U;
    }
    hash += hash << 3U;
    hash ^= hash >> 11U;
    return hash + (hash << 15U);
}

constexpr uint32_t oneOfTheNames = textKeyOf("yougaxl_unique_millport_strippedcar_preset1_name");

static_assert(nameKeyOf(textKeyOf("yougaxl_unique_millport_strippedcar_preset1")) == oneOfTheNames);

/* One file of the game has the names of all looks. It is empty while the game has not loaded them. */
TextFile namesOfLooks() {
    return TextFile::with(oneOfTheNames);
}

Item groupItems[vehicleKinds];
Page groupPages[vehicleKinds];
const CatalogGroup *shownGroups[vehicleKinds]; /* of each page */
Item standoutItems[mostStandouts];
char labels[mostStandouts][64]; /* the game can unload its texts */

constexpr Item noNames[] = {
    Info("The game has not loaded their names", nullptr),
};

void spawn(const Item &item) {
    const auto &look = item.context<VehicleLook>();
    getVehicle(static_cast<VehicleModel>(modelOf(look)), look.variant);
}

Texture pictureOfVehicle(const Item &item) {
    const VehicleInfo *const vehicle = infoOf(static_cast<VehicleModel>(modelOf(item.context<VehicleLook>())));
    return vehicle ? vehicle->picture : Texture{};
}

/* Calls `visit` with the row, the look and the name of each standout in a group, and returns how many there are. */
template <typename Visit> int32_t eachStandout(const CatalogGroup &group, const TextFile &texts, const Visit &visit) {
    int32_t count = 0;
    for (const CatalogEntry &vehicle : group.entries) {
        for (const VehicleLook &look : looksOf(vehicle.id)) {
            const bool isWhole = look.variant.detail == VehicleVariant::whole;
            const char *const name = isWhole ? texts.text(nameKeyOf(look.variant.variant)) : nullptr;
            if (name && count < mostStandouts) {
                visit(count++, look, name);
            }
        }
    }
    return count;
}

void openGroup(const Page &page) {
    eachStandout(
        *shownGroups[&page - groupPages], namesOfLooks(), [](int32_t row, const VehicleLook &look, const char *name) {
            TextWriter(labels[row]).append(name);
            standoutItems[row] = Action(Name{labels[row]}, spawn).id(look.name).with(&look).needs(needs<vehicleNeeds>);
        });
}

/* Only the kinds of vehicles that have some. */
void openGroups(const Page & /*page*/) {
    const TextFile texts = namesOfLooks();
    int32_t shown = 0;
    for (const CatalogGroup &group : vehicleGroups()) {
        const int32_t count = texts ? eachStandout(group, texts, [](int32_t, const VehicleLook &, const char *) {}) : 0;
        if (count == 0 || shown == vehicleKinds) {
            continue;
        }
        shownGroups[shown] = &group;
        groupPages[shown] = {
            .title = group.name,
            .items = {standoutItems, count},
            .opened = openGroup,
            .picture = pictureOfVehicle,
            .keepsRows = true,
        };
        groupItems[shown] = Submenu(group.name, groupPages[shown]).icon(group.icon);
        shown++;
    }
    standoutsPage.items = shown > 0 ? List<const Item>(groupItems, shown) : List<const Item>(noNames);
}

} // namespace

Page standoutsPage = {.title = "Standout vehicles", .opened = openGroups, .keepsRows = true};
