#include "check.hpp"
#include "fake_script.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "animations/clip.hpp"
#include "animations/faces.hpp"

#include <cstring>
#include <set>
#include <string>

/* The Expressions page. */

using namespace ol;

namespace {

using Face = test::Recorded<menu::natives::pedFace>;
using ClearFace = test::Recorded<menu::natives::pedClearFace>;
using FaceClip = test::Recorded<menu::natives::pedFaceClip>;
using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Free = test::Recorded<menu::natives::animationFree>;
using Animate = test::Recorded<menu::natives::pedAnimate>;
using Health = test::Recorded<natives::entityHealth>;

constexpr size_t originField = 0xe8;
constexpr uint32_t angryFace = 0x08322eb1;
constexpr uint32_t reactions = 0x1fab9236;

/* A player in a world where the game runs its scripts. */
class Mirror {
  public:
    Mirror() {
        test::start();
        FakeStreet::use();
        fake::MainScript::use();
        Face::use();
        ClearFace::use();
        FaceClip::use();
        Load::use();
        Loaded::use();
        Free::use();
        Animate::use();
        std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
        test::putRest(needs<nearbyNeeds>);
    }

    static void open() {
        test::openMenu();
        CHECK(rows::choose("Animations"));
        CHECK(rows::choose("Expressions"));
    }

    /* From the page with the groups, and back to it. */
    static void show(const char *group, const char *face) {
        CHECK(rows::choose(group));
        CHECK(rows::choose(face));
        test::press(buttons::circle);
    }
};

} // namespace

TEST(everyFaceHasItsOwnName) {
    std::set<std::string> names;
    std::set<uint64_t> ids;
    CHECK(faceGroups.size() > 0);
    for (const CatalogGroup &group : faceGroups) {
        CHECK(group.entries.size() > 0);
        CHECK(names.insert(group.name).second);
        const bool isOnce = std::string(group.name).starts_with("Once: ");
        for (const CatalogEntry &entry : group.entries) {
            CHECK(ids.insert(entry.id).second);
            CHECK_EQUAL(static_cast<bool>(Clip::of(entry)), isOnce);
            CHECK(Clip::of(entry).name != 0);
        }
    }
    names.clear();
    for (const CatalogGroup &group : faceGroups) {
        for (const CatalogEntry &entry : group.entries) {
            CHECK(names.insert(entry.name).second);
        }
    }
    CHECK(names.size() > 115);
}

TEST(aFaceStaysUntilItIsNormalAgain) {
    const Mirror mirror;
    Mirror::open();
    Mirror::show("Angry (7)", "Angry");
    CHECK_EQUAL(Face::count, 1);
    CHECK_EQUAL(Face::args[0].u, Player::current().handle().lo);
    CHECK_EQUAL(Face::args[2].u, angryFace);
    CHECK_EQUAL(Face::args[3].i, 6);
    test::frames(300);
    CHECK_EQUAL(Face::count, 1);
    CHECK_EQUAL(ClearFace::count, 0);

    Mirror::show("Sad (4)", "Sad");
    CHECK_EQUAL(Face::count, 2);
    CHECK_EQUAL(ClearFace::count, 0);

    CHECK(rows::choose("Normal face"));
    CHECK_EQUAL(ClearFace::count, 1);
    CHECK(rows::choose("Normal face"));
    CHECK_EQUAL(ClearFace::count, 1);
    CHECK_EQUAL(FakeStreet::StopTasks::count, 0); /* the body goes on */
}

TEST(aClipWaitsForItsFileAndGivesItBack) {
    const Mirror mirror;
    Mirror::open();
    Mirror::show("Once: angry (11)", "Flash of anger");
    test::frames(5);
    CHECK(Load::count > 0);
    CHECK_EQUAL(Load::args[0].u, reactions);
    CHECK_EQUAL(FaceClip::count, 0);
    Loaded::result = 1;
    test::frames(5);
    CHECK_EQUAL(FaceClip::count, 1);
    CHECK_EQUAL(FaceClip::args[2].u, textKeyOf("gm_os_angry_03"));
    CHECK_EQUAL(FaceClip::args[3].u, reactions);
    CHECK_EQUAL(Animate::count, 0);
    CHECK_EQUAL(Free::count, 0);
    test::frames(1300);
    CHECK_EQUAL(FaceClip::count, 1);
    CHECK_EQUAL(Free::count, 1);
    CHECK_EQUAL(Free::args[0].u, reactions);
}

TEST(anotherClipTakesThePlaceOfOneThatPlays) {
    const Mirror mirror;
    Mirror::open();
    Mirror::show("Once: angry (11)", "Flash of anger");
    Loaded::result = 1;
    test::frames(5);
    Loaded::result = 0;
    Mirror::show("Once: happy (10)", "Smirk");
    Loaded::result = 1;
    test::frames(5);
    CHECK_EQUAL(FaceClip::count, 2);
    CHECK_EQUAL(FaceClip::args[2].u, textKeyOf("gm_smirk_01"));
    CHECK_EQUAL(Free::count, 0);
    test::frames(1300);
    CHECK_EQUAL(Free::count, 2); /* two files */
}

TEST(aFileOfTheGameIsNotGivenBack) {
    const Mirror mirror;
    Mirror::open();
    Loaded::result = 1;
    Mirror::show("Once: angry (11)", "Flash of anger");
    test::frames(1300);
    CHECK_EQUAL(FaceClip::count, 1);
    CHECK_EQUAL(Free::count, 0);
}

TEST(nothingStaysOnTheFaceWhenTheMenuIsTakenOut) {
    const Mirror mirror;
    Mirror::open();
    Mirror::show("Scared (8)", "Panicked");
    Mirror::show("Once: angry (11)", "Flash of anger");
    Loaded::result = 1;
    test::frames(5);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(3);
    CHECK_EQUAL(ClearFace::count, 1);
    CHECK_EQUAL(Free::count, 1);
}

TEST(theDeadHaveNoFaceOfOurs) {
    const Mirror mirror;
    Mirror::open();
    Mirror::show("Happy (6)", "Happy");
    Health::result = 0;
    test::frames(2);
    CHECK_EQUAL(ClearFace::count, 1);
    Health::result = 100;
    test::frames(200);
    CHECK_EQUAL(Face::count, 1);
}

TEST(theLastCharacterGetsTheirOwnFaceBack) {
    const Mirror mirror;
    static Handle current;
    current = fake::player;
    test::put(
        natives::playerHandle, +[](NativeContext *context) { std::memcpy(context->result, &current, sizeof current); });
    const Person other = FakeStreet::addPerson();
    Mirror::open();
    Mirror::show("Angry (7)", "Angry");
    current = other.handle();
    test::frames(2);
    CHECK_EQUAL(ClearFace::count, 1);
    CHECK_EQUAL(ClearFace::args[0].u, fake::player.lo);
    CHECK_EQUAL(Face::count, 1);
}
