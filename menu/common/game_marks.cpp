#include "common/game_marks.hpp"

using namespace ol;

namespace {

struct Pool {
    uintptr_t slots;
    uint32_t stride;
    uint32_t size;
    uint8_t unknown[0x10];
    uintptr_t tags;
    uint32_t inUse;
};

static_assert(offsetof(Pool, tags) == 0x20 && offsetof(Pool, inUse) == 0x28, "the list must match the game");

/* The part of a mark that matters here. */
struct Slot {
    uint32_t style;
    uint8_t unknown1[0x44];
    float position[3];
    uint8_t unknown2[0x24];
    uint32_t name;
    uint8_t unknown3[0x3c];
    uint32_t number;
    uint8_t unknown4[0x6];
    uint8_t isRemoved; /* and will be gone soon */
};

constexpr uintptr_t slotStart = 0x88;

static_assert(slotStart + offsetof(Slot, position) == 0xd0, "a mark must match the game");
static_assert(slotStart + offsetof(Slot, name) == 0x100, "a mark must match the game");
static_assert(slotStart + offsetof(Slot, number) == 0x140, "a mark must match the game");
static_assert(slotStart + offsetof(Slot, isRemoved) == 0x14a, "a mark must match the game");

constexpr uint32_t mostMarks = 0x2000;

} // namespace

GameMarks::GameMarks() {
    const auto pool = memory::read<Pool>(memory::readPointer(menu::addresses::mapMarks.get()));
    if (pool.slots == 0 || pool.tags == 0 || pool.size > mostMarks) {
        return;
    }
    slots_ = pool.slots;
    tags_ = pool.tags;
    stride_ = pool.stride;
    size_ = pool.size;
    inUse_ = pool.inUse;
}

GameMark GameMarks::at(uint32_t slot) const {
    const auto tag = memory::read<uint32_t>(tags_ + (slot * sizeof(uint32_t)));
    if (slot >= size_ || (tag & inUse_) != inUse_) {
        return {};
    }
    const auto mark = memory::read<Slot>(slots_ + (static_cast<uintptr_t>(slot) * stride_) + slotStart);
    if (mark.isRemoved != 0) {
        return {};
    }
    return {
        .number = mark.number,
        .style = mark.style,
        .name = mark.name,
        .position = {.x = mark.position[0], .y = mark.position[1], .z = mark.position[2]},
    };
}

/* The number starts with the slot, and ends with how often that was used. */
GameMark GameMarks::find(uint32_t number) const {
    const GameMark mark = at(number >> 8U);
    return number != 0 && mark.number == number ? mark : GameMark{};
}

GameMark GameMarks::followed() const {
    return find(memory::read<uint32_t>(menu::addresses::mapMarkFollowed.get()));
}
