#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "teleport/place_names.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;

/* The key that the game has for the name "NINE1NINE" in the list of nightclubs. */
constexpr uint32_t nineKey = 0xa8a68d7b;

void start() {
    test::start();
    Place::use();
    test::putRest(needs<Player::teleportNeeds>);
}

void openNightclubs() {
    test::openMenu();
    CHECK(rows::choose("Teleport"));
    CHECK(rows::choose("Places"));
    CHECK(rows::choose("Food & nightlife"));
    CHECK(rows::choose("Nightclubs (9)"));
}

/* Gives the game a text of its own for `key`, so that the list shows it instead of the name in the code. */
void addGameText(test::FakeTexts &texts, uint32_t key, const char *text) {
    texts.plain.textOrCount = text;
    texts.groups[test::FakeTexts::groupOf(key)].put(static_cast<int32_t>(key % 16), key, texts.plain);
}

} // namespace

TEST(givesTheGamesTextForAPlaceThatHasOneAndNothingForOneThatHasNone) {
    start();
    test::FakeTexts texts;
    addGameText(texts, nineKey, "Nine One Nine");
    CHECK_EQUAL(placeGameText("NINE1NINE"), "Nine One Nine");
    CHECK(placeGameText("VYB") == nullptr);
}

TEST(listsThePlacesWithTheGameTextsWhenItHasThem) {
    start();
    test::FakeTexts texts;
    addGameText(texts, nineKey, "Nine One Nine");
    openNightclubs();
    CHECK(test::shows("Nine One Nine"));
}

TEST(listsTheNameInTheCodeWhenTheGameHasNoTextForAPlace) {
    start();
    test::FakeTexts texts;
    openNightclubs();
    CHECK(test::shows("NINE1NINE"));
}
