#pragma once

#include <stdint.h>

namespace ol {

namespace detail {

constexpr uint64_t rotateLeft(uint64_t value, uint32_t bits) {
    return (value << bits) | (value >> (64U - bits));
}

constexpr uint64_t mixBits(uint64_t value) {
    value = (value ^ (value >> 33U)) * 0xff51afd7ed558ccd;
    value = (value ^ (value >> 33U)) * 0xc4ceb9fe1a85ec53;
    return value ^ (value >> 33U);
}

constexpr uint64_t lowerCaseAt(const char *text, uint64_t index) {
    const char c = text[index];
    return static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
}

/* Up to eight characters, the first one in the lowest byte. */
constexpr uint64_t wordAt(const char *text, uint64_t from, uint64_t end) {
    uint64_t word = 0;
    for (uint64_t i = from; i < end && i < from + 8; i++) {
        word |= lowerCaseAt(text, i) << (8U * (i - from));
    }
    return word;
}

} // namespace detail

/* The game's hash for the names of textures and models: the lower half of a 128-bit MurmurHash3. */
constexpr uint64_t hashOf(const char *name) {
    constexpr uint64_t factor1 = 0x87c37b91114253d5;
    constexpr uint64_t factor2 = 0x4cf5ad432745937f;
    uint64_t length = 0;
    while (name[length] != '\0') {
        length++;
    }

    uint64_t low = 0;
    uint64_t high = 0;
    for (uint64_t at = 0; at < length; at += 16) {
        low ^= detail::rotateLeft(detail::wordAt(name, at, length) * factor1, 31) * factor2;
        const uint64_t highWord = detail::wordAt(name, at + 8, length) * factor2;
        if (at + 16 > length) {
            high ^= detail::rotateLeft(highWord, 33) * factor1;
            break;
        }
        low = ((detail::rotateLeft(low, 27) + high) * 5) + 0x52dce729;
        high ^= detail::rotateLeft(highWord, 33) * factor1;
        high = ((detail::rotateLeft(high, 31) + low) * 5) + 0x38495ab5;
    }

    low ^= length;
    high ^= length;
    low += high;
    high += low;
    return detail::mixBits(low) + detail::mixBits(high);
}

/* The game's hash for the keys of its texts, which it also uses for the names of weapons. */
constexpr uint32_t textKeyOf(const char *name) {
    uint32_t hash = 0;
    for (uint64_t i = 0; name[i] != '\0'; i++) {
        hash += static_cast<uint32_t>(detail::lowerCaseAt(name, i));
        hash += hash << 10U;
        hash ^= hash >> 6U;
    }
    hash += hash << 3U;
    hash ^= hash >> 11U;
    return hash + (hash << 15U);
}

} // namespace ol
