#include "check.hpp"
#include "core/outfit_abi.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <string>

/* Playing as somebody else. */

using namespace ol;

namespace {

using Health = test::Recorded<natives::entityHealth>;

constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr uint64_t jason = 0xfbf1dae41545b75d;
constexpr uint64_t abel = 0xf9b2513afa3db54c;

alignas(8) uint8_t archetype[0x80];

void become(uint64_t model) {
    std::memcpy(archetype + modelField, &model, sizeof model);
}

uint64_t model() {
    return Player::current().model();
}

/* Here clothes have the hash of the model they are for as their id. */
void openModels(const char *settings) {
    const void *const type = archetype;
    test::start(settings);
    Health::use();
    Health::result = 100;
    std::memcpy(fake::playerObject + archetypeField, &type, sizeof type);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(natives::pedWear, +[](NativeContext *context) { become(context->args[2].u); });
    test::put(natives::outfitLoaded, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        addresses::outfitFind,
        +[](uint64_t wanted, uint32_t variant) { return detail::GameOutfit{.id = wanted, .variant = variant}; });
    test::put(addresses::outfitLoad, +[](const detail::GameOutfit *, int32_t, void *, detail::OutfitLoadOptions) {});
    test::put(addresses::outfitRelease, +[](const detail::GameOutfit *) {});
    test::putRest(needs<outfitNeeds>);
    become(jason);
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
}

/* Makes a model a favourite, and starts again with what was saved. */
void openWithFavourite(uint64_t favourite) {
    openModels("keep_model=1\nkeep_weapons=0\n");
    become(favourite);
    CHECK(test::choose("Add or remove my model as favourite"));
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    openModels(saved.c_str());
}

} // namespace

TEST(keepsFavouriteModels) {
    openWithFavourite(abel);
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    CHECK_EQUAL(model(), abel);
    test::press(buttons::circle);
    CHECK(test::choose("Add or remove my model as favourite"));
    CHECK(test::choose("Favourite models"));
    CHECK(!test::shows("Abel"));
    test::press(buttons::circle);
    CHECK(test::choose("Back to my character"));
    test::frames(3);
    CHECK(test::choose("Add or remove my model as favourite"));
    CHECK(test::choose("Favourite models"));
    CHECK(test::shows("Jason Duval"));
}

TEST(keepsTheModelAfterADeath) {
    openWithFavourite(abel);
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    become(jason); /* as when the player changes to the other character */
    test::frames(200);
    CHECK_EQUAL(model(), jason);

    become(abel);
    Health::result = 0;
    test::frames(10);
    become(jason);
    Health::result = 100;
    test::frames(100);
    CHECK_EQUAL(model(), jason);
    test::frames(40);
    CHECK_EQUAL(model(), abel);
}

TEST(knowsTheBodyThatTheGameDoesNotTell) {
    static uint64_t body;
    openWithFavourite(abel);
    test::put(natives::pedWear, +[](NativeContext *context) { body = context->args[2].u; });
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    CHECK_EQUAL(body, abel);
    CHECK_EQUAL(model(), jason);
    test::press(buttons::circle);
    CHECK(test::choose("Add or remove my model as favourite"));
    CHECK(test::choose("Favourite models"));
    CHECK(!test::shows("Abel"));
    CHECK(!test::shows("Jason Duval"));

    test::press(buttons::circle);
    CHECK(test::choose("Back to my character"));
    test::frames(3);
    CHECK_EQUAL(body, jason);
    CHECK(test::choose("Add or remove my model as favourite"));
    CHECK(test::choose("Favourite models"));
    CHECK(test::shows("Jason Duval"));
}

TEST(isTheOwnCharacterAgainAfterADeath) {
    static uint64_t body;
    openWithFavourite(abel);
    CHECK(test::choose("Keep my model after death"));
    test::put(natives::pedWear, +[](NativeContext *context) { body = context->args[2].u; });
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    Health::result = 0;
    test::frames(10);
    CHECK_EQUAL(body, abel);
    Health::result = 100;
    test::frames(140);
    CHECK_EQUAL(body, jason);
    test::press(buttons::circle);
    CHECK(test::choose("Add or remove my model as favourite"));
    CHECK(test::choose("Favourite models"));
    CHECK(test::shows("Abel"));
    CHECK(test::shows("Jason Duval"));
}

namespace {

constexpr uint64_t otherCharacter = 0x6b13b6b43f959856;

/* The game makes the player anew, in the character's own body. */
void loadAs(uint64_t character) {
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    test::frames(5);
    become(character);
    test::put(addresses::entityObject, fake::entityObject);
}

/* The player is Abel for good now. */
void playAsAbel() {
    openWithFavourite(abel);
    CHECK(test::choose("Always play as the model I choose"));
    test::frames(400);
    CHECK_EQUAL(model(), jason);
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(200);
    CHECK_EQUAL(model(), abel);
    test::press(buttons::circle);
}

/* The settings and the state of the page are shared with the other tests. */
void playAsMyself() {
    CHECK(test::choose("Always play as the model I choose"));
    test::frames(3);
}

} // namespace

TEST(playsAsTheChosenModelAfterLoading) {
    playAsAbel();
    loadAs(jason);
    test::frames(280);
    CHECK_EQUAL(model(), jason); /* the game may still be busy */
    test::frames(40);
    CHECK_EQUAL(model(), abel);

    /* A body that nobody made anew stays as it is. */
    become(jason);
    test::frames(400);
    CHECK_EQUAL(model(), jason);
    playAsMyself();
}

TEST(eachCharacterHasTheirOwnChosenModel) {
    playAsAbel();
    loadAs(otherCharacter);
    test::frames(400);
    CHECK_EQUAL(model(), otherCharacter);
    loadAs(jason);
    test::frames(400);
    CHECK_EQUAL(model(), abel);
    playAsMyself();
}

TEST(savesTheChosenModel) {
    playAsAbel();
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    openModels(saved.c_str());
    test::frames(400);
    CHECK_EQUAL(model(), abel);
    playAsMyself();
}

TEST(waitsForTheChosenModelWhileDead) {
    playAsAbel();
    loadAs(jason);
    Health::result = 0;
    test::frames(400);
    CHECK_EQUAL(model(), jason);
    Health::result = 100;
    test::frames(400);
    CHECK_EQUAL(model(), abel);
    playAsMyself();
}

TEST(theChosenModelAlsoSurvivesADeath) {
    playAsAbel();
    CHECK(test::choose("Keep my model after death"));
    Health::result = 0;
    test::frames(10);
    become(jason);
    Health::result = 100;
    test::frames(400);
    CHECK_EQUAL(model(), abel);
    playAsMyself();
}

TEST(forgetsTheChosenModel) {
    playAsAbel();
    CHECK(test::choose("Back to my character"));
    test::frames(200);
    CHECK_EQUAL(model(), jason);
    loadAs(jason);
    test::frames(400);
    CHECK_EQUAL(model(), jason);

    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(200);
    CHECK_EQUAL(model(), abel);
    test::press(buttons::circle);
    playAsMyself();
    loadAs(jason);
    test::frames(400);
    CHECK_EQUAL(model(), jason);

    /* Switched on again, the choice from before the loading does not count. */
    CHECK(test::choose("Always play as the model I choose"));
    test::frames(3);
    loadAs(jason);
    test::frames(400);
    CHECK_EQUAL(model(), jason);
    playAsMyself();
}

TEST(alsoKeepsTheModelChosenBefore) {
    openWithFavourite(abel);
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(200);
    test::press(buttons::circle);
    CHECK(test::choose("Always play as the model I choose"));
    test::frames(3);
    loadAs(jason);
    test::frames(400);
    CHECK_EQUAL(model(), abel);
    playAsMyself();
}

TEST(aNewBodyFromTheMenuIsNotANewStart) {
    static int32_t changes;
    changes = 0;
    openWithFavourite(abel);
    test::put(natives::pedWear, +[](NativeContext * /*context*/) { changes++; });
    CHECK(test::choose("Always play as the model I choose"));
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    CHECK_EQUAL(changes, 1);
    loadAs(jason); /* here the change itself does this */
    test::frames(1000);
    CHECK_EQUAL(changes, 1);
    loadAs(jason);
    test::frames(1000);
    CHECK_EQUAL(changes, 2);
    test::press(buttons::circle);
    playAsMyself();
}

TEST(theNextBuildFindsTheOwnModel) {
    openWithFavourite(abel);
    CHECK(test::choose("Favourite models"));
    CHECK(test::choose("Abel"));
    test::frames(3);
    CHECK_EQUAL(model(), abel);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(30);
    CHECK_EQUAL(model(), jason);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Leaving);
    test::frames(300);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
}
