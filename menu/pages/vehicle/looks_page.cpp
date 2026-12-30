#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"
#include "vehicle/looks.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace {

constexpr int32_t mostVehicles = 80; /* in one group */
constexpr int32_t mostLooks = 160;   /* of one vehicle */

List<const CatalogGroup> groups;
const CatalogGroup *shownGroup;
VehicleModel shownModel;

Item groupItems[vehicleKinds];
Page groupPages[vehicleKinds];
Item vehicleItems[mostVehicles];
Page vehiclePages[mostVehicles];
Item lookItems[mostLooks];

/* The ones there is room for. */
List<const VehicleLook> shownLooks(const CatalogEntry &entry) {
    const List<const VehicleLook> looks = looksOf(entry.id);
    return {looks.begin(), clamp(looks.size(), 0, mostLooks)};
}

int32_t shownVehicles(const CatalogGroup &group) {
    return clamp(group.entries.size(), 0, mostVehicles);
}

void spawn(const Item &item) {
    getVehicle(shownModel, item.context<VehicleLook>().variant);
}

void openVehicle(const Page &page) {
    const CatalogEntry &entry = shownGroup->entries[static_cast<int32_t>(&page - vehiclePages)];
    const List<const VehicleLook> looks = shownLooks(entry);
    shownModel = vehicleOf(entry);
    for (int32_t i = 0; i < looks.size(); i++) {
        lookItems[i] = Action(Name{looks[i].name}, spawn).with(&looks[i]).needs(needs<vehicleNeeds>);
    }
}

void openGroup(const Page &page) {
    shownGroup = &groups[static_cast<int32_t>(&page - groupPages)];
    for (int32_t i = 0; i < shownVehicles(*shownGroup); i++) {
        const CatalogEntry &entry = shownGroup->entries[i];
        vehiclePages[i] = {
            .title = Name{entry.name},
            .items = {lookItems, shownLooks(entry).size()},
            .opened = openVehicle,
        };
        vehicleItems[i] = Submenu(Name{entry.name}, vehiclePages[i]).with(&entry).foundBy(entry.foundBy);
    }
}

void writeFacts(PictureFacts &out, const Item &item) {
    VehicleCard{.model = vehicleOf(item.context<CatalogEntry>())}.write(out);
}

void openGroups(const Page & /*page*/) {
    groups = vehicleGroups();
    for (int32_t i = 0; i < groups.size(); i++) {
        const CatalogGroup &group = groups[i];
        groupPages[i] = {
            .title = group.name,
            .items = {vehicleItems, shownVehicles(group)},
            .opened = openGroup,
            .picture = [](const Item &item) { return item.context<CatalogEntry>().picture; },
            .facts = writeFacts,
            .keepsRows = true, /* so that a search from the page with the groups finds the vehicles */
        };
        groupItems[i] = Submenu(group.name, groupPages[i]).icon(group.icon);
    }
}

} // namespace

const Page looksPage = {.title = "Ready-made versions", .items = groupItems, .opened = openGroups};
