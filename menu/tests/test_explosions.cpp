#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstddef>

/* What the menu changes about the explosions of the game. */

using namespace ol;

namespace {

struct Kind {
    float shake;
    uint32_t effect;
};

constexpr Kind own[] = {{.shake = 0.2F, .effect = 7}, {.shake = 0.0F, .effect = 8}};

Kind kinds[2];
Kind newKinds[2];

struct Table {
    Kind *kinds;
    uint16_t count;
} table;

void openBullets() {
    test::start();
    std::copy_n(own, 2, kinds);
    std::copy_n(own, 2, newKinds);
    table = {.kinds = kinds, .count = 2};
    test::put(menu::addresses::explosionKinds, &table);
    test::put(menu::values::explosionSize, sizeof(Kind));
    test::put(menu::values::explosionShake, offsetof(Kind, shake));
    test::put(menu::values::explosionEffect, offsetof(Kind, effect));
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Bullets & damage"));
}

} // namespace

TEST(hidesExplosionsAndShowsThemAgain) {
    openBullets();
    CHECK(rows::choose("No explosion effects"));
    CHECK_EQUAL(kinds[0].effect, 0);
    CHECK_EQUAL(kinds[1].effect, 0);
    CHECK_EQUAL(kinds[0].shake, 0.2F);

    CHECK(rows::choose("No explosion effects"));
    CHECK_EQUAL(kinds[0].effect, 7);
    CHECK_EQUAL(kinds[1].effect, 8);
}

TEST(findsTheExplosionsThatTheGameLoadedAgain) {
    openBullets();
    CHECK(rows::choose("No explosion camera shake"));
    CHECK_EQUAL(kinds[0].shake, 0.0F);

    newKinds[0].shake = 0.0F;
    newKinds[1].shake = 0.5F;
    table.kinds = newKinds;
    test::frames(30);
    CHECK_EQUAL(newKinds[1].shake, 0.0F);

    CHECK(rows::choose("No explosion camera shake"));
    CHECK_EQUAL(newKinds[0].shake, 0.0F);
    CHECK_EQUAL(newKinds[1].shake, 0.5F);
}
