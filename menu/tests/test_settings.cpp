#include "check.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

void openLayout() {
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Layout"));
}

} // namespace

TEST(layoutChangesApplyAndSave) {
    test::start();
    openLayout();
    CHECK(test::select("Menu scale"));
    test::press(buttons::padRight);
    CHECK_EQUAL(config.theme.scale, 120);
    CHECK(test::shows(">120%<"));
    CHECK(test::shows(">Position<"));
    CHECK(test::shows(">1/10<"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("menu_scale=120\n") != std::string::npos);
}

TEST(resetLayoutRestoresIt) {
    test::start("menu_scale=140\nanchor=2\n");
    openLayout();
    CHECK(test::choose("Reset layout"));
    CHECK_EQUAL(config.theme.scale, 115);
    CHECK_EQUAL(config.theme.anchor, static_cast<int32_t>(Anchor::Right));
}
