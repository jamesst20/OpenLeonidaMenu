#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "animations/favourites.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <string>

/* Clips and favourites. */

using namespace ol;

namespace {

using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Health = test::Recorded<natives::entityHealth>;
using Vehicle = test::Recorded<natives::pedVehicle>;

constexpr size_t originField = 0xe8;
constexpr uint32_t barFile = 0x6cd074c;
constexpr uint32_t usualClip = 0x44e21c90;

Clip played;
int32_t plays;

void animate(NativeContext *context) {
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    std::memcpy(&played.file, animation + 0x8, sizeof played.file);
    std::memcpy(&played.name, animation + 0xc, sizeof played.name);
    plays++;
}

void openAnimations(const char *settings = nullptr) {
    test::start(settings);
    Load::use();
    Loaded::use();
    Loaded::result = 1;
    Health::use();
    Health::result = 100;
    Vehicle::use();
    test::put(menu::natives::pedAnimate, animate);
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    played = {};
    plays = 0;
    test::openMenu();
    CHECK(test::choose("Animations Menu"));
}

void playBarRock() {
    CHECK(test::choose("Clips"));
    CHECK(test::choose("Club (15)"));
    CHECK(test::choose("Bar rock (male)"));
    test::frame();
    test::press(buttons::circle);
}

} // namespace

TEST(keepsFavouriteClips) {
    openAnimations();
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(test::game.help, "Play a clip first.");
    playBarRock();
    CHECK_EQUAL(played.file, barFile);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    test::press(test::openCombo);

    const std::string saved = test::game.saved;
    openAnimations(saved.c_str());
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::choose("Favourite clips"));
    CHECK(test::choose("Bar rock (male)"));
    test::frame();
    CHECK_EQUAL(plays, 1);
    CHECK_EQUAL(played.file, barFile);
    CHECK_EQUAL(played.name, usualClip);

    test::press(buttons::circle);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(favouriteClips::size(), 0);
}
