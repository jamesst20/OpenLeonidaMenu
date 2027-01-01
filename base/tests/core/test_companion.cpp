#include "check.hpp"
#include "game.hpp"

#include "core/shared.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <memory>
#include <string>

using namespace ol;

namespace {

CompanionBox &box() {
    return test::game.host.shared->companion;
}

/* As the loader does it. */
void deliver(uint32_t kind, const std::string &text) {
    box().fromIt.kind = kind;
    box().fromIt.size = static_cast<uint32_t>(text.size());
    std::memcpy(box().fromIt.text, text.c_str(), text.size() + 1);
    box().fromIt.number++;
}

} // namespace

TEST(theMenuTellsWhetherItHasACompanion) {
    test::start();
    CHECK(!Companion::isThere());
    CHECK(Companion::state() == Companion::State::Off);
    CHECK(box().wish == CompanionBox::Wish::Unsaid);
    box().isThere = 1;
    CHECK(Companion::isThere());
    Companion::setWanted(true);
    CHECK(box().wish == CompanionBox::Wish::Yes);
    box().state = CompanionBox::State::Starting;
    CHECK(Companion::state() == Companion::State::Starting);
    box().state = CompanionBox::State::Connected;
    CHECK(Companion::state() == Companion::State::Connected);
    box().state = CompanionBox::State::Failed;
    CHECK(Companion::state() == Companion::State::Failed);
    Companion::setWanted(false);
    CHECK(box().wish == CompanionBox::Wish::No);
}

TEST(oneMessageAtATimeGoesToTheCompanion) {
    test::start();
    CHECK(Companion::send('A', "first", 5));
    CHECK_EQUAL(box().toIt.number, 1U);
    CHECK_EQUAL(std::string(box().toIt.text, box().toIt.size), "first");
    CHECK(!Companion::send('B', "second", 6));
    box().passedOn = 1;
    CHECK(Companion::send('B', "", 0));
    CHECK_EQUAL(box().toIt.number, 2U);
    CHECK_EQUAL(box().toIt.kind, uint32_t{'B'});
    box().passedOn = 2;
    const std::string tooLong(Companion::mostToIt + 1, 'x');
    CHECK(!Companion::send('C', tooLong.c_str(), static_cast<int32_t>(tooLong.size())));
    CHECK(Companion::send('C', tooLong.c_str(), Companion::mostToIt));
}

TEST(aMessageOfTheCompanionIsKeptUntilTheNextCall) {
    test::start();
    CHECK(Companion::next() == nullptr);
    deliver('S', "running");
    const Companion::Message *const message = Companion::next();
    CHECK(message != nullptr);
    CHECK_EQUAL(message->kind, uint32_t{'S'});
    CHECK_EQUAL(message->text, "running");
    CHECK_EQUAL(message->size, 7);
    CHECK_EQUAL(box().read, 0U);
    CHECK(Companion::next() == nullptr);
    CHECK_EQUAL(box().read, 1U);
    deliver('L', "");
    CHECK_EQUAL(Companion::next()->text, "");
}
