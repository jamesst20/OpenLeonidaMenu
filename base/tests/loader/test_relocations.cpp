#include "check.hpp"

#include "ol_loader/relocations.hpp"

#include <array>
#include <cstring>
#include <vector>

/* An image with numbers from 0 on, in which some are addresses. */

using namespace ol::loader;

namespace {

constexpr uint64_t distance = 0x1000;

std::vector<uint64_t> moved(size_t size, const std::vector<uint64_t> &places) {
    std::vector<uint64_t> numbers(size);
    for (size_t i = 0; i < size; i++) {
        numbers[i] = i;
    }
    moveAddresses({reinterpret_cast<uint8_t *>(numbers.data()), size * sizeof(uint64_t)}, places, distance);
    return numbers;
}

std::vector<size_t> movedPlaces(size_t size, const std::vector<uint64_t> &places) {
    std::vector<size_t> found;
    const std::vector<uint64_t> numbers = moved(size, places);
    for (size_t i = 0; i < size; i++) {
        if (numbers[i] == i + distance) {
            found.push_back(i);
        } else {
            CHECK_EQUAL(numbers[i], uint64_t{i});
        }
    }
    return found;
}

} // namespace

TEST(movesSingleAddresses) {
    CHECK(movedPlaces(8, {0x8, 0x20}) == std::vector<size_t>({1, 4}));
    CHECK(movedPlaces(8, {}).empty());
}

TEST(movesAddressesInMaps) {
    /* The first map begins after the single address, and the second one 63 places later. */
    CHECK(movedPlaces(200, {0x10, 0b1011, (uint64_t{1} << 63U) | 0b11}) == std::vector<size_t>({2, 3, 5, 66, 128}));
}

TEST(leavesAddressesOutsideAlone) {
    CHECK(movedPlaces(4, {0x20, 0b11}).empty());
}
