#include "check.hpp"
#include "common/fight.hpp"
#include "common/people.hpp"
#include "fake_missions.hpp"
#include "fake_street.hpp"
#include "misc/nearby_pages.hpp"
#include "recorded.hpp"
#include "rows.hpp"

/* Calling the police on people nearby. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Group = test::Recorded<menu::natives::pedGroup>;
using SetGroup = test::Recorded<natives::pedSetGroup>;
using Seen = test::Recorded<menu::natives::policeCaseSeen>;
using Case = test::Recorded<menu::natives::policeCaseOpen>;
using Active = test::Recorded<menu::natives::policeActive>;
using Level = test::Recorded<natives::wantedLevel>;
using Set = test::Recorded<natives::wantedSet>;
using Max = test::Recorded<natives::wantedMax>;
using EndChase = test::Recorded<natives::wantedEndChase>;
using Forget = test::Recorded<natives::wantedForgetCrimes>;
using Health = test::Recorded<natives::entityHealth>;

constexpr const char *callThem = "Call the police on them";
constexpr const char *sendAway = "Send the police away";
constexpr uint64_t strangers = 0x1234;
constexpr uint64_t noCase = 0xffffffff;

struct Report {
    int32_t count;
    uint32_t crime;
    Vec3 place;
    Handle suspect;
};

Report report;

void takeReport(NativeContext *context) {
    const auto *const record = reinterpret_cast<const uint8_t *>(context->args[0].u);
    report.count++;
    __builtin_memcpy(&report.crime, record + 0x28, sizeof report.crime);
    __builtin_memcpy(&report.place, record + 0x18, sizeof report.place);
    __builtin_memcpy(&report.suspect, record + 0x2c, sizeof report.suspect);
}

/* With this many people on the street, one metre from each other. */
void start(int32_t people) {
    test::start();
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Group::use();
    Group::result = strangers;
    SetGroup::use();
    Seen::use();
    Case::use();
    Case::result = 3;
    Active::use();
    Level::use();
    Set::use();
    Max::use();
    Max::result = 5;
    EndChase::use();
    Forget::use();
    report = {};
    test::put(menu::natives::crimeReport, takeReport);
    test::putRest(needs<Player::wantedNeeds, nearbyNeeds, menu::natives::screenPosition, menu::natives::drawBar,
                        menu::addresses::entityAttachment, menu::natives::pedIgnoreEvents, natives::cameraPosition,
                        addresses::cameraForward>);
    for (int32_t i = 0; i < people; i++) {
        Street::addPerson(fake::playerPosition + Vec3{.x = 2.0F + static_cast<float>(i)});
    }
}

void openPage() {
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("What I look at"));
    CHECK(rows::choose("People near me"));
}

void useOnAll() {
    CHECK(rows::select("Use on"));
    test::press(buttons::padRight);
}

/* The choice stays for the next test. */
void useOnMarked() {
    CHECK(rows::select("Use on"));
    test::press(buttons::padLeft);
}

} // namespace

TEST(policeComeForSomebodyElse) {
    start(1);
    const FakeMissions missions;
    openPage();
    CHECK(!test::shows(sendAway));
    CHECK(rows::choose(callThem));
    test::frame();
    const Person suspect = Street::person(0);
    CHECK_EQUAL(report.count, 1);
    CHECK_EQUAL(report.crime, 0x98f908dbU);
    CHECK_EQUAL(report.suspect.lo, suspect.handle().lo);
    CHECK(report.place.distance(suspect.position()) < 0.01F);
    CHECK_EQUAL(Case::args[0].u, suspect.handle().lo);
    CHECK_EQUAL(Set::count, 1);
    CHECK_EQUAL(Set::args[0].u, suspect.handle().lo);
    CHECK_EQUAL(Set::args[2].i, 2);
    CHECK_EQUAL(Seen::args[0].i, 3);
    CHECK(test::shows("The police are on their way."));

    /* The police hear again where they are, until the chase is over. */
    Level::result = 2;
    test::frames(120);
    CHECK(Seen::count > 1);
    CHECK(test::shows(sendAway));
    CHECK_EQUAL(SetGroup::count, 0);
    Level::result = 0;
    test::frames(60);
    CHECK_EQUAL(SetGroup::count, 1);
    CHECK_EQUAL(static_cast<uint32_t>(SetGroup::args[2].u), strangers);
    CHECK(!test::shows(sendAway));
    CHECK_EQUAL(EndChase::count, 0);
}

TEST(policeStopCaringAboutTheDead) {
    start(1);
    const FakeMissions missions;
    openPage();
    CHECK(rows::choose(callThem));
    Level::result = 2;
    test::frames(10);
    CHECK(test::shows(sendAway));
    Health::result = 0;
    test::frames(2);
    CHECK(!test::shows(sendAway));
    CHECK_EQUAL(SetGroup::count, 0);
}

TEST(policeForgetWhoIsGone) {
    start(1);
    const FakeMissions missions;
    openPage();
    CHECK(rows::choose(callThem));
    Level::result = 2;
    test::frames(10);
    Street::person(0).remove();
    test::frames(2);
    CHECK(!test::shows(sendAway));
    CHECK_EQUAL(SetGroup::count, 0);
}

TEST(policeComeForSixAtMost) {
    start(8);
    const FakeMissions missions;
    openPage();
    useOnAll();
    CHECK(rows::choose(callThem));
    test::frames(2);
    CHECK_EQUAL(report.count, 6);
    CHECK_EQUAL(Set::count, 6);
    CHECK(rows::choose(callThem));
    CHECK_EQUAL(report.count, 6);
    useOnMarked();
}

TEST(policeCanBeSentAway) {
    start(2);
    const FakeMissions missions;
    openPage();
    useOnAll();
    CHECK(rows::choose(callThem));
    Level::result = 2;
    test::frames(10);
    Set::use();
    CHECK(rows::choose(sendAway));
    CHECK_EQUAL(EndChase::count, 2);
    CHECK_EQUAL(Forget::count, 2);
    CHECK_EQUAL(SetGroup::count, 2);
    CHECK_EQUAL(Set::count, 0); /* setting it to 0 would end the player's chase too */
    test::frames(120);
    CHECK(!test::shows(sendAway));
    useOnMarked();
}

TEST(policeGoWhenTheMenuIsReloaded) {
    start(1);
    const FakeMissions missions;
    openPage();
    CHECK(rows::choose(callThem));
    Level::result = 2;
    test::frames(10);
    CHECK(nearbyPeopleFeature.stop());
    CHECK_EQUAL(EndChase::count, 1);
    CHECK_EQUAL(SetGroup::count, 1);
}

TEST(policeSayWhenTheyCannotCome) {
    start(1);
    const FakeMissions missions;
    openPage();
    Case::result = noCase;
    CHECK(rows::choose(callThem));
    test::frames(40);
    CHECK(test::shows("The police cannot come here now."));
    CHECK_EQUAL(Set::count, 0);
    CHECK_EQUAL(Forget::count, 1);
    CHECK_EQUAL(SetGroup::count, 1);
    CHECK(!test::shows(sendAway));
}

TEST(policeRefuseSomePeople) {
    start(1);
    const FakeMissions missions;
    openPage();
    Group::result = static_cast<uint32_t>(PersonGroup::Player);
    CHECK(rows::choose(callThem));
    CHECK(test::shows("They are on your side."));
    Group::result = static_cast<uint32_t>(PersonGroup::Police);
    CHECK(rows::choose(callThem));
    CHECK(test::shows("They are officers themselves."));
    Group::result = strangers;
    Max::result = 0;
    CHECK(rows::choose(callThem));
    CHECK(test::shows("Set \"Max wanted level\" above 0 first."));
    CHECK_EQUAL(report.count, 0);
    Max::result = 1;
    CHECK(rows::choose(callThem));
    test::frame();
    CHECK_EQUAL(Set::args[2].i, 1); /* or the game would raise its limit */
}

TEST(policeStayAwayFromMissions) {
    start(1);
    FakeMissions missions;
    const uint32_t mission = missions.add("Mission", FakeMissions::story, FakeMissions::open);
    missions.setState(mission, 1);
    openPage();
    CHECK(rows::choose(callThem));
    CHECK(test::shows("Not during a mission."));
    CHECK_EQUAL(report.count, 0);
}

TEST(knowsWhomTheStoryNeeds) {
    CHECK(isFromStory(peopleGroups[0].entries[0].id));
    CHECK(isFromStory(peopleGroups[1].entries[0].id));
    CHECK(isFromStory(peopleGroups[peopleGroup::firstMissions].entries[0].id));
    CHECK(!isFromStory(peopleGroups[peopleGroup::men].entries[0].id));
    CHECK(!isFromStory(peopleGroups[peopleGroup::gangs].entries[0].id));
    CHECK(isOfficer(peopleGroups[peopleGroup::police].entries[0].id));
    CHECK(!isOfficer(peopleGroups[peopleGroup::men].entries[0].id));
    CHECK(isYoung(hashOf("cs_tomas_kid")));
}
