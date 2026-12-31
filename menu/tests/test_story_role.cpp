#include "check.hpp"
#include "fake_missions.hpp"
#include "fake_part_list.hpp"
#include "fake_pause_menu.hpp"
#include "fake_story.hpp"
#include "fake_wardrobe.hpp"
#include "rows.hpp"

#include "common/parts.hpp"
#include "core/code_hook_box.hpp"
#include "core/host.hpp"
#include "recorded.hpp"
#include "self/body_dresser.hpp"
#include "self/model.hpp"
#include "self/self.hpp"
#include "self/story_role.hpp"

/* The game makes Jason or Lucia anew as whoever the player chose, so that missions start. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Story = FakeStory;

constexpr uint64_t luciaModel = 0x6b13b6b43f959856;

alignas(8) uint8_t archetype[0x80];
Handle body; /* whom the player is */
bool hasControl;

/* The player is Lucia, the first one on the street. */
void openPage(const char *settings = nullptr, uint64_t model = luciaModel) {
    constexpr uint32_t human = 0xf6a70676;
    constexpr size_t archetypeField = 0x20;
    constexpr size_t modelField = 0x60;
    test::start(settings);
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Street::addPerson();
    std::memcpy(archetype, &human, sizeof human);
    std::memcpy(archetype + modelField, &model, sizeof model);
    Street::Entities::set(0, archetypeField, static_cast<const uint8_t *>(archetype));
    Story::use(0);
    body = Street::person(0).handle();
    hasControl = true;
    test::put(
        menu::natives::playerHasControl, +[](NativeContext *context) { context->result[0].u = hasControl ? 1 : 0; });
    test::put(
        menu::natives::playerBecome, +[](NativeContext *context) {
            body = {.lo = context->args[1].u, .hi = context->args[2].u};
            context->result[0].u = 1;
        });
    test::put(
        natives::playerHandle, +[](NativeContext *context) {
            context->result[0].u = body.lo;
            context->result[1].u = body.hi;
        });
    test::putRest(needs<BodyDresser::needs, personNeeds, Entity::removeNeeds, Entity::moveNeeds>);
    test::putRest(needs<modelInfoNeeds>);
    test::putRest(playAsWholeNeeds);
    test::openMenu();
    CHECK(rows::choose("Clothes & looks"));
    test::frames(130);
    CHECK(rows::choose("Be somebody else"));
}

void becomeJason() {
    constexpr auto otherModel = static_cast<VehicleModel>(0x1234);
    Street::useModel(otherModel); /* of everybody but Lucia */
    CHECK(rows::choose("Choose a character"));
    CHECK(rows::choose("Main Characters (2)"));
    CHECK(rows::choose("Jason Duval"));
    test::frames(10);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK_EQUAL(body.lo, Street::person(1).handle().lo);
}

} // namespace

/* The game made the body of Lucia anew, as the next one on the street. */
void makeBodyAnew(int32_t oldSlot) {
    Story::remove(oldSlot);
    Street::addPerson();
    Story::makeBody(Street::next - 1);
    test::frames(80);
}

TEST(theGameMakesTheCharacterAnewUntilItIsPutBack) {
    openPage();
    becomeJason();
    const StoryCharacter lucia = StoryCharacter::named(Story::lucia);
    const uint64_t model = Player::current().model();
    test::frames(80);
    CHECK(Street::isGone(Street::person(0)));
    CHECK_EQUAL(lucia.source().model, model);
    CHECK(!Story::usesUsualModel());
    makeBodyAnew(0);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    CHECK_EQUAL(Story::body(), 2);
    CHECK(!isPlayingAsWhole());

    CHECK(rows::choose("Back to my character"));
    test::frames(60);
    CHECK_EQUAL(body.lo, Street::person(3).handle().lo); /* somebody else meanwhile */
    CHECK_EQUAL(lucia.source().model, 0);
    CHECK_EQUAL(lucia.source().set, Story::usualSet);
    CHECK(Story::usesUsualModel());
    makeBodyAnew(2);
    CHECK_EQUAL(body.lo, Street::person(4).handle().lo);
    CHECK_EQUAL(Story::body(), 4);
}

/* What Lucia wears, what comes with the models, and what a new body has. */
constexpr uint32_t blouse = 0x101;
constexpr uint32_t jeans = 0x102;
constexpr uint32_t shortHair = 0x103;
constexpr uint32_t gown = 0x201;
constexpr uint32_t usualHair = 0x203;
constexpr uint32_t shirt = 0x301;
constexpr uint32_t shorts = 0x302;
constexpr uint32_t savedShirt = 0x303;
constexpr uint32_t savedShorts = 0x304;
constexpr uint32_t briefs = 0x401;
constexpr uint32_t otherHair = 0x403;

using Ids = std::vector<uint32_t>;

const Ids ownClothes = {blouse, jeans, shortHair};
const Ids otherClothes = {shirt, shorts};
const Ids bare = {briefs, otherHair};

class Wardrobe : public test::FakeWardrobe {
  public:
    Wardrobe() {
        sell(blouse, ClothesSlot::Shirts, women);
        sell(jeans, ClothesSlot::Trousers, women);
        sell(gown, ClothesSlot::Dresses, women);
        sell(shirt, ClothesSlot::TShirts, men);
        sell(shorts, ClothesSlot::Shorts, men);
        sell(savedShirt, ClothesSlot::TShirts, men);
        sell(savedShorts, ClothesSlot::Shorts, men);
        sell(briefs, ClothesSlot::BaseBottoms);
        for (const uint32_t hair : {shortHair, usualHair, otherHair}) {
            sell(hair, ClothesSlot::Hair, 0, test::FakeWardrobe::body);
        }
        setOutfitOf(luciaModel, {gown, usualHair});
        setOutfitOf(Player::current().model(), otherClothes);
        Street::findOutfit(Player::current().model(), 0); /* so that the street has the model */
        wear(Street::person(0), ownClothes);
        wear(Street::person(1), otherClothes);
    }

    /* The next one on the street is the new body, in its underwear. */
    void makeBare(int32_t oldSlot, bool isLucia) {
        Story::remove(oldSlot);
        Street::addPerson();
        const int32_t slot = Street::next - 1;
        if (isLucia) {
            Street::Entities::set(slot, 0x20, static_cast<const uint8_t *>(archetype));
        }
        wear(Street::person(slot), bare);
        Story::makeBody(slot);
    }
};

TEST(theNewBodyIsDressedBeforeThePlayerGetsIt) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    wardrobe.makeBare(0, false);
    for (int32_t i = 0; i < 200 && body.lo != Street::person(2).handle().lo; i++) {
        test::frames(1);
    }
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    CHECK(wardrobe.worn(Street::person(2)) == otherClothes);
    test::frames(300);

    CHECK(rows::choose("Back to my character"));
    test::frames(60);
    wardrobe.makeBare(2, true);
    for (int32_t i = 0; i < 300 && body.lo != Street::person(4).handle().lo; i++) {
        test::frames(1);
    }
    CHECK_EQUAL(body.lo, Street::person(4).handle().lo);
    CHECK(wardrobe.worn(Street::person(4)) == ownClothes); /* the pieces from before, with the hair */
    CHECK_EQUAL(wardrobe.drafts, 0);
}

TEST(theClothesGoOnAgainWhenTheGameTakesThemOff) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    wardrobe.makeBare(0, false);
    test::frames(130);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    wardrobe.wear(Street::person(2), bare);
    test::frames(120);
    CHECK(wardrobe.worn(Street::person(2)) == otherClothes);
}

TEST(theClothesOfASceneStayOn) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    wardrobe.makeBare(0, false);
    test::frames(130);
    hasControl = false;
    test::frames(1);
    wardrobe.wear(Street::person(2), bare);
    test::frames(200);
    CHECK(wardrobe.worn(Street::person(2)) == bare);
}

TEST(aBodyThatComesLateIsDressedToo) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    Story::remove(0);
    test::frames(950);
    CHECK_EQUAL(body.lo, Street::person(1).handle().lo);
    Street::addPerson();
    Street::Entities::set(2, 0x20, static_cast<const uint8_t *>(archetype));
    wardrobe.wear(Street::person(2), bare);
    Story::makeBody(2);
    test::frames(200);
    CHECK(wardrobe.worn(Street::person(2)) == ownClothes);
    CHECK(rows::choose("Back to my character"));
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
}

/* The armour of everybody on the street, and their health. */
class Bodies {
  public:
    static void use() {
        for (int32_t i = 0; i < Street::size; i++) {
            plates_[i] = {};
            plates_[i].left = 0.0F;
            plates_[i].most = 50.0F;
            parts_[i] = {.unknown = {}, .plates = &plates_[i]};
            health_[i] = most;
        }
        test::put(menu::addresses::personPlates, +[](uint32_t id) { return reinterpret_cast<uintptr_t>(&parts_[id]); });
        test::put(
            natives::pedSetArmour, +[](NativeContext *context) {
                if (context->args[3].u == 0) {
                    plates_[slotOf(context)].left = context->args[2].f;
                }
            });
        test::put(natives::pedMaxHealth, +[](NativeContext *context) { context->result[0].u = most; });
        test::put(
            natives::entityHealth, +[](NativeContext *context) { context->result[0].u = health_[slotOf(context)]; });
        test::put(
            natives::entitySetHealth,
            +[](NativeContext *context) { health_[slotOf(context)] = static_cast<uint32_t>(context->args[2].u); });
    }

    static void set(int32_t slot, uint32_t health, float armour) {
        health_[slot] = health;
        plates_[slot].left = armour;
    }

    static uint32_t health(int32_t slot) { return health_[slot]; }
    static float armour(int32_t slot) { return plates_[slot].left; }

  private:
    static constexpr uint32_t most = 200;

    struct Plates {
        uint8_t unknown[0x188];
        float left;
        float most;
        uint8_t others[0x100];
    };
    struct Part {
        uint8_t unknown[0x20];
        const Plates *plates;
    };

    static size_t slotOf(const NativeContext *context) { return context->args[0].u - Street::person(0).handle().lo; }

    static inline Plates plates_[Street::size];
    static inline Part parts_[Street::size];
    static inline uint32_t health_[Street::size];
};

TEST(theNewBodyHasTheHealthAndTheArmourFromBefore) {
    openPage();
    becomeJason();
    Bodies::use();
    Bodies::set(0, 120, 30.0F);
    test::frames(80);
    makeBodyAnew(0);
    test::frames(300);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    CHECK_EQUAL(Bodies::health(2), 120);
    CHECK_EQUAL(Bodies::armour(2), 30.0F);
}

TEST(aMissingBodyIsAskedForOnce) {
    openPage();
    becomeJason();
    test::frames(80);
    Story::remove(0);
    test::frames(10);
    CHECK_EQUAL(Story::asked, 0);
    test::frames(100);
    CHECK_EQUAL(Story::asked, 1);
    test::frames(900);
    CHECK_EQUAL(Story::asked, 1);
    CHECK_EQUAL(body.lo, Street::person(1).handle().lo);
    CHECK(Story::usesUsualModel()); /* the game may still make the usual one */
}

TEST(theSavedLookOfAnotherModelComesOffAgain) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    wardrobe.makeBare(0, false);
    test::frames(130);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    wardrobe.wear(Street::person(2), {savedShirt, savedShorts});
    test::frames(120);
    CHECK(wardrobe.worn(Street::person(2)) == otherClothes);
}

TEST(theOwnLookOfTheModelComesBackAfterAMission) {
    openPage();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    Story::remove(0);
    Street::addPerson();
    const Person made = Street::person(2);
    wardrobe.wear(made, ownClothes);
    Story::makeBody(2);
    test::frames(500);
    CHECK_EQUAL(body.lo, made.handle().lo);
    CHECK(wardrobe.worn(made) == otherClothes);
    wardrobe.wear(made, ownClothes);
    test::frames(120);
    CHECK(wardrobe.worn(made) == otherClothes);
    wardrobe.wear(made, {shirt, jeans});
    test::frames(120);
    CHECK(wardrobe.worn(made) == Ids({jeans, shirt})); /* what a mission or the player chose stays */
    test::frames(120);
    for (int32_t i = 0; i < 6; i++) {
        wardrobe.wear(made, {shirt, shortHair}); /* the game puts the look back in parts */
        test::frames(300);
    }
    CHECK(wardrobe.worn(made) == Ids({jeans, shirt}));
}

/* What belongs to the body of everybody on the street. */
class BodyParts {
  public:
    static inline bool hasHead;

    static void use() {
        hasHead = true;
        test::put(
            menu::natives::partListOpen, +[](NativeContext *context) {
                list_ = {};
                list_.entries = entries_;
                context->result[0].u = 0x10000U;
            });
        test::put(menu::natives::partListClose, +[](NativeContext * /*context*/) { list_ = {}; });
        test::put(
            menu::natives::partListCopyBody, +[](NativeContext *context) {
                entries_[0].part = 0x70;
                entries_[1].part = 0x71;
                list_.count = hasHead ? 2 : 1;
                context->result[0].u = 1;
            });
        test::put(menu::addresses::partLists, &list_);
        test::putRest(needs<partListNeeds>);
    }

  private:
    static inline PartListData list_;
    static inline PartListData::Entry entries_[PartListData::most];
};

TEST(aLookWithoutTheHeadOfTheModelIsNotKept) {
    openPage();
    BodyParts::use();
    becomeJason();
    Wardrobe wardrobe;
    test::frames(80);
    wardrobe.makeBare(0, false);
    test::frames(500);
    const Person made = Street::person(2);
    CHECK(wardrobe.worn(made) == otherClothes);
    BodyParts::hasHead = false;
    wardrobe.wear(made, {shirt, jeans});
    test::frames(130);
    BodyParts::hasHead = true;
    test::frames(200);
    CHECK(wardrobe.worn(made) == otherClothes);
}

LeaveBox &leaving() {
    return test::game.host.shared->leave;
}

TEST(theMenuLeavesOnceTheUsualBodyIsThere) {
    openPage();
    becomeJason();
    test::frames(80);
    makeBodyAnew(0);
    test::frames(300);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);

    leaving().isAsked = 1;
    test::frames(120);
    CHECK(leaving().stage == LeaveBox::Stage::Leaving);
    CHECK(Street::isGone(Street::person(2)));
    CHECK(Story::usesUsualModel());
    makeBodyAnew(2);
    CHECK_EQUAL(body.lo, Street::person(4).handle().lo);
    CHECK_EQUAL(Story::body(), 4);
    CHECK_EQUAL(StoryCharacter::named(Story::lucia).source().set, Story::usualSet);
    test::frames(350);
    CHECK(leaving().stage == LeaveBox::Stage::Gone);
}

TEST(theMenuLeavesInTimeWithoutTheUsualBody) {
    openPage();
    becomeJason();
    test::frames(80);
    makeBodyAnew(0);
    test::frames(300);
    leaving().isAsked = 1;
    test::frames(120);
    Story::remove(2);
    test::frames(500);
    CHECK(leaving().stage == LeaveBox::Stage::Leaving);
    test::frames(600);
    CHECK(leaving().stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(StoryCharacter::named(Story::lucia).source().set, Story::usualSet);
    CHECK(Story::usesUsualModel());
}

TEST(aBodyThatAMenuFromBeforeLeftIsPutBack) {
    constexpr uint64_t otherModel = 0x1234;
    openPage("story_models=00000000018Q\n", otherModel);
    test::frames(60);
    CHECK(Street::isGone(Street::person(0)));
    std::memcpy(archetype + 0x60, &luciaModel, sizeof luciaModel);
    makeBodyAnew(0);
    test::frames(300);
    CHECK_EQUAL(Story::body(), 2);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
    CHECK(!hasRole());
}

TEST(anotherModelOfTheStoryStays) {
    constexpr uint64_t otherModel = 0x1234;
    openPage(nullptr, otherModel);
    test::frames(300);
    CHECK(!Street::isGone(Street::person(0)));
    CHECK_EQUAL(Story::body(), 0);
}

/* The player is somebody else, also for the story. */
void becomeJasonForGood() {
    becomeJason();
    test::frames(80);
    makeBodyAnew(0);
    test::frames(300);
    CHECK(hasRole());
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
}

TEST(duringAMissionTheOwnBodyStays) {
    openPage();
    FakeMissions missions;
    FakePauseMenu mission;
    mission.offer(false, false, false, true);
    becomeJason();
    test::frames(200);
    CHECK(!Street::isGone(Street::person(0)));
    CHECK(!hasRole());
    mission.end();
    test::frames(80);
    CHECK(Street::isGone(Street::person(0)));
}

TEST(thePlayerKeepsTheRoleUntilTheMissionIsOver) {
    openPage();
    FakeMissions missions;
    FakePauseMenu mission;
    becomeJasonForGood();
    mission.offer(false, false, false, true);
    CHECK(rows::choose("Back to my character"));
    CHECK_EQUAL(test::game.message, "Finish or quit the mission first.");
    test::frames(100);
    CHECK_EQUAL(body.lo, Street::person(2).handle().lo);
}

TEST(aLoadGivesThePlayerTheirOwnCharacterBack) {
    openPage();
    becomeJasonForGood();
    Story::load();
    test::frames(400);
    CHECK(!hasRole());
    CHECK_EQUAL(StoryCharacter::named(Story::lucia).source().model, 0);
}

TEST(theOwnBodyStaysWhenMissionsAreNotPlayedAsThem) {
    openPage("play_missions_as_them=0\n");
    becomeJason();
    test::frames(300);
    CHECK(!Street::isGone(Street::person(0)));
    CHECK(isPlayingAsWhole());
}

TEST(theUsualBodyComesBackWhenTheSwitchForBodiesGoesOff) {
    openPage();
    CHECK(rows::choose("Swap the whole body"));
    becomeJasonForGood();
    CHECK(rows::choose("Swap the whole body"));
    test::frames(120);
    CHECK(Street::isGone(Street::person(2)));
    makeBodyAnew(2);
    CHECK_EQUAL(Story::body(), 4);
}

TEST(theStoryKnowsWhoseBodyItIs) {
    openPage();
    becomeJasonForGood();
    CHECK(Street::person(2).model() != luciaModel);
    CHECK_EQUAL(storyModelOf(Street::person(2)), luciaModel);
    CHECK_EQUAL(characterModel(), luciaModel);
}
