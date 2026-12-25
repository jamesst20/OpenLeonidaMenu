#include "ol_loader/page_tables.hpp"

#include <algorithm>

namespace ol::loader {

namespace {

/* The bits of an entry. */
constexpr uint64_t isThere = 1;
constexpr uint64_t isWritable = 1U << 1U;
constexpr uint64_t isForPrograms = 1U << 2U;
constexpr uint64_t isLargePage = 1U << 7U;
constexpr uint64_t isOnlyRun = uint64_t{1} << 58U; /* the console's own: it can be run, but not read */
constexpr uint64_t isNeverRun = uint64_t{1} << 63U;
constexpr uint64_t addressBits = 0xffffffffff000;

constexpr int firstShift = 39; /* the part of an address that chooses the entry in the first table */
constexpr int lastShift = 12;
constexpr int shiftStep = 9;

/* What the tables say about an address, from the first table to the last. */
struct Way {
    std::array<uint64_t, 4> entries = {};
    size_t count = 0;
    uint64_t physical = 0;
    uint64_t left = 0; /* bytes until the end of the page */

    [[nodiscard]] std::span<const uint64_t> all() const { return std::span(entries).first(count); }
    [[nodiscard]] uint64_t last() const { return entries[count - 1]; }
    [[nodiscard]] bool haveAll(uint64_t bits) const {
        return std::ranges::all_of(all(), [bits](uint64_t entry) { return (entry & bits) == bits; });
    }
    [[nodiscard]] bool hasAny(uint64_t bits) const {
        return std::ranges::any_of(all(), [bits](uint64_t entry) { return (entry & bits) != 0; });
    }
};

/* Follows the tables. `readEntry` returns whether it worked. */
template <typename ReadEntry> bool follow(uint64_t table, uint64_t address, Way &way, ReadEntry readEntry) {
    constexpr uint64_t entriesInTable = 512;
    uint64_t entry = table;
    way = {};
    for (int shift = firstShift; shift >= lastShift; shift -= shiftStep) {
        const uint64_t index = (address >> shift) % entriesInTable;
        if (!readEntry((entry & addressBits) + (index * sizeof entry), entry)) {
            return false;
        }
        way.entries[way.count++] = entry;
        if ((entry & isThere) == 0) {
            return false;
        }
        const bool isPage = shift == lastShift || (shift < firstShift && (entry & isLargePage) != 0);
        if (isPage) {
            const uint64_t inPage = (uint64_t{1} << shift) - 1;
            way.physical = (entry & addressBits & ~inPage) | (address & inPage);
            way.left = inPage + 1 - (address & inPage);
            return true;
        }
    }
    return false;
}

/* Follows the tables of the kernel and of a process. */
class Tables {
  public:
    Tables(KernelMemory &memory, const AddressSpace &space) : memory_(memory), space_(space) {}

    /* The kernel's own way to some physical memory, when that is there and can be read. */
    bool kernelWay(uint64_t physical, size_t size, Way &way) const {
        const bool isFound =
            follow(space_.kernelTable, space_.direct + physical, way, [this](uint64_t place, uint64_t &entry) {
                return memory_.read(space_.direct + place, bytesOf(entry));
            });
        return isFound && way.physical == physical && way.left >= size && !way.hasAny(isOnlyRun);
    }

    bool processWay(uint64_t address, Way &way) const {
        return follow(space_.processTable, address, way, [this](uint64_t place, uint64_t &entry) {
            Way kernel;
            return kernelWay(place, sizeof entry, kernel) && memory_.read(space_.direct + place, bytesOf(entry));
        });
    }

  private:
    static std::span<uint8_t> bytesOf(uint64_t &entry) { return {reinterpret_cast<uint8_t *>(&entry), sizeof entry}; }

    KernelMemory &memory_;
    AddressSpace space_;
};

} // namespace

WriteResult writeData(KernelMemory &memory, const AddressSpace &space, uint64_t address, std::span<const uint8_t> now,
                      std::span<const uint8_t> bytes) {
    static std::array<uint8_t, mostWritten> room;
    const Tables tables(memory, space);
    Way way;
    if (!tables.processWay(address, way)) {
        return WriteResult::NotMapped;
    }
    if (!way.haveAll(isThere | isWritable | isForPrograms) || (way.last() & isNeverRun) == 0 || way.hasAny(isOnlyRun)) {
        return WriteResult::NotData;
    }
    if (bytes.empty() || bytes.size() != now.size() || bytes.size() > room.size() || bytes.size() > way.left) {
        return WriteResult::TooLong;
    }
    Way kernel;
    if (!tables.kernelWay(way.physical, bytes.size(), kernel) || !kernel.haveAll(isWritable)) {
        return WriteResult::KernelRefuses;
    }
    const uint64_t place = space.direct + way.physical;
    const std::span<uint8_t> found = std::span(room).first(bytes.size());
    if (!memory.read(place, found) || !std::ranges::equal(found, now)) {
        return WriteResult::Different;
    }
    const bool isWritten = memory.write(place, bytes) && memory.read(place, found) && std::ranges::equal(found, bytes);
    return isWritten ? WriteResult::Done : WriteResult::Failed;
}

} // namespace ol::loader
