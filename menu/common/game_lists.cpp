#include "common/game_lists.hpp"

using namespace ol;

namespace {

constexpr int32_t mostVehicles = 400;
constexpr int32_t mostWeapons = 200;

constexpr uint32_t vehicleIcons[] = {
    icons::carSport, icons::carSport, icons::carSide,   icons::car, icons::car,        icons::car,
    icons::car,      icons::pickup,   icons::raceFlag,  icons::van, icons::motorcycle, icons::bicycle,
    icons::pickup,   icons::bus,      icons::ambulance, icons::gun, icons::boat,       icons::helicopter,
    icons::plane,    icons::train,    icons::moneyBox,
};
static_assert(count(vehicleIcons) == vehicleKinds, "one icon for each kind");

constexpr uint32_t weaponIcons[] = {
    icons::gun,        icons::gun,     icons::gunSmall, icons::gun,   icons::gun,  icons::gun,     icons::crosshair,
    icons::gunCabinet, icons::gunSwap, icons::bomb,     icons::blade, icons::golf, icons::toolbox,
};
static_assert(count(weaponIcons) == weaponKinds, "one icon for each kind");

/* The groups of a list from the game. Names are copied: the game may move its texts. */
template <typename Info, typename Kind, int32_t kinds, int32_t most> class Groups {
  public:
    List<const CatalogGroup> write(List<const Info> (*listOfKind)(Kind), const uint32_t (&icons)[kinds]) {
        int32_t used = 0;
        for (int32_t i = 0; i < kinds; i++) {
            const auto kind = static_cast<Kind>(i);
            const int32_t first = used;
            for (const Info &info : listOfKind(kind)) {
                if (used < most) {
                    writeEntry(used++, info);
                }
            }
            groups_[i] = {.name = nameOf(kind), .icon = icons[i], .entries = {&entries_[first], used - first}};
        }
        return groups_;
    }

  private:
    static uint64_t idOf(const VehicleInfo &info) { return static_cast<uint64_t>(info.model); }
    static uint64_t idOf(const WeaponInfo &info) { return static_cast<uint64_t>(info.weapon); }

    /* A search also finds a vehicle by who makes it. */
    static const char *foundBy(const VehicleInfo &info) { return info.make; }
    static const char *foundBy(const WeaponInfo & /*info*/) { return nullptr; }

    void writeEntry(int32_t index, const Info &info) {
        TextWriter(names_[index]).append(nameOf(info));
        entries_[index] = {
            .name = names_[index],
            .id = idOf(info),
            .picture = info.picture,
            .rowId = info.englishName,
            .foundBy = foundBy(info),
        };
    }

    CatalogGroup groups_[kinds];
    CatalogEntry entries_[most];
    char names_[most][64] = {};
};

Groups<VehicleInfo, VehicleKind, vehicleKinds, mostVehicles> vehicles;
Groups<WeaponInfo, WeaponKind, weaponKinds, mostWeapons> weapons;

} // namespace

List<const CatalogGroup> vehicleGroups() {
    return vehicles.write(vehiclesOf, vehicleIcons);
}

List<const CatalogGroup> weaponGroups() {
    return weapons.write(weaponsOf, weaponIcons);
}
