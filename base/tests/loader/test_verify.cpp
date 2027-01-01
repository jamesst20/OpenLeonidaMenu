#include "check.hpp"

#include "core/shared.hpp"
#include "ol_loader/verify.hpp"

#include <array>
#include <cstring>
#include <vector>

using namespace ol;
using namespace ol::loader;

TEST(knowsAnImportStub) {
    /* The distance counts from the end of the instruction. */
    constexpr uint64_t address = 0x92c7380;
    constexpr uint64_t slot = 0xa746878;
    constexpr auto distance = static_cast<int32_t>(slot - (address + 6));
    ImportStub code = {0xff, 0x25};
    std::memcpy(&code[2], &distance, sizeof distance);
    CHECK(isImportStub(code, address, slot));
    CHECK(!isImportStub(code, address, slot + 1));
    code[0] = 0x90; /* not a jmp */
    CHECK(!isImportStub(code, address, slot));
}

TEST(knowsAnImportThatIsLoaded) {
    constexpr uint64_t base = 0x400000;
    constexpr uint64_t stub = 0x92c7380;
    CHECK(!isImportLoaded(0, base, stub));
    CHECK(!isImportLoaded(stub + 6, base, stub));
    CHECK(!isImportLoaded(stub + 6 - base, base, stub));
    CHECK(isImportLoaded(0x800123450, base, stub));
    CHECK(isImportLoaded(0x92ca640, base, stub)); /* a hook in the room after the game's code */
}

TEST(findsRoomThatOtherToolsLeft) {
    std::array<uint8_t, 0x100> code = {};
    CHECK(findUnusedRoom(code, 0x40) == 0xc0);
    code[0xff] = 1;
    CHECK(findUnusedRoom(code, 0x40) == 0xb0);
    code[0x40] = 1;
    code[0xb8] = 1;
    CHECK(findUnusedRoom(code, 0x40) == 0x70);
    CHECK(findUnusedRoom(code, 0x60) == 0x50);
    CHECK(!findUnusedRoom(code, 0x70));
    CHECK(!findUnusedRoom(std::span(code).first(8), 0x10));
}

TEST(findsAUid) {
    constexpr uint64_t uid = 0x6471f11ff69d8a77;
    std::array<uint8_t, 32> code = {};
    std::memcpy(&code[10], &uid, sizeof uid);
    CHECK(containsUid(code, uid));
    CHECK(!containsUid(code, 0x1122334455667788));
    CHECK(!containsUid(std::span(code).first(4), uid));
}

TEST(encodesJumps) {
    CHECK((encodeJump(0x2000, 0x1000) == JumpCode{0xe9, 0xfb, 0xef, 0xff, 0xff}));
}

TEST(knowsWhatAJumpCanReach) {
    CHECK(isReachable(0x400000, 0x401000));
    CHECK(isReachable(0, 0x80000004)); /* the largest distance */
    CHECK(!isReachable(0, 0x80000005));
    CHECK(!isReachable(0x100000000, 0));
}

TEST(keepsOnlyWholeSaves) {
    const SettingsCopy good = {
        .sequence = 2, .text = "speed=4\n", .sequenceAfter = 2, .magic = SharedBlock::expectedMagic};
    const auto isWholeWith = [&](auto change) {
        SettingsCopy copy = good;
        change(copy);
        return copy.isWhole();
    };
    const std::string zeros(8, '\0');
    CHECK(good.isWhole());
    CHECK(!SettingsCopy{.text = zeros}.isWhole()); /* a game that is closing */
    CHECK(!isWholeWith([&](SettingsCopy &copy) { copy.text = zeros; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.magic = 0; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.text = ""; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.sequenceAfter = 4; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.sequence = copy.sequenceAfter = 3; })); /* still being written */
}

TEST(findsAFreePlaceWhereverTheGameIs) {
    constexpr size_t size = 0x33d000;
    const auto nothing = [](uint64_t) { return false; };
    CHECK(findFreeRegion(0x6730c000, size, nothing) == 0x10000000);
    CHECK(findFreeRegion(0x70834000, size, nothing) == 0x10000000);
    /* What the console showed in a game where 0x10000000 was taken. */
    const std::array<MemoryRange, 3> used = {
        {{0x4b40000, 0x13308000}, {0x133c0000, 0x13400000}, {0x127a6c000, 0x127c0c000}}};
    CHECK(isInside(used, 0x4b40000) && isInside(used, 0x133fffff));
    CHECK(!isInside(used, 0x13308000) && !isInside({}, 0x4b40000));
    CHECK(findFreeRegion(0x4b40000, size, [&](uint64_t at) { return isInside(used, at); }) == 0x22000000);
    /* Here the game itself covers 0x10000000. */
    const auto low = findFreeRegion(0x6234000, size, nothing);
    CHECK(low.has_value());
    CHECK(!isInImage(0x6234000, *low));
    CHECK(!isInImage(0x6234000, *low + size));
    /* A tool that has a page in the middle. */
    const auto other = findFreeRegion(0x6730c000, size, [](uint64_t at) { return at == 0x10100000; });
    CHECK(other == 0x12000000);
    CHECK(!findFreeRegion(0x6730c000, size, [](uint64_t) { return true; }));
    for (uint64_t base = 0x400000; base < 0x80000000; base += 0x1234000) {
        const auto place = findFreeRegion(base, size, nothing);
        CHECK(place.has_value());
        CHECK(*place >= base + 0x10000000 || *place + size <= base);
        CHECK(isReachable(base, *place) && isReachable(base + 0x10000000, *place));
    }
}

TEST(noticesThatAnotherToolTookThePlace) {
    constexpr size_t size = 0xa94000;
    constexpr uint64_t place = 0x12000000;
    /* What a tool mapped that came into the game at the same time. */
    const std::array<MemoryRange, 2> used = {{{0x400000, 0xfc10000}, {0x12384000, 0x12388000}}};
    CHECK(isAnyUsed(used, place, size));
    CHECK(!isAnyUsed(used, 0x14000000, size));
    CHECK(!isAnyUsed(used, 0x12388000, size) && !isAnyUsed(used, 0x12384000 - size, size));
    CHECK(isAnyUsed(used, 0x12387fff, 1) && !isAnyUsed({}, place, size));
}

TEST(leavesTheRoomBehindTheGameToOthers) {
    constexpr size_t size = 0xac8000;
    constexpr uint64_t base = 0x400000;
    /* A program that runs mods, before it has mapped all of its pages from 0xfb30000 to 0x1abb4000. */
    const std::array<MemoryRange, 2> used = {{{base, 0xf92c000}, {0xfb30000, 0x19974000}}};
    const auto place = chooseRegion(base, size, used);
    CHECK(place.has_value() && *place >= 0x1abb4000);
}

TEST(hasRoomForManyMenusInOneRunOfTheGame) {
    constexpr size_t size = 0xa00000;
    constexpr uint64_t base = 0x400000;
    std::vector<MemoryRange> menus;
    const auto isUsed = [&](uint64_t address) { return isInside(menus, address); };
    while (const auto place = findFreeRegion(base, size, isUsed)) {
        menus.push_back({*place, *place + size});
    }
    CHECK(menus.size() == 49);
}

TEST(takesTheUsualPlaceWhenTheMemoryIsNotKnown) {
    constexpr size_t size = 0x33d000;
    constexpr uint64_t base = 0x400000;
    CHECK(chooseRegion(base, size, {}) == usualRegion);
    const std::array<MemoryRange, 1> withoutGame = {{{0x10000000, 0x20000000}}};
    CHECK(chooseRegion(base, size, withoutGame) == usualRegion);
    const std::array<MemoryRange, 2> all = {{{base, 0xec80000}, {0x1e000000, 0x1e004000}}};
    CHECK(chooseRegion(base, size, all) == 0x20000000);
}
