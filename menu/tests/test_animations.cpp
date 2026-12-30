#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "animations/favourites.hpp"
#include "bodyguard/bodyguard.hpp"
#include "ol/ol.hpp"

#include <bit>
#include <cstring>
#include <set>
#include <string>
#include <vector>

/* Clips: favourites, what is playing, sync with partner and Playing now list. */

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

struct AnimatedCall {
    uint64_t person = 0;
    uint32_t file = 0;
    uint32_t clip = 0;
    uint32_t anchorMode = 0;
    uint64_t flags = 0;
    Vec3 anchor = {};
    float yaw = 0.0F;
};

Clip played;
int32_t plays;
std::vector<AnimatedCall> animatedCalls;
std::set<uint32_t> loadedFiles;
bool useLoadedSet;

void animate(NativeContext *context) {
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    AnimatedCall call = {.person = context->args[0].u};
    std::memcpy(&call.file, animation + 0x8, sizeof call.file);
    std::memcpy(&call.clip, animation + 0xc, sizeof call.clip);
    std::memcpy(&call.anchorMode, animation + 0x34, sizeof call.anchorMode);
    std::memcpy(&call.flags, animation + 0x38, sizeof call.flags);
    std::memcpy(&call.anchor.x, animation + 0x58, sizeof call.anchor.x);
    std::memcpy(&call.anchor.y, animation + 0x5c, sizeof call.anchor.y);
    std::memcpy(&call.anchor.z, animation + 0x60, sizeof call.anchor.z);
    std::memcpy(&call.yaw, animation + 0x70, sizeof call.yaw);
    played = {.file = call.file, .name = call.clip};
    plays++;
    animatedCalls.push_back(call);
}

void answerLoaded(NativeContext *context) {
    const auto file = static_cast<uint32_t>(context->args[0].u);
    context->result[0].u = useLoadedSet ? static_cast<uint64_t>(loadedFiles.contains(file)) : Loaded::result;
}

void openAnimations(const char *settings = nullptr) {
    test::start(settings);
    Load::use();
    Loaded::use();
    Loaded::result = 1;
    useLoadedSet = false;
    loadedFiles.clear();
    Progress::use();
    Health::use();
    Health::result = 100;
    Vehicle::use();
    test::put(menu::natives::pedAnimate, animate);
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    played = {};
    plays = 0;
    animatedCalls.clear();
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
    CHECK(rows::choose("Add or remove as favourite"));
    CHECK_EQUAL(test::game.message, "Play an animation first.");
    playBarRock();
    CHECK_EQUAL(played.file, barFile);
    CHECK(rows::choose("Add or remove as favourite"));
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
    CHECK(rows::choose("Add or remove as favourite"));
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

TEST(syncsTwoClipsWithNearestPersonAndStopsBoth) {
    openAnimations();
    FakeStreet::use();
    const Person partner = FakeStreet::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
    FakeStreet::Entities::listAs(EntityKind::Person);
    test::put(menu::natives::animationLoaded, answerLoaded);
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);

    /* Turn Sync with somebody -> Nearest person (index 2: Off -> Partner -> Nearest person). */
    CHECK(rows::select("Sync with somebody"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK(test::shows("Nearest person"));

    /* First clip: stored for player, shows help prompt, nothing played yet. */
    CHECK(rows::choose("Dances & moves"));
    CHECK(rows::choose("Club (17)"));
    CHECK(rows::choose("Bar rock (male)"));
    CHECK_EQUAL(test::game.message, "Your move is picked. Now choose one for the other person.");
    test::frame();
    CHECK(animatedCalls.empty());

    /* Second clip: waits until BOTH dictionaries are loaded, then starts both anchored together. */
    useLoadedSet = true;
    loadedFiles = {barFile}; /* only player's file loaded so far */
    CHECK(rows::choose("Bar rock (female)"));
    test::frames(2);
    CHECK(animatedCalls.empty());
    CHECK(Load::count > 0);

    const uint32_t partnerFile = static_cast<uint32_t>(Load::args[0].u);
    loadedFiles.insert(partnerFile);
    test::frame();
    CHECK_EQUAL(animatedCalls.size(), 2U);
    CHECK_EQUAL(animatedCalls[0].person, fake::player.lo);
    CHECK_EQUAL(animatedCalls[0].file, barFile);
    CHECK_EQUAL(animatedCalls[0].anchorMode, 1U);
    CHECK_EQUAL(animatedCalls[0].flags, 17U); /* repeat (1) | anchored (16) */
    CHECK_EQUAL(animatedCalls[1].person, partner.handle().lo);
    CHECK_EQUAL(animatedCalls[1].file, partnerFile);
    CHECK_EQUAL(animatedCalls[1].anchorMode, 1U);
    CHECK_EQUAL(animatedCalls[1].flags, 17U);
    CHECK_EQUAL(animatedCalls[0].anchor.x, animatedCalls[1].anchor.x);
    CHECK_EQUAL(animatedCalls[0].anchor.y, animatedCalls[1].anchor.y);
    CHECK_EQUAL(animatedCalls[0].anchor.z, animatedCalls[1].anchor.z);
    CHECK_EQUAL(animatedCalls[0].yaw, animatedCalls[1].yaw);

    /* Stop animation stops both player and synced partner. */
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Stop animation"));
    CHECK_EQUAL(FakeStreet::StopTasks::count, 2);
}

TEST(syncsWithStoryPartnerFromAdultMenu) {
    openAnimations();
    FakeStreet::use();
    const Person partner = FakeStreet::addPerson(fake::playerPosition + Vec3{.y = 2.0F});
    FakeStreet::Entities::listAs(EntityKind::Person);
    static Handle partnerHandle;
    partnerHandle = partner.handle();
    test::put(
        menu::natives::partnerPed,
        +[](NativeContext *context) { std::memcpy(context->result, &partnerHandle, sizeof partnerHandle); });
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);

    CHECK(rows::choose("Adult"));
    CHECK(rows::select("Sync with somebody"));
    test::press(buttons::padRight); /* Off -> Partner */
    CHECK(test::shows("Partner"));

    CHECK(rows::choose("Sexy (24)"));
    CHECK(rows::choose("Sexy latin"));
    CHECK_EQUAL(test::game.message, "Your move is picked. Now choose one for the other person.");
    CHECK(rows::choose("Sexy latin (male)"));
    test::frame();
    CHECK_EQUAL(animatedCalls.size(), 2U);
    if (animatedCalls.size() == 2U) {
        CHECK_EQUAL(animatedCalls[0].person, fake::player.lo);
        CHECK_EQUAL(animatedCalls[0].file, 0xc3f29f4fU);
        CHECK_EQUAL(animatedCalls[1].person, partner.handle().lo);
        CHECK_EQUAL(animatedCalls[1].file, 0xed0c8b2aU);
        CHECK((animatedCalls[1].flags & 16U) != 0);
    }
}

TEST(playingNowListsActivePedsAndStopsIndividuallyOrAll) {
    openAnimations();
    FakeStreet::use();
    const Person partner = FakeStreet::addPerson(fake::playerPosition + Vec3{.x = 2.0F});
    FakeStreet::Entities::listAs(EntityKind::Person);
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);

    /* Start a synced pair so both player and partner are tracked with distinct clips. */
    CHECK(rows::select("Sync with somebody"));
    test::press(buttons::padRight);
    test::press(buttons::padRight); /* Nearest person */
    CHECK(rows::choose("Dances & moves"));
    CHECK(rows::choose("Club (17)"));
    CHECK(rows::choose("Bar rock (male)"));
    CHECK(rows::choose("Bar rock (female)"));
    test::frame();
    CHECK_EQUAL(animatedCalls.size(), 2U);

    /* Open Playing now submenu and verify both entries and Stop all. */
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Playing now"));
    CHECK(test::shows("Stop all"));
    CHECK(test::shows("Person: Bar rock (male)"));
    CHECK(test::shows("Person: Bar rock (female)"));

    /* Stop only the partner's row; player's row stays listed. */
    CHECK(rows::choose("Person: Bar rock (female)"));
    CHECK_EQUAL(FakeStreet::StopTasks::count, 1);
    CHECK_EQUAL(FakeStreet::StopTasks::args[0].u, partner.handle().lo);
    CHECK(test::shows("Person: Bar rock (male)"));
    CHECK(!test::shows("Person: Bar rock (female)"));

    /* Stop all stops the remaining active ped and leaves Nobody is animating now. */
    CHECK(rows::choose("Stop all"));
    CHECK_EQUAL(FakeStreet::StopTasks::count, 2);
    CHECK(test::shows("Nobody is animating now"));
}

TEST(syncsWithBodyguardWhenChosen) {
    openAnimations();
    FakeStreet::use();
    const Person guard = FakeStreet::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
    FakeStreet::Entities::listAs(EntityKind::Person);
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds, newGuardNeeds>);
    addGuard(guard);

    CHECK(rows::select("Sync with somebody"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    test::press(buttons::padRight); /* Bodyguard */
    CHECK(test::shows("Bodyguard"));

    CHECK(rows::choose("Dances & moves"));
    CHECK(rows::choose("Club (17)"));
    CHECK(rows::choose("Bar rock (male)"));
    CHECK(rows::choose("Bar rock (female)"));
    test::frame();
    CHECK_EQUAL(animatedCalls.size(), 2U);
    CHECK_EQUAL(animatedCalls[0].person, fake::player.lo);
    CHECK_EQUAL(animatedCalls[1].person, guard.handle().lo);
}
