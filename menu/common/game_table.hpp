#pragma once

#include "ol/ol.hpp"

/* One of the game's hash tables. The low 7 bits of a key are its tag, and the bits above choose the group it is in. */
template <typename Slot> class GameTable {
  public:
    static constexpr uintptr_t usualFirstField = 0x8;

    /* `firstField` is where its header has the pointer to the groups. */
    explicit GameTable(uintptr_t header, uintptr_t firstField = usualFirstField) {
        const auto groups = ol::memory::read<uint32_t>(header);
        const uintptr_t first = ol::memory::readPointer(header + firstField);
        const bool isValid = groups <= mostGroups && (groups & (groups - 1)) == 0;
        if (isValid && ol::memory::isReadable(first, groups * sizeof(Group))) {
            groups_ = groups;
            first_ = first;
        }
    }

    explicit GameTable(ol::AddressId address) : GameTable(address.get()) {}

    /* An empty slot when it is not there. */
    template <typename Key> [[nodiscard]] Slot find(Key key) const {
        for (uint32_t i = 0; i < groups_; i++) {
            const Group &group = at((static_cast<uint32_t>(key) >> 7U) + i);
            bool isFull = true;
            for (uint32_t slot = 0; slot < slotsPerGroup; slot++) {
                if (group.tags[slot] == (key & 0x7fU) && group.slots[slot].key == key) {
                    return group.slots[slot];
                }
                isFull = isFull && group.tags[slot] != empty;
            }
            if (!isFull) {
                break;
            }
        }
        return {};
    }

    template <typename Visit> void forEach(Visit visit) const {
        for (uint32_t i = 0; i < groups_; i++) {
            const Group &group = at(i);
            for (uint32_t slot = 0; slot < slotsPerGroup; slot++) {
                if (group.tags[slot] < empty) {
                    visit(group.slots[slot]);
                }
            }
        }
    }

  private:
    static constexpr uint32_t slotsPerGroup = 16;
    static constexpr uint32_t mostGroups = 0x1000;
    static constexpr uint8_t empty = 0x80; /* and those above it are not in use either */

    struct Group {
        uint8_t tags[slotsPerGroup];
        Slot slots[slotsPerGroup];
    };

    [[nodiscard]] const Group &at(uint32_t group) const {
        return reinterpret_cast<const Group *>(first_)[group & (groups_ - 1)];
    }

    uint32_t groups_ = 0; /* a power of two */
    uintptr_t first_ = 0;
};
