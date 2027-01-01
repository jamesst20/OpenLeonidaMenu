#include "vehicle/gearbox.hpp"

using namespace ol;

namespace {

/* False for what is not a number. */
bool isBetween(float value, float least, float most) {
    return value >= least && value <= most;
}

/* How the game's list of all gearboxes starts. */
struct GearboxList {
    uintptr_t entries;
    uint32_t entrySize;
    uint32_t room;
    uint32_t used;
};

/* The part of the handling with the gears. The game has the flag for electric cars, golf carts and mobility scooters,
 * and not for the petrol ones with a single gear. */
struct GearHandling {
    uint8_t unknown1[0xb5];
    uint8_t isElectric;
    uint8_t unknown2[2];
    uint32_t ratios[2]; /* a pointer to one for each gear, below 0 for backwards */
};
static_assert(offsetof(GearHandling, isElectric) == 0xb5 && offsetof(GearHandling, ratios) == 0xb8,
              "the handling must match the game");

/* Remembers which one the last vehicle has, as there is room for 300. */
class GearboxFinder {
  public:
    /* Or 0. */
    uintptr_t find(uintptr_t vehicle) {
        constexpr uint32_t framesBetween = 30; /* a new vehicle may not have one yet */
        const GearboxList list = currentList();
        const bool isSame = vehicle == vehicle_;
        if (isSame && place_ < list.room && ownerOf(list, place_) == vehicle) {
            return addressOf(list, place_);
        }
        if (isSame && place_ == none && frameNumber() - frame_ < framesBetween) {
            return 0;
        }
        vehicle_ = vehicle;
        frame_ = frameNumber();
        place_ = search(list, vehicle);
        return place_ != none ? addressOf(list, place_) : 0;
    }

  private:
    static constexpr uint32_t none = UINT32_MAX;

    /* Without room when it does not fit. The game makes another one when a save is loaded. */
    static GearboxList currentList() {
        constexpr uint32_t mostRoom = 2000;
        const uintptr_t address = memory::readPointer(menu::addresses::gearboxList.get());
        const auto list = address != 0 ? memory::read<GearboxList>(address) : GearboxList{};
        const bool fits = list.entrySize == sizeof(GearboxData) && list.room <= mostRoom && list.used <= list.room &&
                          memory::isReadable(list.entries, static_cast<size_t>(list.room) * sizeof(GearboxData));
        return fits ? list : GearboxList{};
    }

    static uintptr_t addressOf(const GearboxList &list, uint32_t place) {
        return list.entries + (static_cast<uintptr_t>(place) * sizeof(GearboxData));
    }

    static uintptr_t ownerOf(const GearboxList &list, uint32_t place) {
        constexpr uintptr_t flags = 0xf;
        return memory::read<uintptr_t>(addressOf(list, place) + offsetof(GearboxData, owner)) & ~flags;
    }

    static uint32_t search(const GearboxList &list, uintptr_t vehicle) {
        for (uint32_t i = 0; i < list.room; i++) {
            if (ownerOf(list, i) == vehicle) {
                return i;
            }
        }
        return none;
    }

    uintptr_t vehicle_ = 0;
    uint32_t place_ = none;
    uint32_t frame_ = 0;
};

GearboxFinder finder;

} // namespace

bool isForRoads(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return !info || (info->kind < VehicleKind::Boat && info->kind != VehicleKind::Bicycle);
}

uintptr_t Gearbox::placeOf(uintptr_t object) {
    return object != 0 && menu::addresses::gearboxList.isKnown() ? finder.find(object) : 0;
}

Gearbox Gearbox::of(const Vehicle &vehicle) {
    constexpr int32_t mostGears = 16;
    if (!areKnown(needs<gearboxNeeds>) || !isForRoads(vehicle)) {
        return {};
    }
    const uintptr_t place = placeOf(vehicle.object());
    const auto data = place != 0 ? memory::read<GearboxData>(place) : GearboxData{};
    if (memory::readPointer(data.handling) != menu::addresses::handlingGears.get()) {
        return {};
    }
    const bool isElectric = memory::read<uint8_t>(data.handling + offsetof(GearHandling, isElectric)) == 1;
    const int32_t fewest = isElectric ? 1 : 2;
    if (data.firstForwards < 0 || data.firstForwards > 2 || data.gears > mostGears ||
        data.gears - data.firstForwards < fewest || data.gear < 0 || data.gear >= data.gears ||
        !isBetween(data.clutch, 0.0F, 1.01F)) {
        return {};
    }
    const Gearbox box = {.place = place, .isElectric = isElectric, .data = data};
    return (box.isBackwards() ? -data.ratio : data.ratio) >= 0.0F ? box : Gearbox{};
}

float Gearbox::between(int32_t gear, int32_t other) const {
    constexpr float least = 0.05F;
    constexpr float most = 50.0F;
    const uintptr_t ratios = memory::readPointer(data.handling + offsetof(GearHandling, ratios));
    if (ratios == 0) {
        return 0.0F;
    }
    const auto ratioIn = [ratios](int32_t which) {
        return memory::read<float>(ratios + (static_cast<uintptr_t>(which) * sizeof(float)));
    };
    const float one = ratioIn(gear);
    const float two = ratioIn(other);
    const float ratio = (one < 0.0F ? -one : one) / two;
    return isBetween(two, least, most) && isBetween(ratio, least, most) ? ratio : 0.0F;
}
