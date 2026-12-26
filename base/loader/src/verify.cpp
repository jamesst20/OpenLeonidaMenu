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

namespace {

/* Whether the code has these bytes at a place. */
template <size_t size> bool hasAt(std::span<const uint8_t> code, size_t place, const std::array<uint8_t, size> &bytes) {
    return place <= code.size() && code.size() - place >= size && std::ranges::equal(code.subspan(place, size), bytes);
}

/* Where the "js" after the comparison goes, past a few moves of registers. */
std::optional<size_t> negativeBranch(std::span<const uint8_t> code, size_t at) {
    constexpr int mostMoves = 4;
    constexpr size_t longest = 6;
    for (int i = 0; i <= mostMoves && at + longest <= code.size(); i++) {
        const uint8_t *const now = &code[at];
        int64_t target = -1;
        if (now[0] == 0x78) {
            target = static_cast<int64_t>(at) + 2 + static_cast<int8_t>(now[1]);
        } else if (now[0] == 0x0f && now[1] == 0x88) {
            target = static_cast<int64_t>(at) + 6 + readDistance(now + 2);
        } else {
            const bool isMove = (now[0] == 0x48 || now[0] == 0x49 || now[0] == 0x4c || now[0] == 0x4d) && now[1] == 0x89;
            if (!isMove || (now[2] < 0xc0 && (now[2] & 0xc7) != 0x45)) {
                return std::nullopt;
            }
            at += now[2] >= 0xc0 ? 3 : 4;
            continue;
        }
        return target >= 0 && target < static_cast<int64_t>(code.size()) ? std::optional<size_t>(target) : std::nullopt;
    }
    return std::nullopt;
}

/* The uid that the code at a place writes into the first argument, or 0:
 * mov rax, [context]; movabs rcx, uid; (mov rax, [rax];) mov [rax], rcx */
uint64_t uidWrittenAt(std::span<const uint8_t> code, size_t at) {
    constexpr size_t longest = 24;
    if (at + longest > code.size() || (code[at] != 0x48 && code[at] != 0x49) || code[at + 1] != 0x8b) {
        return 0;
    }
    const uint8_t mode = code[at + 2];
    if (mode == 0x04 && code[at + 3] == 0x24) {
        at += 4;
    } else if (mode >= 0x40 && mode < 0x80) {
        at += 4;
    } else if (mode < 0x40) {
        at += 3;
    } else {
        return 0;
    }
    if (!hasAt(code, at, std::to_array<uint8_t>({0x48, 0xb9}))) {
        return 0;
    }
    uint64_t uid = 0;
    std::memcpy(&uid, &code[at + 2], sizeof uid);
    at += 2 + sizeof uid;
    if (hasAt(code, at, std::to_array<uint8_t>({0x48, 0x8b, 0x00}))) {
        at += 3;
    }
    return hasAt(code, at, std::to_array<uint8_t>({0x48, 0x89, 0x08})) ? uid : 0;
}

/* The start of the function that has the comparison at `at`: the nearest place on 16 bytes that sets up a stack frame,
 * or the comparison itself when the function has none. */
std::optional<size_t> startOfHandler(std::span<const uint8_t> code, size_t at) {
    constexpr size_t alignment = 16;
    constexpr size_t farthest = 0x60;
    constexpr auto frame = std::to_array<uint8_t>({0x55, 0x48, 0x89, 0xe5}); /* push rbp; mov rbp, rsp */
    for (size_t start = at / alignment * alignment;; start -= alignment) {
        if (at - start > farthest) {
            return std::nullopt;
        }
        if (hasAt(code, start, frame) || start == at) {
            return start;
        }
        if (start == 0) {
            return std::nullopt;
        }
    }
}

} // namespace

std::vector<FoundNative> findNatives(std::span<const uint8_t> code) {
    constexpr auto comparison = std::to_array<uint8_t>({0x83, 0x7f, 0x10, 0x00}); /* cmp dword [rdi+0x10], 0 */
    std::vector<FoundNative> found;
    for (auto from = code.begin();;) {
        const auto match = std::ranges::search(std::ranges::subrange(from, code.end()), comparison);
        if (match.empty()) {
            return found;
        }
        const auto at = static_cast<size_t>(match.begin() - code.begin());
        from = match.end();
        const std::optional<size_t> target = negativeBranch(code, at + comparison.size());
        const uint64_t uid = target ? uidWrittenAt(code, *target) : 0;
        const std::optional<size_t> start = uid != 0 ? startOfHandler(code, at) : std::nullopt;
        if (start) {
            found.push_back({.uid = uid, .start = *start});
        }
    }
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

bool isInImage(uint64_t base, uint64_t address) {
    constexpr uint64_t span = 0x10000000; /* more than any version needs */
    return address >= base && address < base + span;
}

bool SettingsCopy::isWhole() const {
    const bool isWriting = (sequence & 1U) != 0;
    return magic == SharedBlock::expectedMagic && sequence != 0 && !isWriting && sequence == sequenceAfter &&
           !text.empty() && text.size() <= SharedBlock::settingsCapacity && text.find('\0') == std::string_view::npos;
}

} // namespace ol::loader
