#include "check.hpp"
#include "game.hpp"

#include "ol/memory.hpp"

using namespace ol;

namespace {

struct Node {
    uint64_t unknown;
    const Node *next;
    float health;
};

uintptr_t addressOf(const auto &variable) {
    return reinterpret_cast<uintptr_t>(&variable);
}

} // namespace

TEST(readsAndWrites) {
    uint32_t number = 7;
    const Vec3 vector = {1.0F, 2.0F, 3.0F};
    test::startWithoutHud();
    CHECK_EQUAL(memory::read<uint32_t>(addressOf(number)), 7);
    CHECK(memory::write<float>(addressOf(number), 2.5F));
    CHECK_EQUAL(memory::read<float>(addressOf(number)), 2.5F);
    CHECK_EQUAL(memory::read<Vec3>(addressOf(vector)).z, 3.0F);
}

TEST(refusesBadAddresses) {
    static const uint8_t code[64] = {};
    const uintptr_t start = addressOf(code);
    test::startWithoutHud();
    CHECK_EQUAL(memory::read<uint64_t>(0), 0);
    CHECK(!memory::write<uint8_t>(0x20, 1));
    CHECK(!memory::isReadable(UINTPTR_MAX, 1));
    CHECK(!memory::isReadable(0x20000, SIZE_MAX));

    test::game.host.imageBase = start;
    test::put(addresses::codeEnd, code + 32);
    CHECK(!memory::isReadable(start, 1));
    CHECK(!memory::isReadable(start + 31, 4));
    CHECK(memory::isReadable(start + 32, 4));
}

TEST(followsPointers) {
    const Node last = {.unknown = 0, .next = nullptr, .health = 80.0F};
    const Node first = {.unknown = 0, .next = &last, .health = 0.0F};
    const Node *const start = &first;
    test::startWithoutHud();
    const uintptr_t health = memory::follow(addressOf(start), offsetof(Node, next), offsetof(Node, health));
    CHECK_EQUAL(memory::read<float>(health), 80.0F);
    CHECK_EQUAL(memory::follow(addressOf(start), offsetof(Node, next), offsetof(Node, next), 0), 0);
}

TEST(knowsWhatTheVersionHas) {
    test::startWithoutHud();
    CHECK(addresses::playerPed.isKnown());
    CHECK(!OffsetId{}.isKnown());
    CHECK(!OffsetId{.index = offsetCount}.isKnown());
    CHECK(areKnown(nullptr));
    CHECK(areKnown(needs<addresses::playerPed, values::defPath>));

    test::remove(values::defPath);
    CHECK(!areKnown(needs<addresses::playerPed, values::defPath>));
    CHECK_EQUAL(values::defPath.get(), 0);
}
