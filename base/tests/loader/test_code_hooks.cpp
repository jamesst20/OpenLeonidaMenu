#include "check.hpp"

#include "ol_loader/code_hooks.hpp"
#include "ol_loader/verify.hpp"

#include <algorithm>
#include <memory>

using namespace ol;
using namespace ol::loader;

namespace {

using State = CodeHookBox::State;

/* The game's code, the room for trampolines and what the core asks for. */
struct Place {
    std::array<uint8_t, 16> code = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x90, 0x90};
    std::array<uint8_t, CodeHooks::roomSize> room = {};
    CodeHookBox box = {};

    void ask(size_t i, uint8_t firstByte = 0x55) {
        box.requests[i] = {.place = reinterpret_cast<uint64_t>(code.data()),
                           .routine = 0x1122334455667788,
                           .code = {firstByte, 0x48, 0x89, 0xe5, 0x41, 0x57},
                           .codeSize = 6,
                           .state = State::Asked};
    }

    void poll() const {
        const CodeHooks hooks(Process(1), reinterpret_cast<uint64_t>(&box), reinterpret_cast<uint64_t>(room.data()));
        hooks.poll();
    }
};

} // namespace

TEST(leadsTheCodeToItsTrampoline) {
    const auto place = std::make_unique<Place>();
    place->ask(1);
    place->poll();
    CHECK(place->box.requests[1].state == State::Installed);
    const uint64_t from = reinterpret_cast<uint64_t>(place->code.data());
    const uint8_t *const trampoline = place->room.data() + CodeHooks::trampolineSize;
    CHECK(std::ranges::equal(encodeJump(from, reinterpret_cast<uint64_t>(trampoline)),
                             std::span(place->code).first(sizeof(CallCode))));
    CHECK_EQUAL(place->code[5], 0x57);
    CHECK_EQUAL(trampoline[0], 0x48);
    CHECK_EQUAL(place->room[0], 0);
}

TEST(leavesUnknownCodeAlone) {
    const auto place = std::make_unique<Place>();
    const auto before = place->code;
    place->ask(0, 0x56);
    place->poll();
    CHECK(place->box.requests[0].state == State::Refused);
    CHECK(place->code == before);
}

TEST(refusesHooksWhereCodeCannotBeChanged) {
    const auto place = std::make_unique<Place>();
    const auto before = place->code;
    place->ask(1);
    CodeHooks(Process(1), reinterpret_cast<uint64_t>(&place->box), 0).refuse();
    CHECK(place->box.requests[0].state == State::Free);
    CHECK(place->box.requests[1].state == State::Refused);
    CHECK(place->code == before);
}
