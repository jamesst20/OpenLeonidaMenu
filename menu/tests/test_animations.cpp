#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "animations/favourites.hpp"
#include "ol/ol.hpp"

#include <bit>
#include <cstring>
#include <string>

/* Clips: favourites, and what is playing. */

using namespace ol;

namespace {

using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Progress = test::Recorded<menu::natives::animationProgress>;
using Health = test::Recorded<natives::entityHealth>;
using Vehicle = test::Recorded<natives::pedVehicle>;

constexpr size_t originField = 0xe8;
constexpr uint32_t barFile = 0x4820dc7e;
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
    Progress::use();
    Health::use();
    Health::result = 100;
    Vehicle::use();
    test::put(menu::natives::pedAnimate, animate);
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    played = {};
    plays = 0;
    test::openMenu();
    CHECK(rows::choose("Animations"));
}

void playBarRock() {
    CHECK(rows::choose("Dances & moves"));
    CHECK(rows::choose("Club (17)"));
    CHECK(rows::choose("Bar rock (male)"));
    test::frame();
    test::press(buttons::circle);
}

/* As the native answers. */
void setProgress(float progress) {
    Progress::result = std::bit_cast<uint32_t>(progress);
}

} // namespace

TEST(keepsFavouriteClips) {
    openAnimations();
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(rows::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(test::game.message, "Play a clip first.");
    playBarRock();
    CHECK_EQUAL(played.file, barFile);
    CHECK(rows::choose("Add or remove the last clip as favourite"));
    test::press(test::openCombo);

    const std::string saved = test::game.saved;
    openAnimations(saved.c_str());
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(rows::choose("My favourites"));
    CHECK(rows::choose("Bar rock (male)"));
    test::frame();
    CHECK_EQUAL(plays, 1);
    CHECK_EQUAL(played.file, barFile);
    CHECK_EQUAL(played.name, usualClip);

    test::press(buttons::circle);
    CHECK(rows::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(favouriteClips::size(), 0);
}

TEST(tellsWhatIsPlaying) {
    openAnimations();
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::shows("Nothing"));
    playBarRock();
    test::press(buttons::circle);
    setProgress(0.42F);
    test::frames(2);
    CHECK_EQUAL(Progress::args[2].u, barFile);
    CHECK_EQUAL(Progress::args[3].u, usualClip);
    CHECK(test::shows("Bar rock (male), 42 %"));
    setProgress(0.0F);
    test::frames(3); /* between two rounds */
    CHECK(test::shows("Bar rock (male), 42 %"));
    test::frames(20);
    CHECK(test::shows("Nothing"));
}
