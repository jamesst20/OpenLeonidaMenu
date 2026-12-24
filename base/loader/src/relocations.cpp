#include "ol_loader/relocations.hpp"

#include <cstring>

namespace ol::loader {

void moveAddresses(std::span<uint8_t> image, std::span<const uint64_t> places, uint64_t distance) {
    constexpr uint64_t size = sizeof(uint64_t);
    constexpr uint64_t placesInMap = 63;
    const auto move = [&](uint64_t place) {
        if (place + size <= image.size()) {
            uint64_t address = 0;
            std::memcpy(&address, &image[place], size);
            address += distance;
            std::memcpy(&image[place], &address, size);
        }
    };

    uint64_t next = 0;
    for (const uint64_t entry : places) {
        const bool isMap = (entry & 1U) != 0;
        if (!isMap) {
            move(entry);
            next = entry + size;
            continue;
        }
        for (uint64_t i = 0; i < placesInMap; i++) {
            if (((entry >> (i + 1)) & 1U) != 0) {
                move(next + (i * size));
            }
        }
        next += placesInMap * size;
    }
}

} // namespace ol::loader
