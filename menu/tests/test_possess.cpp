#include "check.hpp"
#include "fake_street.hpp"
#include "fake_wardrobe.hpp"
#include "rows.hpp"

#include "common/people.hpp"
#include "common/topple.hpp"
#include "recorded.hpp"
#include "settings/settings.hpp"

#include <cstring>
#include <set>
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
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Be somebody else"));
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
    CHECK(rows::choose("Possess the nearest animal"));
    CHECK_EQUAL(Become::count, 1);
    CHECK_EQUAL(Become::args[1].u, Street::person(1).handle().lo);
    CHECK(rows::choose("Return to my character"));
    CHECK_EQUAL(Become::count, 2);

    setSpecies(1, human);
    CHECK(rows::choose("Possess the nearest animal"));
    CHECK_EQUAL(Become::count, 2);
}

TEST(playsAsAnAnimalFromTheModelChanger) {
    openPage([] { test::putRest(needs<outfitNeeds, personNeeds, Entity::removeNeeds, Entity::moveNeeds>); });
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Clothes & looks"));
    CHECK(rows::choose("Choose a character"));
    const CatalogGroup &dogs = peopleGroups[peopleGroup::firstAnimals];
    CHECK(rows::choose((std::string(dogs.name) + " (" + std::to_string(dogs.entries.size()) + ")").c_str()));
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
    CHECK(rows::choose("Random character"));
    CHECK(test::game.message.find("You are an animal") != std::string::npos);
    CHECK(rows::choose("Back to my character"));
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
    test::press(buttons::circle);
    CHECK(rows::choose("Clothes & looks"));
    test::frames(130);
}

void chooseMainCharacter(const char *name) {
    CHECK(rows::choose("Choose a character"));
    CHECK(rows::choose("Main Characters (2)"));
    CHECK(rows::choose(name));
    test::frames(10);
    test::press(buttons::circle);
    test::press(buttons::circle);
}

} // namespace

TEST(charactersUsedLastStandOnTop) {
    openModelsAs(jason);
    chooseMainCharacter("Lucia Caminos");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("last_characters=") != std::string::npos);
    CHECK(test::game.saved.find("last_characters=\n") == std::string::npos);
    test::openMenu();
    CHECK(rows::choose("Choose a character"));
    CHECK(test::shows(">Last used<"));
    CHECK(rows::select("Lucia Caminos"));
}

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
    CHECK(rows::choose("Back to my character"));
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
        CHECK(rows::choose("Choose a character"));
        CHECK(rows::choose((std::string(story.name) + " (" + std::to_string(story.entries.size()) + ")").c_str()));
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
    CHECK(rows::choose("Choose a character"));
    CHECK(rows::choose(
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
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Be somebody else"));
    CHECK(rows::choose("Possess the nearest person"));
    CHECK_EQUAL(Become::count, 1);
    test::frames(10);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Clothes & looks"));
    CHECK(rows::choose("Back to my character"));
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
    CHECK(rows::choose("Back to my character"));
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
    CHECK(rows::choose("Attack as an animal"));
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

    CHECK(rows::choose("Attack as an animal"));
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

/* --- Whole people instead of clothes --------------------------------------------------------- */

namespace {

using Loaded = test::Recorded<natives::modelLoaded>;
using Revive = test::Recorded<natives::pedResurrect>;

constexpr uint64_t abel = 0xf9b2513afa3db54c;

std::set<uint64_t> dead; /* by handle */

uint64_t firstMan() {
    return peopleGroups[peopleGroup::men].entries[0].id;
}

std::string titleOf(int32_t group) {
    return std::string(peopleGroups[group].name) + " (" + std::to_string(peopleGroups[group].entries.size()) + ")";
}

/* From the page for the models, and back to it. */
void chooseFrom(int32_t group) {
    CHECK(rows::choose("Choose a character"));
    CHECK(rows::choose(titleOf(group).c_str()));
    test::press(buttons::cross);
    test::press(buttons::circle);
    test::press(buttons::circle);
}

/* What the game knows about Jason, Lucia and one more. */
struct ModelInfo {
    uint32_t unknown = 0;
    uint32_t body = 0; /* what it is drawn with */
};

struct ModelTable {
    uint32_t unknown1 = 0;
    uint32_t buckets = 1; /* the table starts here */
    uint32_t unknown2 = 0;
    uint32_t count = 0;
    const uint64_t *models = nullptr;
    uint64_t unknown3 = 0;
    const uint32_t *places = nullptr;
    uint8_t unknown4[0x38] = {};
};

struct ModelList {
    const ModelInfo *const *start = nullptr;
    uint32_t stride = sizeof(void *);
    uint32_t room = 0;
};

constexpr uint32_t bodyOfJason = 1;
constexpr uint32_t bodyOfLucia = 2;
constexpr uint32_t bodyOfNobodyElse = 3;

void giveBody(uint64_t model, uint32_t body) {
    constexpr int32_t size = 3;
    static constexpr uint32_t places[size] = {1, 2, 3};
    static uint64_t models[size];
    static ModelInfo infos[size];
    static const ModelInfo *const pointers[size + 1] = {nullptr, &infos[0], &infos[1], &infos[2]};
    static ModelTable table;
    static ModelList list;
    models[0] = jason;
    models[1] = lucia;
    models[2] = model;
    infos[0].body = bodyOfJason;
    infos[1].body = bodyOfLucia;
    infos[2].body = body;
    table = {.count = size, .models = models, .places = places};
    list = {.start = pointers, .room = size + 1};
    test::put(addresses::modelTable, &table.buckets);
    test::put(addresses::modelList, &list);
    test::put(menu::values::archetypeDrawable, offsetof(ModelInfo, body));
}

void openSwapping() {
    openModelsAs(jason);
    dead.clear();
    test::put(
        natives::entityHealth,
        +[](NativeContext *context) { context->result[0].u = dead.contains(context->args[0].u) ? 0 : 100; });
    CHECK(rows::choose("Swap the whole body"));
}

bool isInOwnBody() {
    return body == fake::player;
}

bool isPerson(int32_t slot) {
    return body == Street::person(slot).handle();
}

/* Jason as a man from the street, in a body of its own. */
void playAsFirstMan() {
    openSwapping();
    chooseFrom(peopleGroup::men);
    test::frames(10);
    makeHuman(0, firstMan());
    CHECK(isPerson(0));
}

bool isHelp(const char *text) {
    return test::game.message == text;
}

/* As at the start of a save, or when the game changes to the other character. */
void makePlayerAnew() {
    const uintptr_t find = test::game.host.offsets[addresses::entityObject.index];
    body = fake::player;
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    test::frames(5);
    test::game.host.offsets[addresses::entityObject.index] = find;
}

} // namespace

TEST(swapsTheWholeBodyOnlyWhenAsked) {
    openModelsAs(jason);
    chooseFrom(peopleGroup::men);
    CHECK_EQUAL(Become::count, 0);
    CHECK_EQUAL(Wear::count, 1);

    playAsFirstMan();
    CHECK_EQUAL(Wear::count, 0);
    CHECK(rows::choose("Back to my character"));
    test::frames(200);
    CHECK(isInOwnBody());
    CHECK(Street::isGone(Street::person(0)));
    CHECK_EQUAL(Wear::count, 0);
}

TEST(swapsTheBodyForFavouritesAndAtRandom) {
    playAsFirstMan();
    CHECK(rows::choose("Add or remove as favourite"));
    CHECK(rows::choose("Back to my character"));
    test::frames(60);
    CHECK(rows::choose("Favourite characters"));
    test::press(buttons::cross);
    test::frames(10);
    CHECK(isPerson(1));
    test::press(buttons::circle);
    makeHuman(1, firstMan());
    CHECK(rows::choose("Random character"));
    test::frames(60);
    CHECK(isPerson(2));
    CHECK(Street::isGone(Street::person(1)));
    CHECK_EQUAL(Wear::count, 0);
}

TEST(theOwnModelNeedsNoOtherBody) {
    openSwapping();
    chooseMainCharacter("Jason Duval");
    CHECK_EQUAL(Become::count, 0);
    CHECK_EQUAL(Wear::count, 1);
}

TEST(wearsSomebodyOfTheStoryWithTheSameBody) {
    constexpr int32_t story = 1;
    const uint64_t somebody = peopleGroups[story].entries[0].id;
    CHECK(sexOf(somebody) == Sex::Unknown);
    for (const uint32_t body : {bodyOfJason, bodyOfLucia, bodyOfNobodyElse}) {
        for (const uint64_t own : {jason, lucia}) {
            openModelsAs(own);
            giveBody(somebody, body);
            chooseFrom(story);
            test::frames(10);
            const bool isSame = body == (own == jason ? bodyOfJason : bodyOfLucia);
            CHECK_EQUAL(Become::count, isSame ? 0 : 1);
            CHECK_EQUAL(Wear::count, isSame ? 1 : 0);
        }
    }
}

TEST(backToMyCharacterStopsABodyThatStillLoads) {
    openSwapping();
    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    test::frames(10);
    chooseFrom(peopleGroup::men);
    CHECK(isHelp("Wait for the last one to load."));
    CHECK(rows::choose("Back to my character"));
    CHECK(isHelp("The change is cancelled."));
    Loaded::result = 1;
    test::frames(10);
    CHECK_EQUAL(Become::count, 0);
    CHECK(Street::isGone(Street::person(0)));

    /* It works again right away. */
    chooseFrom(peopleGroup::men);
    test::frames(10);
    CHECK(isPerson(1));
}

TEST(aBodyThatLoadsTooLateIsTakenAway) {
    openSwapping();
    const Vehicle car = Street::addCar();
    Street::sit(Player::current(), car, seats::driver);
    chooseFrom(peopleGroup::men);
    CHECK(isHelp("Get out of the vehicle first."));
    CHECK_EQUAL(Street::next, 1);
    Street::getOut(Player::current());

    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    Street::sit(Player::current(), car, seats::driver);
    Loaded::result = 1;
    test::frames(10);
    CHECK(isHelp("Get out of the vehicle first."));
    CHECK(Street::isGone(Street::person(1)));
    Street::getOut(Player::current());

    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    dead.insert(fake::player.lo);
    Loaded::result = 1;
    test::frames(10);
    CHECK(Street::isGone(Street::person(2)));
    CHECK_EQUAL(Become::count, 0);
}

TEST(aBodyIsOnlyForWhoAskedForIt) {
    openSwapping();
    Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
    makeHuman(0, abel);
    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    body = Street::person(0).handle();
    Loaded::result = 1;
    test::frames(10);
    CHECK_EQUAL(Become::count, 0);
    CHECK(Street::isGone(Street::person(1)));
}

TEST(goesBackOnlyOnFootAndAlive) {
    playAsFirstMan();
    const Vehicle car = Street::addCar();
    Street::sit(Player::current(), car, seats::driver);
    CHECK(rows::choose("Back to my character"));
    CHECK(isHelp("Get out of the vehicle first."));
    CHECK(isPerson(0));
    Street::getOut(Player::current());
    dead.insert(body.lo);
    CHECK(rows::choose("Back to my character"));
    CHECK(isHelp("Wait until you are alive again."));
    CHECK(isPerson(0));
}

TEST(theSwitchBringsTheOwnBodyBack) {
    playAsFirstMan();
    CHECK(rows::choose("Swap the whole body"));
    test::frames(60);
    CHECK(isInOwnBody());
    CHECK(Street::isGone(Street::person(0)));

    /* "Disable all mods" only changes the switch. In a vehicle it has to wait. */
    playAsFirstMan();
    const Vehicle car = Street::addCar();
    Street::sit(Player::current(), car, seats::driver);
    switchAllOff();
    test::frames(60);
    CHECK(isPerson(0));
    Street::getOut(Player::current());
    test::frames(60);
    CHECK(isInOwnBody());
    CHECK(Street::isGone(Street::person(0)));
}

TEST(theSwitchStopsABodyThatStillLoads) {
    openSwapping();
    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    switchAllOff();
    test::frames(2);
    Loaded::result = 1;
    test::frames(60);
    CHECK_EQUAL(Become::count, 0);
    CHECK(Street::isGone(Street::person(0)));
}

TEST(staysWhenTheOwnBodyIsGone) {
    playAsFirstMan();
    test::put(
        addresses::entityObject,
        +[](const Handle *entity) { return *entity == fake::player ? uintptr_t{0} : Street::Entities::object(0); });
    CHECK(rows::choose("Back to my character"));
    CHECK(isHelp("Your body is gone. Load your save to get it back."));
    CHECK(isPerson(0));

    /* Nor does the made body wear another model like clothes. */
    test::remove(menu::natives::playerBecome);
    chooseMainCharacter("Lucia Caminos");
    CHECK(isHelp("Your body is gone. Load your save to get it back."));
    test::frames(60);
    CHECK_EQUAL(Wear::count, 0);
}

TEST(revivesTheOwnBody) {
    playAsFirstMan();
    Revive::use();
    test::putRest(needs<Person::reviveNeeds>);
    dead.insert(fake::player.lo);
    CHECK(rows::choose("Back to my character"));
    CHECK(isInOwnBody());
    CHECK_EQUAL(Revive::count, 1);
    CHECK_EQUAL(Revive::args[0].u, fake::player.lo);
}

TEST(isInTheOwnBodyAgainAfterADeath) {
    playAsFirstMan();
    dead.insert(body.lo);
    test::frames(200);
    CHECK(isPerson(0));
    dead.clear();
    test::frames(100);
    CHECK(isPerson(0));
    test::frames(100);
    CHECK(isInOwnBody());
    CHECK(Street::isGone(Street::person(0)));
}

TEST(keepsTheWholeBodyAfterADeath) {
    playAsFirstMan();
    CHECK(rows::choose("Stay this character after death"));
    dead.insert(body.lo);
    test::frames(10);
    dead.clear();
    test::frames(400);
    CHECK(isPerson(0));
    CHECK_EQUAL(Become::count, 1);

    /* The game may also give the player their own body then. */
    dead.insert(body.lo);
    test::frames(10);
    dead.clear();
    body = fake::player;
    test::frames(400);
    CHECK_EQUAL(Become::count, 2);
    CHECK(isPerson(1));
    CHECK(Street::isGone(Street::person(0)));
    CHECK(rows::choose("Stay this character after death"));
}

TEST(takesAMadeBodyAwayThatTheGameLeft) {
    playAsFirstMan();
    body = fake::player; /* as the other character */
    test::frames(200);
    CHECK(!Street::isGone(Street::person(0)));
    test::frames(200);
    CHECK(Street::isGone(Street::person(0)));
    CHECK_EQUAL(Become::count, 1);
}

TEST(leavesSomebodyWithTheHandleOfAMadeBodyAlone) {
    playAsFirstMan();
    body = fake::player;
    makeHuman(0, abel);
    test::frames(400);
    CHECK(!Street::isGone(Street::person(0)));
}

TEST(swapsTheBodyAgainAfterLoading) {
    playAsFirstMan();
    CHECK(rows::choose("Always play as this character"));
    test::frames(10);
    const int32_t before = Become::count;
    makePlayerAnew();
    test::frames(250);
    CHECK_EQUAL(Become::count, before);
    test::frames(150);
    CHECK_EQUAL(Become::count, before + 1);
    CHECK_EQUAL(Wear::count, 0);
    CHECK(rows::choose("Always play as this character"));
}

TEST(anOutfitForAMadeBodyLeavesTheOwnOneAlone) {
    /* The own body wears another model like clothes, and then stays behind. */
    openModelsAs(jason);
    chooseFrom(peopleGroup::men);
    test::frames(130);
    CHECK_EQUAL(Wear::count, 1);
    CHECK(rows::choose("Swap the whole body"));
    chooseMainCharacter("Lucia Caminos");
    makeHuman(0, lucia);
    CHECK(isPerson(0));

    CHECK(rows::choose("Reset my outfit"));
    test::frames(10);
    CHECK_EQUAL(Wear::count, 2);
    CHECK_EQUAL(Wear::args[0].u, body.lo);

    CHECK(rows::choose("Back to my character"));
    CHECK(isInOwnBody());
    test::frames(100);
    CHECK_EQUAL(Wear::count, 3); /* their own clothes */
    CHECK_EQUAL(Wear::args[0].u, fake::player.lo);
}

TEST(theNextBuildStopsABodyThatStillLoads) {
    openSwapping();
    Loaded::result = 0;
    chooseFrom(peopleGroup::men);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(10);
    Loaded::result = 1;
    test::frames(400);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(Become::count, 0);
    CHECK(Street::isGone(Street::person(0)));
}

TEST(theNextBuildAlsoFindsADriverInTheirOwnBody) {
    playAsFirstMan();
    Street::sit(Player::current(), Street::addCar(), seats::driver);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(400);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK(isInOwnBody());
    CHECK_EQUAL(Become::count, 2);
}

/* --- A borrowed tie -------------------------------------------------------------------------- */

namespace {

std::set<uint32_t> dressed; /* the numbers of those who wear the clothes of the wardrobe; all others are naked */
uintptr_t (*lookOfWardrobe)(uint32_t number);

} // namespace

TEST(theTieOfTheOwnBodyStaysLent) {
    constexpr uint32_t shirt = 80;
    constexpr uint32_t tie = 0xc2919766;
    constexpr uint32_t ownNumber = 5;
    openPage([] {
        Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
        Street::addPerson(fake::playerPosition + Vec3{.x = 6.0F});
        makeHuman(0, abel);
        makeHuman(1, abel);
    });
    bePlayer(jason);
    ol::test::FakeWardrobe wardrobe;
    wardrobe.sell(shirt, ClothesSlot::Shirts, ol::test::FakeWardrobe::men);
    wardrobe.lend(tie, ClothesSlot::Neckwear, hashOf("a_m_m_aa_corporate_formal_mixed_high_00"),
                  textKeyOf("outfit_16"));
    wardrobe.wear({shirt});
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Clothes & looks"));
    CHECK(rows::choose("Clothes & looks"));
    CHECK(rows::choose("Accessories"));
    CHECK(rows::select("Tie"));
    test::press(buttons::padRight);
    test::frames(100);
    CHECK_EQUAL(wardrobe.lent(), 1);
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Player"));

    /* The next body has the same tie, and loses it. */
    dressed = {ownNumber, 0};
    lookOfWardrobe = reinterpret_cast<uintptr_t (*)(uint32_t)>(addresses::personLook.get());
    test::put(
        addresses::personLook,
        +[](uint32_t number) { return dressed.contains(number) ? lookOfWardrobe(number) : uintptr_t{0}; });
    CHECK(rows::choose("Be somebody else"));
    CHECK(rows::choose("Possess the nearest person"));
    CHECK(isPerson(0));
    test::frames(100);
    dressed = {ownNumber};
    test::frames(100);
    CHECK_EQUAL(wardrobe.lent(), 1);
    dressed = {};
    test::frames(100);
    CHECK_EQUAL(wardrobe.lent(), 0);
}
