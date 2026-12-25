#include "check.hpp"

#include "ol_loader/page_tables.hpp"

#include <algorithm>
#include <vector>

using namespace ol::loader;

namespace {

constexpr uint64_t page = 0x1000;
constexpr uint64_t direct = 0xffff800000000000;
constexpr uint64_t data = (uint64_t{1} << 63U) | 7; /* there, writable, for programs, never run */
constexpr uint64_t table = 7;
constexpr uint64_t onlyRun = uint64_t{1} << 58U;
constexpr uint64_t address = 0x200003000;

/* 16 pages of physical memory. The kernel has all of it from `direct` on. */
class Console : public KernelMemory {
  public:
    Console() {
        /* The kernel's tables are pages 1 to 4, and the process's 5 to 8. Its data is page 9. */
        link(1, direct, {2, 3, 4});
        for (uint64_t i = 0; i < pages; i++) {
            entry(4, i) = (i * page) | table;
        }
        link(5, address, {6, 7, 8});
        entry(8, (address / page) % 512) = (9 * page) | data;
        std::ranges::fill(std::span(memory_).subspan(9 * page, page), 0x11);
    }

    static constexpr AddressSpace space = {.direct = direct, .kernelTable = page, .processTable = 5 * page};

    bool read(uint64_t from, std::span<uint8_t> out) override {
        reads++;
        std::copy_n(&memory_.at(from - direct), out.size(), out.begin());
        return true;
    }

    bool write(uint64_t to, std::span<const uint8_t> bytes) override {
        writes++;
        std::ranges::copy(bytes, &memory_.at(to - direct));
        return true;
    }

    uint64_t &entry(uint64_t tablePage, uint64_t index) {
        return reinterpret_cast<uint64_t *>(&memory_.at(tablePage * page))[index];
    }

    uint64_t &dataEntry() { return entry(8, (address / page) % 512); }

    WriteResult put(uint64_t to, uint8_t now, size_t size = 8) {
        const std::vector<uint8_t> before(size, now);
        const std::vector<uint8_t> after(size, 0x22);
        return writeData(*this, space, to, before, after);
    }

    [[nodiscard]] uint8_t at(uint64_t place) const { return memory_.at(place); }

    int reads = 0;
    int writes = 0;

  private:
    static constexpr uint64_t pages = 16;

    void link(uint64_t first, uint64_t to, const std::vector<uint64_t> &next) {
        int shift = 39;
        uint64_t from = first;
        for (const uint64_t tablePage : next) {
            entry(from, (to >> shift) % 512) = (tablePage * page) | table;
            from = tablePage;
            shift -= 9;
        }
    }

    std::vector<uint8_t> memory_ = std::vector<uint8_t>(pages * page);
};

} // namespace

TEST(writesDataThroughItsPhysicalAddress) {
    Console console;
    CHECK_EQUAL(console.put(address + 0x10, 0x11), WriteResult::Done);
    CHECK_EQUAL(console.at((9 * page) + 0x0f), 0x11);
    CHECK_EQUAL(console.at((9 * page) + 0x10), 0x22);
    CHECK_EQUAL(console.at((9 * page) + 0x17), 0x22);
    CHECK_EQUAL(console.at((9 * page) + 0x18), 0x11);
}

TEST(neverWritesCode) {
    for (const uint64_t entry : {table, data | onlyRun, data & ~uint64_t{2}, data & ~uint64_t{4}}) {
        Console console;
        console.dataEntry() = (9 * page) | entry;
        CHECK_EQUAL(console.put(address, 0x11), WriteResult::NotData);
        CHECK_EQUAL(console.writes, 0);
    }
}

TEST(neverTouchesWhatTheKernelCannotRead) {
    Console console;
    console.entry(4, 9) |= onlyRun;
    const int before = console.reads;
    CHECK_EQUAL(console.put(address, 0x11), WriteResult::KernelRefuses);
    CHECK_EQUAL(console.writes, 0);
    CHECK(console.reads > before);

    /* A table of the process that the kernel cannot read. */
    Console other;
    other.entry(4, 8) = 0;
    CHECK_EQUAL(other.put(address, 0x11), WriteResult::NotMapped);
    CHECK_EQUAL(other.writes, 0);
}

TEST(writesOnlyOverWhatIsExpected) {
    Console console;
    CHECK_EQUAL(console.put(address, 0x12), WriteResult::Different);
    CHECK_EQUAL(console.put(address + page - 4, 0x11), WriteResult::TooLong);
    CHECK_EQUAL(console.put(address + page, 0x11), WriteResult::NotMapped);
    CHECK_EQUAL(console.writes, 0);
}

TEST(followsLargePages) {
    Console console;
    console.entry(7, (address >> 21U) % 512) = data | (1U << 7U); /* 2 MB from the start of the memory */
    CHECK_EQUAL(console.put(address - 0x3000 + (9 * page), 0x11), WriteResult::Done);
    CHECK_EQUAL(console.at(9 * page), 0x22);
}
