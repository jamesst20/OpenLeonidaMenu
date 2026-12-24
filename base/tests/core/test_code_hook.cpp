#include "check.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using State = CodeHookBox::State;

CodeHook::Next leaveIt(Registers & /*registers*/) {
    return CodeHook::Next::GoOn;
}

uint8_t place[8];
constexpr CodeHook hook(addresses::showHelp, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, leaveIt);

CodeHookBox::Request &request(int32_t i) {
    return test::game.host.shared->codeHooks.requests[i];
}

} // namespace

TEST(asksForAHookOnce) {
    test::start();
    test::put(addresses::showHelp, &place);
    CHECK(!hook.isInstalled());
    hook.install();
    CHECK(request(0).state == State::Asked);
    CHECK_EQUAL(request(0).place, reinterpret_cast<uint64_t>(&place));
    CHECK_EQUAL(request(0).routine, reinterpret_cast<uint64_t>(&leaveIt));
    CHECK_EQUAL(request(0).codeSize, 6U);
    CHECK_EQUAL(request(0).code[4], 0x41);
    CHECK(!hook.isInstalled());

    request(0).state = State::Installed;
    hook.install();
    CHECK(hook.isInstalled());
    CHECK(request(1).state == State::Free);
}

TEST(doesNotAskAgainForAHookThatWasRefused) {
    test::start();
    test::put(addresses::showHelp, &place);
    hook.install();
    request(0).state = State::Refused;
    hook.install();
    CHECK(request(0).state == State::Refused);
    CHECK(!hook.isInstalled());
}

TEST(asksForNothingInAVersionWithoutThePlace) {
    test::start();
    test::remove(addresses::showHelp);
    hook.install();
    CHECK(request(0).state == State::Free);
    CHECK(!hook.isInstalled());
}
