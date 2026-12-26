#include "common/parts.hpp"
#include "common/parts_abi.hpp"

using namespace ol;

namespace {

/* The game's table of all parts: a list of them, and buckets that lead from an id to a place in the list. */
constexpr uintptr_t tableParts = 0x10;
constexpr uintptr_t tableBucketCount = 0x18;
constexpr uintptr_t tableBuckets = 0x20;

constexpr uintptr_t partSize = 0x58;
constexpr uintptr_t partParent = 0x4; /* has the properties this one does not */
constexpr uintptr_t partGroup = 0x18;
constexpr uintptr_t partProperties = 0x30;
constexpr uintptr_t partPropertyCount = 0x38;

constexpr uintptr_t listSize = 0x80;
constexpr uintptr_t listVariant = 0x8;
constexpr uintptr_t listCount = 0x4c;
constexpr uintptr_t listParts = 0x50;

struct Bucket {
    static constexpr int32_t slotCount = 16;
    static constexpr uint8_t empty = 0x80;

    struct Slot {
        uint32_t id;
        uint32_t place;
        uint32_t next;
    };

    uint8_t states[slotCount];
    Slot slots[slotCount];
};

struct Property {
    uint32_t name;
    uint32_t unused[2];
    uint32_t count;
    uintptr_t values;
};

uintptr_t findPart(uint32_t part) {
    auto *const find = menu::addresses::partFind.function<uintptr_t(uintptr_t table, uint32_t part)>();
    return find && part != 0 ? find(menu::addresses::parts.get(), part) : 0;
}

/* Puts the parts of the groups in the order of the game's list. */
class GroupReader {
  public:
    static constexpr int32_t mostGroups = 64;

    GroupReader(List<const uint32_t> ids, PartGroup *groups) : ids_(ids), groups_(groups) {
        for (int32_t i = 0; i < ids.size(); i++) {
            groups[i].clear();
            places_[i].clear();
        }
    }

    void add(const Bucket::Slot &slot, uint32_t group) {
        for (int32_t i = 0; i < ids_.size(); i++) {
            if (ids_[i] == group) {
                sortIn(i, slot);
                return;
            }
        }
    }

  private:
    void sortIn(int32_t group, const Bucket::Slot &slot) {
        int32_t index = places_[group].size();
        while (index > 0 && places_[group][index - 1] > slot.place) {
            index--;
        }
        places_[group].insert(index, slot.place);
        groups_[group].insert(index, slot.id);
    }

    /* Where each part is in the game's list. */
    static inline PartGroup places_[mostGroups];

    List<const uint32_t> ids_;
    PartGroup *groups_;
};

uint32_t playerCharacter() {
    return menu::natives::playerCharacter.call<uint32_t>(menu::natives::playerNumber.call<int32_t>());
}

} // namespace

void readPartGroups(List<const uint32_t> ids, PartGroup *groups) {
    constexpr uint32_t mostBuckets = 0x10000;
    const uintptr_t table = menu::addresses::parts.get();
    const uintptr_t parts = memory::readPointer(table + tableParts);
    const uintptr_t buckets = memory::readPointer(table + tableBuckets);
    const auto bucketCount = memory::read<uint32_t>(table + tableBucketCount);
    if (ids.size() > GroupReader::mostGroups) {
        return;
    }
    GroupReader reader(ids, groups);
    if (parts == 0 || buckets == 0 || bucketCount > mostBuckets) {
        return;
    }
    for (uint32_t i = 0; i < bucketCount; i++) {
        Bucket bucket;
        if (!memory::readBytes(buckets + (i * sizeof bucket), &bucket, sizeof bucket)) {
            return;
        }
        for (int32_t k = 0; k < Bucket::slotCount; k++) {
            if (bucket.states[k] < Bucket::empty) {
                const Bucket::Slot &slot = bucket.slots[k];
                reader.add(slot, memory::read<uint32_t>(parts + (slot.place * partSize) + partGroup));
            }
        }
    }
}

uint32_t partProperty(uint32_t part, uint32_t name) {
    constexpr int32_t mostParents = 8;
    constexpr uint32_t mostProperties = 64;
    uintptr_t data = findPart(part);
    for (int32_t i = 0; i < mostParents && data != 0; i++) {
        const uintptr_t list = memory::readPointer(data + partProperties);
        const uint32_t count = list ? memory::read<uint16_t>(data + partPropertyCount) : 0;
        for (uint32_t k = 0; k < count && k < mostProperties; k++) {
            const auto property = memory::read<Property>(list + (k * sizeof(Property)));
            if (property.name == name && property.count > 0) {
                return memory::read<uint32_t>(property.values);
            }
        }
        data = findPart(memory::read<uint32_t>(data + partParent));
    }
    return 0;
}

PartList PartList::open() {
    if (!menu::natives::partListOpen.isKnown()) {
        return {};
    }
    return PartList(menu::natives::partListOpen.call<uint32_t>(0, 0));
}

void PartList::close() const {
    menu::natives::partListClose.call(number_);
}

PartList::operator bool() const {
    return (number_ & none) != none;
}

void PartList::copyWorn(const Person &person) const {
    menu::natives::partListCopyWorn.call(person, number_);
}

bool PartList::copyBody(const Person &person) const {
    return menu::natives::partListCopyBody.call<bool>(person, number_);
}

uintptr_t PartList::data() const {
    return menu::addresses::partLists.get() + ((number_ & none) * listSize);
}

PartList::Parts PartList::parts() const {
    Parts parts;
    const uintptr_t list = memory::readPointer(data() + listParts);
    const auto count = memory::read<uint32_t>(data() + listCount);
    for (uint32_t i = 0; list != 0 && i < count && count <= most; i++) {
        parts.add(memory::read<uint32_t>(list + (i * sizeof(uint64_t))));
    }
    return parts;
}

void PartList::add(uint32_t part) const {
    constexpr uint64_t usualLook = 0x44e21c90;
    menu::natives::partListAdd.call(number_, (usualLook << 32U) | part);
}

void PartList::remove(uint32_t part) const {
    menu::natives::partListRemove.call(number_, part);
}

Outfit PartList::startLoading() const {
    constexpr int32_t loadFlags = 6;
    using UnusedOptions = menu::abi::PartListLoadOptions;
    using Load = bool(uint32_t list, int32_t flags, UnusedOptions unused);
    Load *const load = menu::addresses::partListLoad.function<Load>();
    if (!load || !load(number_, loadFlags, {})) {
        return {};
    }
    return {.id = memory::read<uint64_t>(data()), .variant = memory::read<uint32_t>(data() + listVariant)};
}

void PartList::saveAsBody() const {
    constexpr uint32_t bodyOfCharacter = 0x3db5f65a;
    menu::natives::characterSaveParts.call(playerCharacter(), number_, bodyOfCharacter);
}
