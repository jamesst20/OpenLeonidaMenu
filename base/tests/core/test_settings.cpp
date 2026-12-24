#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/controls.hpp"
#include "core/store.hpp"

#include <optional>

using namespace ol;

namespace {

void load(std::string_view text) {
    loadSettings(text.data(), text.size());
}

std::optional<std::string> changes() {
    size_t length = 0;
    const char *text = changedSettings(length);
    return text ? std::optional(std::string(text, length)) : std::nullopt;
}

} // namespace

TEST(startsWithInitialValues) {
    test::startWithoutHud();
    test::flag = false;
    test::speed = 9;
    loadSettings(nullptr, 0);
    CHECK(test::flag);
    CHECK_EQUAL(test::speed, 3);
    CHECK_EQUAL(test::size, 1.0F);
    CHECK_EQUAL(test::color, 1);
    CHECK_EQUAL(config.theme.scale, 115);
}

TEST(readsWhatItWrote) {
    test::startWithoutHud();
    load("");
    CHECK(!changes());

    test::flag = false;
    test::size = 1.75F;
    test::color = 2;
    const std::string text = changes().value_or("");
    CHECK(text.find("flag=0\n") != std::string::npos);
    CHECK(!changes());

    load("");
    CHECK(test::flag);
    load(text);
    CHECK(!test::flag);
    CHECK_EQUAL(test::size, 1.75F);
    CHECK_EQUAL(test::color, 2);
}

TEST(ignoresWhatItDoesNotUnderstand) {
    test::startWithoutHud();
    load("# note\n\nunknown=5\nspeed\n speed = 7 \r\nflag=yes\ncolor=9\nsize=big\n");
    CHECK_EQUAL(test::speed, 7);
    CHECK(test::flag);
    CHECK_EQUAL(test::color, 1);
    CHECK_EQUAL(test::size, 1.0F);
}

TEST(bringsValuesIntoRange) {
    test::startWithoutHud();
    load("max_options=999\naccent=-4\nmenu_scale=1\nanchor=77\nopen_left=6\nsize=9.5\nspeed=99999999999\n");
    CHECK_EQUAL(config.theme.rows, mostRows);
    CHECK_EQUAL(config.theme.accent, 0);
    CHECK_EQUAL(config.theme.scale, 80);
    CHECK_EQUAL(config.theme.anchor, static_cast<int32_t>(Anchor::Right));
    CHECK_EQUAL(openComboButtons(), buttons::l3 | buttons::r3);
    CHECK_EQUAL(test::size, 2.0F);
    CHECK_EQUAL(test::speed, 10);
}

TEST(theLastLineNeedsNoEnd) {
    test::startWithoutHud();
    load("speed=8");
    CHECK_EQUAL(test::speed, 8);
}

TEST(keepsNumbers) {
    test::startWithoutHud();
    load("numbers=00000a0000003_____\n");
    CHECK_EQUAL(test::numbers[0], 10U);
    CHECK_EQUAL(test::numbers[1], 0U);
    CHECK_EQUAL(test::numbers[2], 0xffffffffU);
    CHECK_EQUAL(test::numbers[3], 0U);

    test::numbers[2] = 0x12345678;
    const std::string text = changes().value_or("");
    CHECK(text.find("numbers=00000a0000000id5pU\n") != std::string::npos);
    load("");
    CHECK_EQUAL(test::numbers[0], 0U);
    load(text);
    CHECK_EQUAL(test::numbers[2], 0x12345678U);
}

TEST(stopsAtWhatIsNotANumber) {
    test::startWithoutHud();
    load("numbers=000001?00002000003\n");
    CHECK_EQUAL(test::numbers[0], 1U);
    CHECK_EQUAL(test::numbers[1], 0U);
    CHECK_EQUAL(test::numbers[2], 0U);

    load("numbers=00000100000");
    CHECK_EQUAL(test::numbers[0], 1U);
    CHECK_EQUAL(test::numbers[1], 0U);

    load("numbers=000001000002000003000004000005\n"); /* more than there is room for */
    CHECK_EQUAL(test::numbers[3], 4U);
}
