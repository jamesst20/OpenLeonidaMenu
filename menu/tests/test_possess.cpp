#include "check.hpp"
#include "fake_street.hpp"

#include "common/people.hpp"
#include "common/topple.hpp"
#include "recorded.hpp"

#include <cstring>
#include <string>

/* Possess and clone in the Self Menu. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Become = test::Recorded<menu::natives::playerBecome>;
using Attack = Street::Attack;
using Stop = Street::StopTasks;
using Walk = test::Recorded<natives::pedWalkTo>;
using Harm = test::Recorded<natives::entitySetHealth>;
using Move = test::Recorded<natives::entityMove>;

constexpr size_t archetypeField = 0x20;
constexpr uint32_t human = 0xf6a70676;
constexpr uint32_t deer = 1;

/* The start of a model's data, where FakeStreet has the species. */
struct Archetype {
    uint32_t species;
    uint32_t unknown[23];
    uint64_t model;
    uint32_t unknown2[6];
};

Archetype archetypes[4]; /* of the player, and of those on the street */

void setSpecies(int32_t slot, uint32_t kind) {
    archetypes[slot + 1].species = kind;
    Street::Entities::set(slot, archetypeField, static_cast<const Archetype *>(&archetypes[slot + 1]));
}

void setPlayerSpecies(uint32_t kind) {
    const Archetype *const own = archetypes;
    archetypes[0].species = kind;
    std::memcpy(fake::playerObject + archetypeField, &own, sizeof own);
}

Handle body; /* whom the player is */

void beInOwnBody() {
    body = fake::player;
    test::put(
        menu::natives::playerBecome, +[](NativeContext *context) {
            Become::count++;
            Become::args[1] = context->args[1];
            body = {.lo = context->args[1].u, .hi = context->args[2].u};
            context->result[0].u = 1;
        });
    test::put(
        natives::playerHandle, +[](NativeContext *context) {
            context->result[0].u = body.lo;
            context->result[1].u = body.hi;
        });
}

template <typename Fill> void openPage(Fill fill) {
    test::start();
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Become::use();
    beInOwnBody();
    Walk::use();
    Harm::use();
    Move::use();
    test::putRest(needs<nearbyNeeds, natives::entityKeep, Person::healthNeeds, Topple::needs, natives::pedWalkTo>);
    fill();
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Possess and clone"));
}

void pull(int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        test::frame(buttons::r2);
    }
}

void letGo() {
    test::frames(2);
}

} // namespace

TEST(becomesTheNearestAnimal) {
    openPage([] {
        Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
        Street::addPerson(fake::playerPosition + Vec3{.x = 30.0F});
        setSpecies(0, human);
        setSpecies(1, deer);
    });
    CHECK(test::choose("Become the nearest animal"));
    CHECK_EQUAL(Become::count, 1);
    CHECK_EQUAL(Become::args[1].u, Street::person(1).handle().lo);
    CHECK(test::choose("Return to my character"));
    CHECK_EQUAL(Become::count, 2);

    setSpecies(1, human);
    CHECK(test::choose("Become the nearest animal"));
    CHECK_EQUAL(Become::count, 2);
}

TEST(playsAsAnAnimalFromTheModelChanger) {
    openPage([] { test::putRest(needs<outfitNeeds, personNeeds, Entity::removeNeeds, Entity::moveNeeds>); });
    test::press(buttons::circle);
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Model Changer"));
    const CatalogGroup &dogs = peopleGroups[peopleGroup::firstAnimals];
    CHECK(test::choose((std::string(dogs.name) + " (" + std::to_string(dogs.entries.size()) + ")").c_str()));
    test::press(buttons::cross);
    test::frames(10);
    CHECK_EQUAL(Street::next, 1);
    CHECK_EQUAL(Become::count, 1);
    CHECK_EQUAL(Become::args[1].u, Street::person(0).handle().lo);

    test::press(buttons::cross); /* another one, and the first goes away */
    test::frames(10);
    CHECK_EQUAL(Become::count, 2);
    test::frames(40);
    CHECK(Street::isGone(Street::person(0)));
    CHECK(!Street::isGone(Street::person(1)));
    setSpecies(1, deer);

    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::choose("Random model"));
    CHECK(test::game.help.find("You are an animal") != std::string::npos);
    CHECK(test::choose("Back to my character"));
    CHECK_EQUAL(Become::count, 3);
    CHECK_EQUAL(Become::args[1].u, fake::player.lo);
    CHECK_EQUAL(Move::count, 0);
    test::frames(40);
    CHECK(Street::isGone(Street::person(1)));
}

namespace {

using Wear = test::Recorded<natives::pedWear>;

constexpr uint64_t lucia = 0x6b13b6b43f959856;
constexpr uint64_t jason = 0xfbf1dae41545b75d;

void bePlayer(uint64_t model) {
    setPlayerSpecies(human);
    archetypes[0].model = model;
}

void makeHuman(int32_t slot, uint64_t model) {
    setSpecies(slot, human);
    archetypes[slot + 1].model = model;
}

void openModelsAs(uint64_t model) {
    openPage([] { test::putRest(needs<outfitNeeds, personNeeds, Entity::removeNeeds, Entity::moveNeeds>); });
    Wear::use();
    bePlayer(model);
    test::press(buttons::circle);
    CHECK(test::choose("Player Model Menu"));
    test::frames(130);
}

void chooseMainCharacter(const char *name) {
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose(name));
    test::frames(10);
    test::press(buttons::circle);
    test::press(buttons::circle);
}

} // namespace

TEST(knowsTheSexOfAModel) {
    CHECK(sexOf(lucia) == Sex::Female);
    CHECK(sexOf(jason) == Sex::Male);
    CHECK(sexOf(hashOf("s_f_x_aa_hotelstaffcasual_00")) == Sex::Female);
    CHECK(sexOf(hashOf("s_m_x_aa_hotelstaffcasual_00")) == Sex::Male);
    CHECK(sexOf(hashOf("fro_gasme_f_01")) == Sex::Female);
    CHECK(sexOf(hashOf("cs_abel")) == Sex::Unknown);
    CHECK(sexOf(1) == Sex::Unknown);
    /* All others say it. */
    constexpr int32_t firstWithSex = 2;
    for (int32_t group = firstWithSex; group < peopleGroup::firstAnimals; group++) {
        for (const CatalogEntry &entry : peopleGroups[group].entries) {
            CHECK(sexOf(entry.id) != Sex::Unknown);
        }
    }
}

TEST(playsAsAWholePersonOfTheOtherSex) {
    openModelsAs(lucia);
    chooseMainCharacter("Jason Duval");
    CHECK_EQUAL(Become::count, 1);
    CHECK_EQUAL(Become::args[1].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Wear::count, 0);
    makeHuman(0, jason);
    CHECK_EQUAL(Move::count, 0);

    /* Their own body went home, and comes to where the player is now. */
    const Vec3 far = fake::playerPosition + Vec3{.x = 500.0F};
    Street::place(0, far);
    CHECK(test::choose("Back to my character"));
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::args[0].u, fake::player.lo);
    CHECK(Move::argument<Vec3>(2).distance(far) < 3.0F);
    test::frames(200);
    CHECK_EQUAL(Become::count, 2);
    CHECK_EQUAL(Become::args[1].u, fake::player.lo);
    CHECK_EQUAL(Wear::count, 0);
    CHECK(Street::isGone(Street::person(0)));
}

TEST(playsAsAWholePersonWhenTheSexIsUnknown) {
    const CatalogGroup &story = peopleGroups[1];
    CHECK(sexOf(story.entries[0].id) == Sex::Unknown);
    for (const uint64_t own : {lucia, jason}) {
        openModelsAs(own);
        chooseMainCharacter(own == lucia ? "Jason Duval" : "Lucia Caminos");
        CHECK_EQUAL(Become::count, 1);
        makeHuman(0, own == lucia ? jason : lucia);
        test::frames(130);

        /* From one of them to the next, without the own body in between. */
        CHECK(test::choose("Model Changer"));
        CHECK(test::choose((std::string(story.name) + " (" + std::to_string(story.entries.size()) + ")").c_str()));
        test::press(buttons::cross);
        test::frames(130);
        CHECK_EQUAL(Become::count, 2);
        CHECK_EQUAL(Become::args[1].u, Street::person(1).handle().lo);
        CHECK_EQUAL(Wear::count, 0);
        CHECK(Street::isGone(Street::person(0)));
    }
}

TEST(wearsAModelOfTheOwnSexLikeClothes) {
    openModelsAs(jason);
    chooseMainCharacter("Jason Duval");
    CHECK_EQUAL(Become::count, 0);
    CHECK_EQUAL(Wear::count, 1);
}

TEST(returnsBeforeWearingAModelOfTheOwnSex) {
    openModelsAs(lucia);
    chooseMainCharacter("Jason Duval");
    makeHuman(0, jason);
    chooseMainCharacter("Lucia Caminos");
    CHECK_EQUAL(Become::count, 2);
    CHECK_EQUAL(Become::args[1].u, fake::player.lo);
    CHECK_EQUAL(Wear::count, 0);
    test::frames(60);
    CHECK_EQUAL(Wear::count, 1);
    CHECK_EQUAL(Wear::args[0].u, fake::player.lo);
}

TEST(backToMyCharacterLeavesSomebodyWhoWasPossessed) {
    /* Jason plays as another man, and then a save of Lucia is loaded. */
    openModelsAs(jason);
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose(
        ("Pedestrians: Men (" + std::to_string(peopleGroups[peopleGroup::men].entries.size()) + ")").c_str()));
    test::press(buttons::cross);
    test::frames(130);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK_EQUAL(Wear::count, 1);
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    test::frames(5);
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Wear::use();
    bePlayer(lucia);
    test::frames(10);

    Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
    makeHuman(0, jason);
    test::press(buttons::circle);
    CHECK(test::choose("Possess and clone"));
    CHECK(test::choose("Possess nearest ped"));
    CHECK_EQUAL(Become::count, 1);
    test::frames(10);
    test::press(buttons::circle);
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Back to my character"));
    CHECK_EQUAL(Become::count, 2);
    CHECK_EQUAL(Become::args[1].u, fake::player.lo);
    CHECK_EQUAL(Move::count, 0);
    test::frames(200);
    CHECK_EQUAL(Wear::count, 0);
}

namespace {

bool isWalking;
float walked;

/* As Lucia again, after Jason. She walks when `isWalking`. */
void comeBack() {
    isWalking = false;
    walked = 0.0F;
    openModelsAs(lucia);
    chooseMainCharacter("Jason Duval");
    makeHuman(0, jason);
    Stop::use();
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            const Vec3 place = fake::playerPosition + Vec3{.x = walked};
            std::memcpy(context->result, &place, sizeof place);
        });
    CHECK(test::choose("Back to my character"));
    CHECK_EQUAL(Become::count, 2);
}

void walk(int32_t frames) {
    constexpr float step = 0.05F;
    for (int32_t i = 0; i < frames; i++) {
        walked += isWalking ? step : 0.0F;
        test::frame();
    }
}

} // namespace

TEST(ownBodyStopsGoingHome) {
    comeBack();
    walk(20);
    CHECK_EQUAL(Stop::count, 0);

    /* They go on a moment after the player is back. */
    isWalking = true;
    walk(30);
    CHECK(Stop::count > 0);
    CHECK_EQUAL(Stop::args[0].u, fake::player.lo);
    isWalking = false;
    walk(15);
    const int32_t before = Stop::count;
    walk(30);
    CHECK_EQUAL(Stop::count, before);

    /* Later it is something else, such as a scene. */
    walk(100);
    isWalking = true;
    walk(100);
    CHECK_EQUAL(Stop::count, before);
}

TEST(ownBodyGoesWhereThePlayerWants) {
    comeBack();
    isWalking = true;
    test::game.leftStick = {.x = 0, .y = -100};
    walk(200);
    CHECK_EQUAL(Stop::count, 1);
    test::game.leftStick = {};
}

TEST(attacksWhoIsInFrontOfAnAnimal) {
    openPage([] {
        Street::addPerson(fake::playerPosition - (Player::current().forward() * 2.0F));
        Street::addPerson(fake::playerPosition + (Player::current().forward() * 5.0F));
        setSpecies(0, human);
        setSpecies(1, human);
    });
    setPlayerSpecies(human);
    CHECK(test::choose("Attack with R2 as an animal"));
    pull(5);
    CHECK_EQUAL(Attack::count, 0);
    letGo();

    setPlayerSpecies(deer);
    pull(40);
    CHECK_EQUAL(Walk::count, 2);
    CHECK_EQUAL(Walk::args[0].u, Player::current().handle().lo);
    CHECK_EQUAL(Attack::count, 0);

    Street::place(1, fake::playerPosition + Vec3{.x = 1.0F});
    pull(30);
    CHECK_EQUAL(Attack::count, 1);
    CHECK_EQUAL(Attack::args[2].u, Street::person(1).handle().lo);
    CHECK_EQUAL(Harm::count, 0);
    pull(30);
    CHECK_EQUAL(Harm::count, 1);
    CHECK_EQUAL(Harm::args[0].u, Street::person(1).handle().lo);
    CHECK_EQUAL(Harm::args[2].u, 60);
    CHECK_EQUAL(Stop::count, 0);
    letGo();
    CHECK_EQUAL(Stop::count, 1);

    CHECK(test::choose("Attack with R2 as an animal"));
    pull(30);
    CHECK_EQUAL(Walk::count, 2);
    letGo();
}

TEST(theNextBuildFindsThePlayerInTheirOwnBody) {
    openModelsAs(lucia);
    chooseMainCharacter("Jason Duval");
    makeHuman(0, jason);
    CHECK_EQUAL(Become::count, 1);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(400);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(Become::count, 2);
    CHECK_EQUAL(Become::args[1].u, fake::player.lo);
    CHECK(Street::isGone(Street::person(0)));
}
