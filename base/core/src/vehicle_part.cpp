#include "ol/vehicle_part.hpp"

#include "core/asset_table.hpp"
#include "core/item_text.hpp"
#include "core/objects.hpp"
#include "core/part_names.hpp"
#include "ol/game_text.hpp"
#include "ol/memory.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

struct PartData {
    uint8_t unknown1[0xc];
    PartSlot slot;
    uint32_t item;
    uint8_t unknown2[0x2c];
    uint64_t kinds;
};

static_assert(offsetof(PartData, kinds) == 0x40, "the data of parts must match the game");

/* A ready-made look of a vehicle. The model comes after what all assets have. */
constexpr uintptr_t variantModel = 0x28;
constexpr uintptr_t variantParts = 0x20; /* in its data: how many, then where their ids are */

bool contains(List<const VehiclePart> parts, uint32_t id) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const VehiclePart &part : parts) {
        if (part.id == id) {
            return true;
        }
    }
    return false;
}

/* Collects parts in the room that a caller gave. */
class PartWriter {
  public:
    explicit PartWriter(List<VehiclePart> room) : room_(room) {}

    [[nodiscard]] bool isFull() const { return used_ == room_.size(); }
    [[nodiscard]] List<VehiclePart> written() const { return {room_.begin(), used_}; }

    [[nodiscard]] bool has(uint32_t id) const { return contains(written(), id); }

    void add(const VehiclePart &part) {
        if (part && !isFull()) {
            room_[used_++] = part;
        }
    }

  private:
    List<VehiclePart> room_;
    int32_t used_ = 0;
};

VehiclePart read(uintptr_t address) {
    const auto asset = memory::read<Asset>(address);
    if (asset.isLoaded != 1 || asset.data == 0) {
        return {};
    }
    const auto data = memory::read<PartData>(asset.data);
    return {.id = asset.id, .slot = data.slot, .item = data.item, .kinds = data.kinds};
}

/* The assets of the parts that a vehicle wears. */
GameList<uintptr_t> wornBy(const Vehicle &vehicle) {
    auto *const lookOf = addresses::vehicleLook.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = vehicle.object();
    const uintptr_t look = lookOf && object ? lookOf(numberOf(object)) : 0;
    const uintptr_t list = look ? look + values::lookParts.get() : 0;
    return {list, list + sizeof(uint32_t)};
}

void addWornBy(const Vehicle &vehicle, PartWriter &parts) {
    const GameList<uintptr_t> worn = wornBy(vehicle);
    for (uint32_t i = 0; i < worn.size(); i++) {
        parts.add(read(worn.at(i)));
    }
}

/* Adds the parts of a ready-made look that are not there yet. */
void addPartsOf(uintptr_t variant, PartWriter &parts) {
    const AssetTable all(addresses::vehicleParts);
    const uintptr_t data = memory::readPointer(variant + offsetof(Asset, data));
    const uintptr_t list = data ? data + variantParts : 0;
    const GameList<uint32_t> ids(list, list + 8);
    for (uint32_t i = 0; i < ids.size(); i++) {
        const uint32_t id = ids.at(i);
        const uintptr_t asset = parts.has(id) ? 0 : all.find(id);
        parts.add(asset ? read(asset) : VehiclePart{});
    }
}

} // namespace

VehiclePart partOf(uint32_t id) {
    const uintptr_t asset = id != 0 ? AssetTable(addresses::vehicleParts).find(id) : 0;
    return asset ? read(asset) : VehiclePart{};
}

List<VehiclePart> partsIn(PartSlot slot, List<VehiclePart> room) {
    return partsIn(List<const PartSlot>(&slot, 1), room);
}

List<VehiclePart> partsIn(List<const PartSlot> slots, List<VehiclePart> room) {
    const AssetTable table(addresses::vehicleParts);
    PartWriter parts(room);
    for (uint32_t i = 0; i < table.size() && !parts.isFull(); i++) {
        const VehiclePart part = read(table.at(i));
        for (const PartSlot slot : slots) {
            if (part.slot == slot) {
                parts.add(part);
            }
        }
    }
    return parts.written();
}

const char *nameOf(const VehiclePart &part) {
    const uint32_t key = part.item != 0 ? itemTextKey(part.item, ItemText::Name) : 0;
    const char *name = gameText(key);
    return name ? name : englishPartName(key);
}

VehiclePart Vehicle::partIn(PartSlot slot) const {
    const GameList<uintptr_t> worn = wornBy(*this);
    for (uint32_t i = 0; i < worn.size(); i++) {
        if (const VehiclePart part = read(worn.at(i)); part.slot == slot) {
            return part;
        }
    }
    return {};
}

List<VehiclePart> Vehicle::parts(List<VehiclePart> room) const {
    PartWriter parts(room);
    addWornBy(*this, parts);
    return parts.written();
}

List<VehiclePart> Vehicle::fittingParts(List<VehiclePart> room) const {
    PartWriter parts(room);
    addWornBy(*this, parts);

    /* The game does not say which parts fit a model, but it has many ready-made looks for each. */
    const AssetTable variants(addresses::vehicleVariants);
    const uint64_t ownModel = model();
    for (uint32_t i = 0; ownModel != 0 && i < variants.size(); i++) {
        const uintptr_t variant = variants.at(i);
        if (memory::read<uint64_t>(variant + variantModel) == ownModel) {
            addPartsOf(variant, parts);
        }
    }
    return parts.written();
}

List<VehiclePart> partsOf(const VehicleVariant &look, List<VehiclePart> room) {
    PartWriter parts(room);
    if (look.detail == VehicleVariant::whole) {
        if (const uintptr_t variant = AssetTable(addresses::vehicleVariants).find(look.variant)) {
            addPartsOf(variant, parts);
        }
    }
    return parts.written();
}

void Vehicle::fit(const VehiclePart &part) const {
    if (!part || partIn(part.slot) == part) {
        return;
    }
    takeOff(part.slot);
    natives::vehiclePartAdd.call(handle(), part.id);
}

void Vehicle::takeOff(PartSlot slot) const {
    if (const VehiclePart old = partIn(slot)) {
        natives::vehiclePartRemove.call(handle(), old.id);
    }
}

void Vehicle::wear(List<const VehiclePart> parts) const {
    VehiclePart room[mostWornParts];
    const List<VehiclePart> old = this->parts(room);
    for (const VehiclePart &part : old) {
        if (!contains(parts, part.id)) {
            natives::vehiclePartRemove.call(handle(), part.id);
        }
    }
    for (const VehiclePart &part : parts) {
        if (!contains(old, part.id)) {
            natives::vehiclePartAdd.call(handle(), part.id);
        }
    }
}

} // namespace ol
