#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

/* Checks and encodings that need neither the game nor the console, so the tests can run them. */

namespace ol::loader {

/* "jmp [rip + distance]": how the game calls a function of a system library, through a slot. */
using ImportStub = std::array<uint8_t, 6>;

/* "call" or "jmp" with a distance of 32 bits. */
using CallCode = std::array<uint8_t, 5>;

/* Whether the code at `address` jumps to what is in `slot`. */
bool isImportStub(const ImportStub &code, uint64_t address, uint64_t slot);

/* Whether a slot has its function. Until the game's libraries are loaded, it leads back into the stub at `address`.
 * Another tool may have put a function of its own there, also inside the game. */
bool isImportLoaded(uint64_t slotValue, uint64_t base, uint64_t address);

/* The last place in the code with this many zeros, on 16 bytes, or nothing. Other tools fill it from the start. */
std::optional<size_t> findUnusedRoom(std::span<const uint8_t> code, size_t size);

/* Whether the eight bytes of a native's uid are somewhere in its code. */
bool containsUid(std::span<const uint8_t> code, uint64_t uid);

/* A native that was recognized by its code. */
struct FoundNative {
    uint64_t uid = 0;
    size_t start = 0; /* of its handler, in the code that was searched */
};

/* Every native in a piece of the game's code. A handler starts on 16 bytes and soon tests the sign of its argument
 * count; when that is negative, it goes to code that writes the uid. */
std::vector<FoundNative> findNatives(std::span<const uint8_t> code);

/* Whether a call or jump at `from` can reach `to`. */
bool isReachable(uint64_t from, uint64_t to);

CallCode encodeCall(uint64_t from, uint64_t to);
CallCode encodeJump(uint64_t from, uint64_t to);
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
