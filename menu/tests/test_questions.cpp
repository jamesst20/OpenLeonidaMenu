#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "core/panel.hpp"
#include "core/question.hpp"
#include "core/view.hpp"
#include "ol/ol.hpp"

#include <set>
#include <string>
#include <string_view>

using namespace ol;

namespace {

std::set<const Page *> visited;

void checkPage(const Page &page) {
    if (!visited.insert(&page).second) {
        return;
    }
    for (const Item &item : page.items) {
        const std::string_view text = item.explanation() ? item.explanation() : "";
        CHECK(text.find("twice") == std::string_view::npos);
        CHECK(text.find("ress again") == std::string_view::npos);
        if (item.kind() == ItemKind::Submenu) {
            checkPage(item.page());
        }
    }
}

const View &shownView() {
    static View view;
    CHECK(copyView(view));
    return view;
}

/* A long one, in the smallest and the largest menu. */
void checkLook(int32_t theme) {
    constexpr float safeTop = 108.0F;
    constexpr float safeBottom = 2052.0F;
    constexpr float widestLetter = 0.55F; /* on average, of the font size */
    constexpr const char *title = "Remove it from your garage?";
    const std::string text(125, 'n');
    config.theme.accent = theme;
    ask(title, (text.substr(0, 60) + " " + text.substr(61)).c_str(), [] {});
    test::frames(2);
    const View &view = shownView();
    const Panel panel(view.theme, view.rowCount);
    CHECK(view.isWindow);
    CHECK_EQUAL(view.rowCount, 2);
    CHECK(panel.frame.y >= safeTop && panel.frame.bottom() <= safeBottom);

    const TextStyle &titleStyle = view.look.title.bar.style;
    const float letter = panel.content * static_cast<float>(titleStyle.size) * widestLetter;
    CHECK(letter * static_cast<float>(std::string_view(title).size()) * 0.85F <=
          panel.titleBar.width - (panel.scale * 31.0F));

    const TextStyle &textStyle = view.look.explanation.style;
    const float highest = (panel.scale * static_cast<float>(textStyle.size) * 2.6F) + (panel.scale * 12.0F);
    const Box strip = panel.strip(view.theme, highest, highest);
    CHECK(strip.height > 0.0F && strip.bottom() <= safeBottom + 1.0F);
    test::press(buttons::circle);
}

} // namespace

TEST(noRowWantsToBePressedTwice) {
    test::start();
    visited.clear();
    checkPage(menuDefinition.firstPage);
    CHECK(visited.size() > 50);
}

TEST(aQuestionFitsInEveryTheme) {
    for (const char *settings :
         {"menu_width=560\nmenu_scale=80\n", "menu_width=560\nmenu_scale=150\n", "menu_width=1000\nmenu_scale=150\n",
          "menu_style=1\nmenu_width=560\nmenu_scale=150\n"}) {
        test::start(settings);
        CHECK_EQUAL(builtInThemes.size(), 7);
        for (int32_t theme = 0; theme < builtInThemes.size(); theme++) {
            checkLook(theme);
        }
    }
}
