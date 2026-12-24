#include "check.hpp"
#include "game.hpp"

#include "core/panel.hpp"

using namespace ol;

namespace {

constexpr float lowest = 2052.0F; /* of the game's safe area */

Panel panelWith(int32_t rows) {
    return {config.theme, rows};
}

Card card() {
    return {config.theme, panelWith(5)};
}

} // namespace

TEST(defaultPlace) {
    test::startWithoutHud();
    const Panel panel = panelWith(17);
    CHECK_EQUAL(panel.frame.x, 2804.0F);
    CHECK_EQUAL(panel.frame.y, 367.0F);
    CHECK_EQUAL(panel.frame.width, 805.0F);
    CHECK_EQUAL(panel.frame.height, 218.0F + (18.0F * 64.0F) + 75.0F);
    CHECK_EQUAL(panel.header.height, 218.0F);
    CHECK_EQUAL(panel.firstRow.height, 64.0F);
    CHECK_EQUAL(panel.footer.height, 75.0F);
    CHECK_EQUAL(panel.footer.bottom(), panel.frame.bottom());
    CHECK_EQUAL(panel.row(17).y, panel.footer.y);
    CHECK_EQUAL(panel.content, panel.scale);
    CHECK_EQUAL(Panel::fittingRows(config.theme), 19);
}

TEST(anchors) {
    test::startWithoutHud();
    config.theme.anchor = static_cast<int32_t>(Anchor::Left);
    CHECK_EQUAL(panelWith(5).frame.x, 231.0F);
    config.theme.anchor = static_cast<int32_t>(Anchor::Centre);
    CHECK_EQUAL(panelWith(5).frame.x, 1517.0F);
}

TEST(cardStandsBesideTheMenu) {
    test::startWithoutHud();
    CHECK_EQUAL(card().frame.width, 598.0F);
    CHECK_EQUAL(card().frame.right(), 2804.0F - 48.0F);
    CHECK_EQUAL(card().frame.y, 367.0F);
    CHECK_EQUAL(card().picture.height, 299.0F);
    CHECK_EQUAL(card().caption.bottom(), card().frame.bottom());

    config.theme.anchor = static_cast<int32_t>(Anchor::Left);
    CHECK_EQUAL(card().frame.x, 231.0F + 805.0F + 48.0F);

    config.theme.offsetY = 1200;
    config.theme.scale = 150;
    CHECK(card().frame.bottom() <= lowest);
}

TEST(rowsFitTheScreen) {
    test::startWithoutHud();
    config.theme.scale = 150;
    const int32_t rows = Panel::fittingRows(config.theme);
    CHECK(rows < 19);
    const Panel panel = panelWith(rows);
    CHECK(panel.frame.bottom() <= lowest);
    CHECK(panel.frame.bottom() + panel.firstRow.height > lowest);

    config.theme.rows = 6;
    CHECK_EQUAL(Panel::fittingRows(config.theme), 6);
}

TEST(lowRowsShrinkTheText) {
    test::startWithoutHud();
    config.theme.row = 44;
    CHECK(panelWith(5).content < panelWith(5).scale);
}

TEST(offsetsStopAtTheEdge) {
    test::startWithoutHud();
    config.theme.offsetX = 1600;
    fitOffsets(config.theme);
    CHECK_EQUAL(config.theme.offsetX, 39);
    CHECK_EQUAL(panelWith(5).frame.right(), 3648.0F);
    config.theme.offsetY = -260;
    fitOffsets(config.theme);
    CHECK_EQUAL(config.theme.offsetY, -259);

    resetLayout();
    CHECK_EQUAL(config.theme.offsetX, 0);
    CHECK_EQUAL(config.theme.offsetY, 0);
}

TEST(partsThatAreSwitchedOffTakeNoRoom) {
    test::startWithoutHud();
    const Panel whole = panelWith(5);
    config.theme.showsHeader = false;
    config.theme.showsFooter = false;
    const Panel panel = panelWith(5);
    CHECK_EQUAL(panel.titleBar.y, panel.frame.y);
    CHECK_EQUAL(panel.row(4).bottom(), panel.frame.bottom());
    CHECK_EQUAL(panel.frame.height, whole.frame.height - whole.header.height - whole.footer.height);
    CHECK_EQUAL(card().caption.height, 75.0F);
}

TEST(hintsStandOutsideThePanel) {
    test::startWithoutHud();
    const Panel panel = panelWith(19);
    CHECK_EQUAL(panel.hints.width, panel.frame.width);
    CHECK(panel.hints.y > panel.frame.bottom());
    CHECK(panel.hints.bottom() < stageHeight);

    config.theme.hints = static_cast<int32_t>(HintPlace::ScreenBottom);
    CHECK_EQUAL(panelWith(1).hints.y, lowest);
}
