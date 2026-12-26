/* Not in the test builds. */
#ifndef OL_CHECK_ONLY

#include "ol_loader/direct_memory.hpp"

#include <algorithm>
#include <array>
#include <optional>

#include <ps5/kernel.h>

namespace ol::loader {

namespace {

using Page = std::array<uint8_t, Process::pageSize>;

/* Where the kernel sees a byte of the process, if the bytes up to the end of its small page are there. */
std::optional<uint64_t> placeOf(const Process &process, uint64_t address) {
    unsigned long physical = 0;
    unsigned long length = 0;
    const uint64_t rest = Process::pageSize - (address % Process::pageSize);
    if (kernel_proc_getpaddr(process.id(), address, &physical, &length) != 0 || length < rest ||
        physical % Process::pageSize != address % Process::pageSize) {
        return std::nullopt;
    }
    return KERNEL_ADDRESS_DMAP_BASE + physical;
}

/* A part of one page. The game may change it between the two looks, so there is more than one try. */
bool looksSame(const Process &process, uint64_t address, uint64_t place, size_t size) {
    constexpr int32_t mostTries = 4;
    Page direct;
    Page shown;
    for (int32_t i = 0; i < mostTries; i++) {
        if (kernel_copyout(place, direct.data(), size) != 0 || !process.readBytes(address, {shown.data(), size})) {
            return false;
        }
        if (std::equal(direct.begin(), direct.begin() + static_cast<ptrdiff_t>(size), shown.begin())) {
            return true;
        }
    }
    return false;
}

bool writePart(const Process &process, uint64_t address, std::span<const uint8_t> part) {
    const std::optional<uint64_t> place = placeOf(process, address);
    Page readBack;
    return place && looksSame(process, address, *place, part.size()) &&
           kernel_copyin(part.data(), *place, part.size()) == 0 &&
           process.readBytes(address, {readBack.data(), part.size()}) &&
           std::equal(part.begin(), part.end(), readBack.begin());
}

} // namespace

bool isPlaceRight(const Process &process, uint64_t address) {
    const uint64_t start = address - (address % Process::pageSize);
    const std::optional<uint64_t> place = placeOf(process, start);
    Page page;
    return place && looksSame(process, start, *place, page.size()) && process.readBytes(start, page) &&
           std::ranges::any_of(page, [](uint8_t byte) { return byte != 0; });
}

bool writeDirectly(const Process &process, uint64_t address, std::span<const uint8_t> bytes) {
    while (!bytes.empty()) {
        const size_t size = std::min<size_t>(bytes.size(), Process::pageSize - (address % Process::pageSize));
        if (!writePart(process, address, bytes.first(size))) {
            return false;
        }
        address += size;
        bytes = bytes.subspan(size);
    }
    return true;
}

bool replaceDirectly(const Process &process, uint64_t address, uint64_t before, uint64_t after) {
    return address % sizeof after == 0 && process.read<uint64_t>(address) == before &&
           writeDirectly(process, address, bytesOf(after));
}

} // namespace ol::loader

#endif
