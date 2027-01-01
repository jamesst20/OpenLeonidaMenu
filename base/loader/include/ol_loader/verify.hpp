#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

/* Checks and encodings that need neither the game nor the console, so the tests can run them. */

namespace ol::loader {

/* "jmp [rip + distance]": how the game calls a function of a system library, through a slot. */
using ImportStub = std::array<uint8_t, 6>;

/* "jmp" with a distance of 32 bits. */
using JumpCode = std::array<uint8_t, 5>;

/* Whether the code at `address` jumps to what is in `slot`. */
bool isImportStub(const ImportStub &code, uint64_t address, uint64_t slot);

/* Whether a slot has its function. Until the game's libraries are loaded, it leads back into the stub at `address`.
 * Another tool may have put a function of its own there, also inside the game. */
bool isImportLoaded(uint64_t slotValue, uint64_t base, uint64_t address);

/* The last place in the code with this many zeros, on 16 bytes, or nothing. Other tools fill it from the start. */
std::optional<size_t> findUnusedRoom(std::span<const uint8_t> code, size_t size);

/* Whether the eight bytes of a native's uid are somewhere in its code. */
bool containsUid(std::span<const uint8_t> code, uint64_t uid);

/* Whether a jump at `from` can reach `to`. */
bool isReachable(uint64_t from, uint64_t to);

JumpCode encodeJump(uint64_t from, uint64_t to);

/* Whether an address is within the game's own image. */
bool isInImage(uint64_t base, uint64_t address);

/* Memory from `start` up to, but not including, `end`. */
struct MemoryRange {
    uint64_t start = 0;
    uint64_t end = 0;
    int protection = 0; /* as for mprotect */
};

/* Whether an address is in any of them. */
bool isInside(std::span<const MemoryRange> ranges, uint64_t address);

/* Whether any of them has a part of these bytes. */
bool isAnyUsed(std::span<const MemoryRange> ranges, uint64_t start, size_t size);

/* A place for `size` bytes that calls in the game can reach, outside its image, not right behind it, and where nothing
 * is yet. The game is at another address each time, so no fixed place is always free. */
std::optional<uint64_t> findFreeRegion(uint64_t base, size_t size, const std::function<bool(uint64_t)> &isUsed);

/* Free in most games, for when the console does not tell what memory the game has. */
inline constexpr uint64_t usualRegion = 0x10000000;

/* The place for the menu next to a game with this memory. Without the game itself in the list, the list says nothing
 * about what is free. */
std::optional<uint64_t> chooseRegion(uint64_t base, size_t size, std::span<const MemoryRange> used);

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
