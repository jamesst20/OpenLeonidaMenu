#include "ol_loader/verify.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>

#include "core/shared.hpp"

namespace ol::loader {

namespace {

constexpr uint8_t callOpcode = 0xe8;

int32_t readDistance(const uint8_t *code) {
    int32_t distance = 0;
    std::memcpy(&distance, code, sizeof distance);
    return distance;
}

/* A distance counts from the end of the instruction. */
int64_t distanceOfCall(uint64_t from, uint64_t to) {
    return static_cast<int64_t>(to - (from + sizeof(CallCode)));
}

CallCode encode(uint8_t opcode, uint64_t from, uint64_t to) {
    const auto distance = static_cast<int32_t>(distanceOfCall(from, to));
    CallCode code = {opcode};
    std::memcpy(&code[1], &distance, sizeof distance);
    return code;
}

} // namespace

bool isImportStub(const ImportStub &code, uint64_t address, uint64_t slot) {
    return code[0] == 0xff && code[1] == 0x25 &&
           address + code.size() + static_cast<uint64_t>(int64_t{readDistance(&code[2])}) == slot;
}

bool isImportLoaded(uint64_t slotValue, uint64_t base, uint64_t address) {
    const uint64_t rest = address + sizeof(ImportStub);
    return slotValue != 0 && slotValue != rest && slotValue != rest - base; /* the last one is not relocated yet */
}

std::optional<size_t> findUnusedRoom(std::span<const uint8_t> code, size_t size) {
    constexpr size_t alignment = 16;
    if (code.size() < size) {
        return std::nullopt;
    }
    const auto isZero = [](uint8_t byte) { return byte == 0; };
    for (size_t place = (code.size() - size) / alignment + 1; place-- > 0;) {
        if (std::ranges::all_of(code.subspan(place * alignment, size), isZero)) {
            return place * alignment;
        }
    }
    return std::nullopt;
}

bool containsUid(std::span<const uint8_t> code, uint64_t uid) {
    const auto wanted = std::bit_cast<std::array<uint8_t, sizeof uid>>(uid);
    return !std::ranges::search(code, wanted).empty();
}

bool isReachable(uint64_t from, uint64_t to) {
    using Limits = std::numeric_limits<int32_t>;
    const int64_t distance = distanceOfCall(from, to);
    return distance >= Limits::min() && distance <= Limits::max();
}

CallCode encodeCall(uint64_t from, uint64_t to) {
    return encode(callOpcode, from, to);
}

CallCode encodeJump(uint64_t from, uint64_t to) {
    constexpr uint8_t jumpOpcode = 0xe9;
    return encode(jumpOpcode, from, to);
}

bool isCall(const CallCode &code, uint64_t from, uint64_t to) {
    return code[0] == callOpcode && readDistance(&code[1]) == distanceOfCall(from, to);
}

namespace {
constexpr uint64_t imageSpan = 0x10000000; /* more than any version needs */
} // namespace

bool isInImage(uint64_t base, uint64_t address) {
    return address >= base && address < base + imageSpan;
}

bool isInside(std::span<const MemoryRange> ranges, uint64_t address) {
    return std::ranges::any_of(
        ranges, [address](const MemoryRange &range) { return address >= range.start && address < range.end; });
}

std::optional<uint64_t> findFreeRegion(uint64_t base, size_t size, const std::function<bool(uint64_t)> &isUsed) {
    constexpr uint64_t last = 0xf0000000;
    constexpr uint64_t step = 0x4000000;
    constexpr uint64_t page = 0x4000;
    for (uint64_t start = usualRegion; start <= last; start += step) {
        const uint64_t end = start + size;
        const bool overlaps = start < base + imageSpan && end > base;
        if (overlaps || !isReachable(base, end) || !isReachable(base + imageSpan, start) || !isReachable(end, base) ||
            !isReachable(start, base + imageSpan)) {
            continue;
        }
        bool isFree = true;
        for (uint64_t at = start; isFree && at < end; at += page) {
            isFree = !isUsed(at);
        }
        if (isFree) {
            return start;
        }
    }
    return std::nullopt;
}

std::optional<uint64_t> chooseRegion(uint64_t base, size_t size, std::span<const MemoryRange> used) {
    if (!isInside(used, base)) {
        return usualRegion;
    }
    return findFreeRegion(base, size, [used](uint64_t address) { return isInside(used, address); });
}

bool SettingsCopy::isWhole() const {
    const bool isWriting = (sequence & 1U) != 0;
    return magic == SharedBlock::expectedMagic && sequence != 0 && !isWriting && sequence == sequenceAfter &&
           !text.empty() && text.size() <= SharedBlock::settingsCapacity && text.find('\0') == std::string_view::npos;
}

} // namespace ol::loader
