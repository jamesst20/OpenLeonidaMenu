#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

/* Checks and encodings that need neither the game nor the console, so the tests can run them. */

namespace ol::loader {

/* "jmp [rip + distance]": how the game calls a function of a system library, through a slot. */
using ImportStub = std::array<uint8_t, 6>;

/* "call" with a distance of 32 bits. */
using CallCode = std::array<uint8_t, 5>;

/* Whether the code at `address` jumps to what is in `slot`. */
bool isImportStub(const ImportStub &code, uint64_t address, uint64_t slot);

/* Whether the eight bytes of a native's uid are somewhere in its code. */
bool containsUid(std::span<const uint8_t> code, uint64_t uid);

/* Whether a call at `from` can reach `to`. */
bool isReachable(uint64_t from, uint64_t to);

CallCode encodeCall(uint64_t from, uint64_t to);
bool isCall(const CallCode &code, uint64_t from, uint64_t to);

/* Whether an address is within the game's own image. */
bool isInImage(uint64_t base, uint64_t address);

/* What was read from the shared block for one save, in this order. */
struct SettingsCopy {
    uint32_t sequence = 0;
    std::string_view text;
    uint32_t sequenceAfter = 0;
    uint32_t magic = 0;

    /* The memory of a game that is closing can still be read but is all zeros, which must not
     * replace the user's settings. */
    [[nodiscard]] bool isWhole() const;
};

} // namespace ol::loader
