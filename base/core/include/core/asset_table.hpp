#pragma once

#include "ol/memory.hpp"
#include "ol/native.hpp"

/* The tables that the game loads from its files, such as those of vehicle parts and of weapon variants. */

namespace ol {

/* What all assets start with. */
struct Asset {
    uint8_t unknown1[0x10];
    uintptr_t data;
    uint8_t unknown2;
    uint8_t isLoaded;
    uint8_t unknown3[2];
    uint32_t id;
};

static_assert(offsetof(Asset, isLoaded) == 0x19 && offsetof(Asset, id) == 0x1c, "assets must match the game");

/* A table of the game with all assets of one kind, sorted by id. */
class AssetTable {
  public:
    explicit AssetTable(AddressId address)
        : memory_(memory::read<uintptr_t>(addresses::assetMemory.get())), table_(memory::readPointer(address.get())),
          places_(memory::readPointer(table_ + 0x18)),
          size_(memory_ && places_ ? memory::read<uint32_t>(table_ + 0x14) : 0) {}

    [[nodiscard]] uint32_t size() const { return size_; }

    [[nodiscard]] uintptr_t at(uint32_t index) const {
        return memory_ + memory::read<uint32_t>(places_ + (index * sizeof(uint32_t)));
    }

    /* Or 0. */
    [[nodiscard]] uintptr_t find(uint32_t id) const {
        uint32_t first = 0;
        uint32_t end = size_;
        while (first < end) {
            const uint32_t middle = first + ((end - first) / 2);
            const uintptr_t asset = at(middle);
            const auto found = memory::read<uint32_t>(asset + offsetof(Asset, id));
            if (found == id) {
                return asset;
            }
            if (found < id) {
                first = middle + 1;
            } else {
                end = middle;
            }
        }
        return 0;
    }

  private:
    uintptr_t memory_;
    uintptr_t table_;
    uintptr_t places_;
    uint32_t size_;
};

/* A list that the game keeps as a count and a pointer. */
template <typename T> class GameList {
  public:
    GameList(uintptr_t count, uintptr_t pointer)
        : first_(memory::readPointer(pointer)), size_(first_ ? memory::read<uint32_t>(count) : 0) {
        if (size_ > mostEntries) {
            size_ = 0;
        }
    }

    [[nodiscard]] uint32_t size() const { return size_; }
    [[nodiscard]] T at(uint32_t index) const { return memory::read<T>(first_ + (index * sizeof(T))); }

  private:
    static constexpr uint32_t mostEntries = 4096;

    uintptr_t first_;
    uint32_t size_;
};

} // namespace ol
