#include "check.hpp"

#include "core/shared.hpp"
#include "ol_loader/verify.hpp"

#include <cstring>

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
    CHECK((encodeJump(0x2000, 0x1000) == CallCode{0xe9, 0xfb, 0xef, 0xff, 0xff}));
}

TEST(encodesCalls) {
    CHECK((encodeCall(0x1000, 0x1005) == CallCode{0xe8, 0, 0, 0, 0}));
    CHECK((encodeCall(0x2000, 0x1000) == CallCode{0xe8, 0xfb, 0xef, 0xff, 0xff}));

    CallCode code = encodeCall(0x1000, 0x1000);
    CHECK(isCall(code, 0x1000, 0x1000));
    CHECK(!isCall(code, 0x1000, 0x1005));
    code[0] = 0xe9;
    CHECK(!isCall(code, 0x1000, 0x1000));
}

TEST(knowsWhatACallCanReach) {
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
