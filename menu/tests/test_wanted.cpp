#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/fight.hpp"
#include "common/map_mark.hpp"
#include "core/api_box.hpp"
#include "core/host.hpp"
#include "core/nav.hpp"
#include "core/row_path.hpp"
#include "core/search.hpp"
#include "core/shared.hpp"
#include "ol/ol.hpp"
#include "tree/tree.hpp"

#include <string>
#include <string_view>
#include <vector>

using namespace ol;

namespace {

using Level = test::Recorded<natives::wantedLevel>;
using Set = test::Recorded<natives::wantedSet>;
using Clear = test::Recorded<natives::wantedClear>;
using Max = test::Recorded<natives::wantedMax>;
using Points = test::Recorded<natives::wantedPoints>;
using SetMaxPoints = test::Recorded<natives::wantedSetMaxPoints>;
using Difficulty = test::Recorded<menu::natives::policeDifficulty>;
using ResetDifficulty = test::Recorded<menu::natives::policeResetDifficulty>;
using IgnoreCrimes = test::Recorded<menu::natives::crimesIgnore>;
using IgnoredByPolice = test::Recorded<menu::natives::policeIgnore>;
using IgnoredByPeople = test::Recorded<menu::natives::peopleIgnore>;
using IgnoreEvents = test::Recorded<menu::natives::pedIgnoreEvents>;
using Group = test::Recorded<menu::natives::pedGroup>;
using SetGroup = test::Recorded<natives::pedSetGroup>;
using InCombat = test::Recorded<menu::natives::pedInCombat>;
using Stop = test::Recorded<natives::pedStopTasks>;
using AddMark = test::Recorded<menu::natives::mapMarkAdd>;
using MoveMark = test::Recorded<menu::natives::mapMarkMove>;
using People = test::FakeEntities<1>;

void openWanted(uint64_t level) {
    test::start();
    Level::use();
    Set::use();
    Clear::use();
    Max::use();
    Points::use();
    SetMaxPoints::use();
    Difficulty::use();
    ResetDifficulty::use();
    IgnoreCrimes::use();
    IgnoredByPolice::use();
    IgnoredByPeople::use();
    IgnoreEvents::use();
    test::putRest(needs<Player::wantedNeeds, menu::natives::policeActive, menu::natives::alarmsClear,
                        menu::natives::alarmsOff, menu::natives::angerOff, nearbyNeeds, friendNeeds, calmNeeds>);
    Level::result = level;
    Max::result = 5;
    Points::result = 1000;
    test::openMenu();
    CHECK(rows::choose("Police & stealth"));
}

constexpr const char *policeParts[] = {"The police don't see me", "Crimes add no stars", "Lose my stars at once"};

/* The state of the row "No police trouble", or of any other switch on the page. */
SwitchState stateOf(const char *label) {
    for (const Item &item : policeTree.items) {
        if (std::string_view(item.label()) == label) {
            return item.switchState();
        }
    }
    check::fail(__FILE__, __LINE__, std::string(label) + " is not there");
    return SwitchState::Off;
}

bool isHidden(const char *label) {
    for (const Item &item : policeTree.items) {
        if (std::string_view(item.label()) == label) {
            return item.isHidden();
        }
    }
    return true;
}

/* The rows of quick access under "On now". */
std::vector<std::string> activeRows() {
    std::vector<std::string> labels;
    bool isActive = false;
    quickAccessPage.opened(quickAccessPage);
    for (const Item &row : quickAccessPage.items) {
        if (row.kind() == ItemKind::Section) {
            isActive = std::string_view(row.label()) == "On now";
        } else if (isActive) {
            labels.emplace_back(row.label());
        }
    }
    return labels;
}

} // namespace

TEST(showsTheWantedLevel) {
    openWanted(2);
    test::frames(60);
    CHECK(test::shows("2/6"));
    Level::result = 4;
    test::frames(2);
    CHECK(test::shows("4/6"));
}

TEST(setsAndClearsTheStars) {
    openWanted(0);
    CHECK(rows::select("Wanted level"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Set::args[2].u, 1);
    CHECK_EQUAL(SetMaxPoints::count, 0);
    CHECK(test::shows("1/6"));

    CHECK(rows::choose("Clear wanted level"));
    CHECK_EQUAL(Clear::count, 1);
    CHECK_EQUAL(Set::args[2].u, 0);
}

TEST(losesNewStarsAtOnce) {
    openWanted(0);
    CHECK(rows::choose("Lose my stars at once"));
    Clear::use();
    Level::result = 1;
    test::frame();
    CHECK_EQUAL(Clear::count, 1);
}

TEST(endsAChaseWithoutStars) {
    using Active = test::Recorded<menu::natives::policeActive>;
    openWanted(0);
    CHECK(rows::choose("Lose my stars at once"));
    Clear::use();
    Active::use();
    test::frames(120);
    CHECK_EQUAL(Clear::count, 0);
    Active::result = 1;
    test::frame();
    CHECK_EQUAL(Clear::count, 1);
}

TEST(givesTheGameItsOwnLimitBack) {
    openWanted(0);
    CHECK(rows::select("Max wanted level"));
    test::press(buttons::padRight);
    test::frames(120);
    CHECK(SetMaxPoints::count > 0);
    CHECK_EQUAL(Points::args[0].u, 1);
    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(Points::args[0].u, 6);
    CHECK_EQUAL(SetMaxPoints::args[0].u, 999);
}

TEST(repeatsThePoliceDifficultyAndResetsIt) {
    openWanted(0);
    CHECK(rows::select("Police difficulty"));
    CHECK_EQUAL(Difficulty::count, 0);
    test::press(buttons::padRight);
    test::frames(120);
    CHECK(Difficulty::count >= 4 && Difficulty::count <= 6);
    CHECK_EQUAL(Difficulty::args[2].f, 0.01F);
    CHECK_EQUAL(ResetDifficulty::count, 0);

    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(ResetDifficulty::count, 1);
}

TEST(crimesStillAddStarsWhileThePoliceDoNotSeeThePlayer) {
    openWanted(0);
    CHECK(rows::choose("The police don't see me"));
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    Clear::use();
    Level::result = 2;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, 0);
    CHECK_EQUAL(IgnoredByPeople::count, 0);
    CHECK_EQUAL(Clear::count, 0);
    CHECK(rows::choose("The police don't see me"));
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 0);
}

TEST(losingTheStarsGoesBeforeLockingThem) {
    openWanted(2);
    CHECK(rows::choose("Lock wanted level"));
    CHECK(rows::choose("Lose my stars at once"));
    Set::use();
    Clear::use();
    test::frame();
    CHECK_EQUAL(Set::args[2].u, 0);
    CHECK_EQUAL(Clear::count, 1);
    CHECK(rows::choose("Lock wanted level"));
}

TEST(noPoliceTroubleShowsAndSwitchesItsThreeParts) {
    openWanted(0);
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Off);
    CHECK(rows::choose("No police trouble"));
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::On);
    for (const char *part : policeParts) {
        CHECK_EQUAL(stateOf(part), SwitchState::On);
    }
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    CHECK(IgnoreCrimes::count > 0);

    for (const char *part : policeParts) {
        CHECK(rows::choose(part));
        CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Partial);
        test::frame();
        CHECK(test::shows(">Partial<"));
        CHECK(rows::choose("No police trouble"));
        CHECK_EQUAL(stateOf("No police trouble"), SwitchState::On);
        CHECK_EQUAL(stateOf(part), SwitchState::On);
    }
    CHECK(rows::choose("No police trouble"));
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Off);
    for (const char *part : policeParts) {
        CHECK_EQUAL(stateOf(part), SwitchState::Off);
        CHECK(!isHidden(part));
    }
}

TEST(squareSwitchesAllPoliceTroubleBack) {
    openWanted(0);
    CHECK(rows::choose("Crimes add no stars"));
    CHECK(rows::select("No police trouble"));
    test::press(buttons::square);
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Off);
}

TEST(theOldNamesFindTheNewRows) {
    openWanted(0);
    CHECK_EQUAL(search(menuDefinition.firstPage, "never wanted").items[1].label(), "Lose my stars at once");
    CHECK_EQUAL(search(menuDefinition.firstPage, "police ignore me").items[1].label(), "The police don't see me");
}

TEST(countsNoCrimesUntilItIsOffAgain) {
    openWanted(0);
    CHECK(rows::choose("Crimes add no stars"));
    CHECK_EQUAL(IgnoreCrimes::args[0].u, fake::player.lo);
    CHECK_EQUAL(IgnoreCrimes::args[2].u, 1);
    CHECK_EQUAL(IgnoredByPolice::count, 0);

    /* The game forgets it after each frame. */
    const auto calls = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, calls + 3);
    CHECK(rows::choose("Crimes add no stars"));
    const auto last = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, last);
}

TEST(incognitoHidesThePlayerFromEverybody) {
    openWanted(3);
    CHECK(rows::choose("Incognito mode"));
    CHECK_EQUAL(IgnoredByPeople::args[2].u, 1);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    CHECK_EQUAL(IgnoreCrimes::args[2].u, 1);
    CHECK(Clear::count > 0);

    CHECK(rows::choose("Incognito mode"));
    CHECK_EQUAL(IgnoredByPeople::args[2].u, 0);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 0);
    const auto calls = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, calls);
}

TEST(incognitoSwitchesOffWhatItReplaces) {
    openWanted(0);
    CHECK(rows::choose("NPCs don't see me"));
    CHECK(rows::choose("No police trouble"));
    CHECK(activeRows() ==
          std::vector<std::string>({"NPCs don't see me", policeParts[0], policeParts[1], policeParts[2]}));

    CHECK(rows::choose("Incognito mode"));
    test::frame();
    CHECK(activeRows() == std::vector<std::string>({"Incognito mode"}));
    CHECK(isHidden("NPCs don't see me") && isHidden("No police trouble"));
    for (const char *part : policeParts) {
        CHECK(isHidden(part));
    }
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);

    CHECK(rows::choose("Incognito mode"));
    test::frame();
    CHECK(activeRows().empty());
    CHECK(!isHidden("NPCs don't see me") && !isHidden("No police trouble"));
    CHECK_EQUAL(stateOf("NPCs don't see me"), SwitchState::Off);
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Off);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 0);
}

TEST(incognitoFromTheSettingsSwitchesTheOthersOff) {
    test::start("incognito=1\nunseen_by_people=1\nunseen_by_police=1\ncrimes_add_no_stars=1\nlose_stars=1\n");
    test::frames(3);
    CHECK(activeRows() == std::vector<std::string>({"Incognito mode"}));
    test::openMenu();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("incognito=1\n") != std::string::npos);
    for (const char *name : {"unseen_by_people", "unseen_by_police", "crimes_add_no_stars", "lose_stars"}) {
        CHECK(test::game.saved.find(std::string(name) + "=0\n") != std::string::npos);
    }
}

TEST(whatIncognitoReplacesStaysOffUntilItEnds) {
    test::start("incognito=1\n");
    test::frame();
    const OpenedRow row = openRow(RowPath("police_stealth/no_police_trouble"));
    CHECK(row);
    useItem(*row.item); /* as a hotkey does */
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::On);
    test::frame();
    CHECK_EQUAL(stateOf("No police trouble"), SwitchState::Off);
}

/* --- Other programs --------------------------------------------------------------------------- */

namespace {

struct Answer {
    uint32_t status;
    std::string text;

    [[nodiscard]] bool has(const std::string &part) const { return text.find(part) != std::string::npos; }
};

/* What a program gets for a row of the page. */
Answer ask(ApiBox::Call call, const char *row, bool isOn = false) {
    ApiBox &box = test::game.host.shared->api;
    box.request = {.call = call};
    copyText(box.request.path, "police_stealth");
    copyText(box.request.row, row);
    box.request.kind = ApiBox::Value::Switch;
    box.request.value = isOn ? 1 : 0;
    box.request.number = box.asked + 1;
    box.asked = box.asked + 1;
    test::frame();
    return {.status = box.status, .text = {box.answer, box.length}};
}

} // namespace

TEST(programsSwitchThePoliceTroubleAndItsParts) {
    openWanted(0);
    CHECK(ask(ApiBox::Call::Set, "the_police_don_t_see_me", true).has(R"("value":true)"));
    CHECK(ask(ApiBox::Call::Page, "").has(R"("label":"No police trouble")"));
    CHECK(ask(ApiBox::Call::Page, "").has(R"("value":false,"partial":true)"));
    CHECK(ask(ApiBox::Call::Set, "no_police_trouble", true).has(R"("value":true)"));
    for (const char *part : policeParts) {
        CHECK_EQUAL(stateOf(part), SwitchState::On);
    }
    CHECK(ask(ApiBox::Call::Press, "no_police_trouble").has(R"("value":false)"));
    for (const char *part : policeParts) {
        CHECK_EQUAL(stateOf(part), SwitchState::Off);
    }
}

TEST(programsAreToldThatIncognitoModeReplacesASwitch) {
    openWanted(0);
    CHECK_EQUAL(ask(ApiBox::Call::Set, "incognito_mode", true).status, 200U);
    for (const char *row : {"npcs_don_t_see_me", "no_police_trouble", "the_police_don_t_see_me", "crimes_add_no_stars",
                            "lose_my_stars_at_once"}) {
        const Answer refused = ask(ApiBox::Call::Press, row);
        CHECK_EQUAL(refused.status, 409U);
        CHECK(refused.has(R"("error":"disabled","message":"Turn off \"Incognito mode\" first")"));
        CHECK_EQUAL(ask(ApiBox::Call::Set, row, true).status, 409U);
    }
    CHECK_EQUAL(ask(ApiBox::Call::Press, "incognito_mode").status, 200U);
    CHECK_EQUAL(ask(ApiBox::Call::Set, "npcs_don_t_see_me", true).status, 200U);
}

/* --- Marks on the map ------------------------------------------------------------------------ */

namespace {

constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr uint32_t newMark = 0x501;

uint32_t removedMark;
int32_t mapLockDepth;

/* What the one next to the player does. */
TaskKind task;

/* Next to somebody of this group. */
void openWantedNear(uint64_t group) {
    openWanted(0);
    Group::use();
    Group::result = group;
    AddMark::use();
    AddMark::result = newMark;
    MoveMark::use();
    MoveMark::result = 1;
    removedMark = 0;
    mapLockDepth = 0;
    test::put(addresses::inventoryLock, &mapLockDepth);
    test::put(
        addresses::lockEnter, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&mapLockDepth));
            mapLockDepth++;
        });
    test::put(
        addresses::lockLeave, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&mapLockDepth));
            CHECK(mapLockDepth > 0);
            mapLockDepth--;
        });
    People::use(EntityKind::Person);
    People::set(0, kindField, EntityKind::Person);
    People::set(0, placeField, fake::playerPosition);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].u = 100; });
    test::put(
        menu::addresses::mapMarkRemove, +[](int32_t /*kind*/, uint32_t mark) {
            CHECK_EQUAL(mapLockDepth, 1);
            removedMark = mark;
        });
    test::putRest(needs<mapMarkNeeds>);
    SetGroup::use();
    InCombat::use();
    Stop::use();
    task = {};
    static uint8_t tasks[0x700];
    test::put(menu::addresses::personTasks, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(tasks); });
    test::put(
        menu::addresses::taskFind, +[](uintptr_t /*first*/, uintptr_t /*second*/, TaskKind kind, bool /*inBoth*/) {
            return static_cast<uintptr_t>(kind == task ? 1 : 0);
        });
}

constexpr auto police = static_cast<uint64_t>(PersonGroup::Police);

/* Long enough for the menu to look at the people nearby once. */
constexpr int32_t framesBetween = 10;

void switchOff(const char *label) {
    CHECK(rows::choose(label));
    test::frames(framesBetween);
}

/* Whether the one next to the player was last told to notice nothing. */
bool isUnaware() {
    return IgnoreEvents::count > 0 && IgnoreEvents::args[2].u == 1;
}

} // namespace

TEST(marksThePoliceOnTheMap) {
    openWantedNear(police);
    CHECK(rows::choose("Police on the map"));
    test::frames(8);
    CHECK_EQUAL(AddMark::count, 1);
    CHECK(MoveMark::count > 0);
    CHECK_EQUAL(MoveMark::args[0].u, newMark);
    CHECK_EQUAL(removedMark, 0);

    MoveMark::result = 0; /* the game removed it */
    test::frames(8);
    CHECK(AddMark::count > 1);

    CHECK(rows::choose("Police on the map"));
    CHECK_EQUAL(removedMark, newMark);
    CHECK_EQUAL(mapLockDepth, 0);
}

TEST(marksNobodyElse) {
    openWantedNear(0x1234);
    CHECK(rows::choose("Police on the map"));
    test::frames(8);
    CHECK_EQUAL(AddMark::count, 0);
    CHECK(rows::choose("Police on the map"));
}

TEST(incognitoLeavesNobodyAroundAware) {
    openWantedNear(0x1234);
    CHECK(rows::choose("Incognito mode"));
    test::frames(3 * framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[0].u, People::handle(0).lo);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 1);

    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 2);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 0);
}

TEST(incognitoLeavesFriendsAsTheyAre) {
    openWantedNear(static_cast<uint64_t>(PersonGroup::Player));
    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 0);
    CHECK(rows::choose("Incognito mode"));
}

TEST(peopleNearbyNoticeNothing) {
    using Calm = test::Recorded<menu::natives::angerOff>;
    openWantedNear(0x1234);
    Calm::use();
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 1);
    CHECK(Calm::count > 0);
    CHECK_EQUAL(IgnoredByPeople::count, 0); /* the police would ignore the player as well */
    CHECK_EQUAL(IgnoredByPolice::count, 0);
    CHECK_EQUAL(IgnoreCrimes::count, 0);

    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 2);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 0);
}

TEST(thePoliceStillNoticeThePlayerWhenOthersDoNot) {
    openWantedNear(police);
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(3 * framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 0);

    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 1);
    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 0);
}

TEST(officersNearbyNoticeNothingWhenThePoliceDoNotSeeThePlayer) {
    using Calm = test::Recorded<menu::natives::angerOff>;
    openWantedNear(police);
    Calm::use();
    CHECK(rows::choose("The police don't see me"));
    test::frames(3 * framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[0].u, People::handle(0).lo);
    CHECK(isUnaware());
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    CHECK_EQUAL(Calm::count, 0);

    switchOff("The police don't see me");
    CHECK_EQUAL(IgnoreEvents::count, 2);
    CHECK(!isUnaware());
}

TEST(othersStillNoticeThePlayerWhenThePoliceDoNot) {
    openWantedNear(0x1234);
    CHECK(rows::choose("The police don't see me"));
    test::frames(3 * framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 0);
    switchOff("The police don't see me");
}

TEST(eachSwitchGivesBackOnlyThoseItStandsFor) {
    struct Case {
        uint64_t group;
        const char *own;
        const char *other;
    };
    constexpr Case cases[] = {
        {police, "The police don't see me", "NPCs don't see me"},
        {0x1234, "NPCs don't see me", "The police don't see me"},
    };
    for (const Case &each : cases) {
        openWantedNear(each.group);
        CHECK(rows::choose(each.own));
        CHECK(rows::choose(each.other));
        test::frames(framesBetween);
        CHECK(isUnaware());
        switchOff(each.other);
        CHECK_EQUAL(IgnoreEvents::count, 1);
        switchOff(each.own);
        CHECK(!isUnaware());
    }
}

TEST(endsAFightWithThePlayer) {
    openWantedNear(static_cast<uint64_t>(PersonGroup::HatesPlayer));
    InCombat::result = 1;
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    InCombat::result = 0;
    test::frames(2 * framesBetween);
    CHECK_EQUAL(InCombat::args[0].u, People::handle(0).lo);
    CHECK_EQUAL(InCombat::args[2].u, fake::player.lo);
    CHECK_EQUAL(Stop::count, 1);
    CHECK_EQUAL(Stop::args[0].u, People::handle(0).lo);
    CHECK_EQUAL(SetGroup::args[2].u, static_cast<uint32_t>(PersonGroup::None));
    CHECK(isUnaware());
    switchOff("NPCs don't see me");
}

TEST(endsAFightThatAnOfficerStartsAgain) {
    openWantedNear(police);
    CHECK(rows::choose("The police don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 0);
    CHECK_EQUAL(IgnoreEvents::count, 1);

    InCombat::result = 1;
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 1);
    CHECK_EQUAL(Stop::args[0].u, People::handle(0).lo);
    CHECK(isUnaware());

    InCombat::result = 0;
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 1);
    switchOff("The police don't see me");
    CHECK(!isUnaware());
}

TEST(endsAFlightAlsoOfThoseWhoComeNearLater) {
    constexpr float far = 35.0F; /* metres */
    openWantedNear(0x1234);
    task = TaskKind::Flee;
    Vec3 place = fake::playerPosition;
    place.x += far;
    People::set(0, placeField, place);
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 0);

    People::set(0, placeField, fake::playerPosition);
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 1);
    CHECK(isUnaware());
    switchOff("NPCs don't see me");
}

TEST(leavesPeopleAtWhatTheyDoWhenTheyNeitherFightNorFlee) {
    openWantedNear(0x1234);
    task = TaskKind::ThingToDo;
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK(isUnaware());
    CHECK_EQUAL(Stop::count, 0);
    switchOff("NPCs don't see me");
}

TEST(officersGoOnFightingUntilASwitchForThemIsOn) {
    for (const char *label : {"The police don't see me", "Incognito mode"}) {
        openWantedNear(police);
        InCombat::result = 1;
        CHECK(rows::choose("NPCs don't see me"));
        test::frames(framesBetween);
        CHECK_EQUAL(Stop::count, 0);
        switchOff("NPCs don't see me");

        CHECK(rows::choose(label));
        test::frames(framesBetween);
        CHECK_EQUAL(Stop::count, 1);
        CHECK_EQUAL(SetGroup::count, 0);
        CHECK(isUnaware());
        switchOff(label);
    }
}

TEST(guardsAreCalmedWithEverybodyButThePolice) {
    openWantedNear(0x1234);
    InCombat::result = 1;
    CHECK(rows::choose("The police don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 0);
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 1);
    CHECK(isUnaware());
    switchOff("NPCs don't see me");
    switchOff("The police don't see me");
}

TEST(whoeverFightsThePlayerIsNoFriend) {
    openWantedNear(static_cast<uint64_t>(PersonGroup::Player));
    InCombat::result = 1;
    CHECK(rows::choose("NPCs don't see me"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 1);
    CHECK(isUnaware());
    switchOff("NPCs don't see me");
}

TEST(friendsGoOnWithWhatTheyDo) {
    openWantedNear(static_cast<uint64_t>(PersonGroup::Player));
    task = TaskKind::Flee;
    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(Stop::count, 0);
    CHECK_EQUAL(IgnoreEvents::count, 0);
    switchOff("Incognito mode");
}
