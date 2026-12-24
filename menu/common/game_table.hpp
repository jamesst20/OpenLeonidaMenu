#pragma once

#include "ol/ol.hpp"

/* One of the game's hash tables. The low 7 bits of a key are its tag, and the bits above choose the group it is in. */
template <typename Slot> class GameTable {
  public:
    explicit GameTable(ol::AddressId address) {
        const auto header = ol::memory::read<Header>(address.get());
        const bool isValid = header.groups <= mostGroups && (header.groups & (header.groups - 1)) == 0;
        if (isValid && ol::memory::isReadable(header.first, header.groups * sizeof(Group))) {
            groups_ = header.groups;
            first_ = header.first;
        }
    }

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

    struct Header {
        uint32_t groups; /* a power of two */
        uint32_t slots;
        uintptr_t first;
    };

    struct Group {
        uint8_t tags[slotsPerGroup];
        Slot slots[slotsPerGroup];
    };

    [[nodiscard]] const Group &at(uint32_t group) const {
        return reinterpret_cast<const Group *>(first_)[group & (groups_ - 1)];
    }

    uint32_t groups_ = 0;
    uintptr_t first_ = 0;
};
