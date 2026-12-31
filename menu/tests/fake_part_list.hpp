#pragma once

#include <cstddef>
#include <cstdint>

/* The game has room for two. */
struct PartListData {
    static constexpr int32_t most = 100;

    struct Entry {
        uint32_t part;
        uint32_t unknown;
    };

    uint64_t outfit;
    uint32_t variant;
    uint8_t unknown1[0x40];
    uint32_t count;
    Entry *entries;
    uint8_t unknown2[0x28];
};
