#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "quick/quick.hpp"
#include "self/self.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Ammo = test::Recorded<menu::natives::pedInfiniteAmmo>;
using Clip = test::Recorded<menu::natives::pedInfiniteClip>;

void start(const char *settings = nullptr) {
    test::start(settings);
    Ammo::use();
    Clip::use();
    test::putRest(needs<Entity::invincibleNeeds, Player::wantedNeeds, menu::natives::policeActive>);
}

} // namespace

TEST(easyModeSwitchesAllOfItOnAndOff) {
    start();
    test::frames(2);
    CHECK(!isPlayerProtected());
    test::openMenu();
    CHECK(test::choose("Quick Access"));
    CHECK(test::choose("Easy mode"));
    test::frames(2);
    CHECK(easyMode && isPlayerProtected());
    CHECK(Ammo::args[2].i != 0);
    CHECK(Clip::args[2].i != 0);
    CHECK(test::choose("Easy mode"));
    test::frames(2);
    CHECK(!easyMode && !isPlayerProtected());
    CHECK_EQUAL(Ammo::args[2].i, 0);
    CHECK_EQUAL(Clip::args[2].i, 0);
}

TEST(easyModeLeavesTheOtherSwitchesAlone) {
    start("god_mode=1\ninfinite_ammo=1\neasy_mode=1\n");
    test::frames(2);
    CHECK(easyMode);
    easyMode = false;
    test::frames(2);
    CHECK(isPlayerProtected());
    CHECK(Ammo::args[2].i != 0);
    CHECK_EQUAL(Clip::args[2].i, 0);
}
