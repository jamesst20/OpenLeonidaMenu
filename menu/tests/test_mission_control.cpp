#include "check.hpp"
#include "fake_missions.hpp"
#include "fake_pause_menu.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <vector>

using namespace ol;

namespace {

constexpr int32_t readFrames = 20;

/* On the page, in the middle of a mission or not. */
void open(FakeMissions &missions, bool isRunning) {
    missions.setState(missions.add("First", FakeMissions::story, FakeMissions::open), isRunning ? 1 : 0);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Missions"));
    test::frames(readFrames);
}

} // namespace

TEST(missionControlNeedsAMission) {
    test::start();
    FakeMissions missions;
    const FakePauseMenu pauseMenu;
    open(missions, false);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows("No mission is running"));
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    CHECK_EQUAL(missions.locks(), 0);
}

TEST(missionControlAsksBeforeItTellsTheGame) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, false, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows(">Quit this mission?<"));
    CHECK(test::choose("No"));
    CHECK(rows::choose("Restart mission"));
    test::frames(2);
    CHECK(test::shows(">Restart this mission?<"));
    CHECK(FakePauseMenu::sent.empty());
    CHECK(test::choose("Yes"));
    test::frames(readFrames);
    CHECK_EQUAL(FakePauseMenu::sent.size(), 1U);
    CHECK_EQUAL(FakePauseMenu::menu, 0x01c46ad2U);
    CHECK_EQUAL(FakePauseMenu::sent[0].event, 0xb841988cU);
    CHECK_EQUAL(FakePauseMenu::sent[0].action, 0x686063b4U);
}

TEST(missionControlFollowsWhatTheMissionOffers) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(false, true, false, true);
    open(missions, true);
    CHECK(rows::choose("Restart from checkpoint"));
    test::frames(2);
    CHECK(test::shows("The game does not offer this now"));
    CHECK(rows::choose("Skip this section"));
    CHECK(rows::choose("Skip this section"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    pauseMenu.offer(true, true, true, true);
    test::frames(readFrames);
    CHECK(rows::choose("Skip this section"));
    CHECK(test::choose("Yes"));
    test::frames(2);
    CHECK_EQUAL(FakePauseMenu::sent.size(), 1U);
    CHECK_EQUAL(FakePauseMenu::sent[0].action, 0xb0d1f534U);
}

TEST(aMissionThatOffersNothingIsLeftAlone) {
    test::start();
    FakeMissions missions;
    const FakePauseMenu pauseMenu;
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows("The game does not offer this in this mission"));
    CHECK(!test::shows(">Quit this mission?<"));
    CHECK(FakePauseMenu::sent.empty());
}

TEST(saysWhenTheGameDoesNotReact) {
    constexpr int32_t mostFrames = 320;
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    const auto quit = [] {
        CHECK(rows::choose("Quit mission"));
        CHECK(test::choose("Yes"));
        test::frames(readFrames);
    };
    const auto isTold = [] { return test::game.message.find("did not react") != std::string::npos; };
    quit();
    pauseMenu.offer(false, false, false, false);
    test::frames(mostFrames);
    CHECK(!isTold());
    pauseMenu.offer(true, true, true, true);
    test::frames(readFrames);
    quit();
    CHECK(!isTold());
    test::frames(mostFrames);
    CHECK(isTold());
    CHECK_EQUAL(FakePauseMenu::sent.size(), 2U);
}

TEST(missionControlSendsNothingThatNobodyHears) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    pauseMenu.listen(false);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
}

TEST(missionControlGivesUpWithoutAHud) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(test::select("Yes"));
    test::game.isHudVisible = false;
    test::press(buttons::cross);
    test::frames(100);
    test::game.isHudVisible = true;
    test::frames(5);
    CHECK(FakePauseMenu::sent.empty());
    CHECK(test::game.message.find("did not take it") != std::string::npos);
}

TEST(aMissionThatEndsMeanwhileIsNotQuit) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(test::select("Yes"));
    pauseMenu.offer(true, true, true, false);
    test::frames(readFrames);
    test::press(buttons::cross);
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    CHECK(!test::shows(">Quit this mission?<"));
    CHECK(test::shows("The game does not offer this now"));
}
