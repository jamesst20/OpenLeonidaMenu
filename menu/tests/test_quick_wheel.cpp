#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "self/self.hpp"

#include "core/notice.hpp"
#include "core/page_tree.hpp"
#include "ol/ol.hpp"

#include <cstdio>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

using namespace ol;

namespace {

constexpr Stick up = {.x = 0, .y = -128};
constexpr uint32_t hold = buttons::r3 | buttons::padLeft;

/* Those that the wheel can use, each one once. */
void collect(const Page &page, std::vector<const Page *> &pages) {
    for (const Page *known : pages) {
        if (known == &page) {
            return;
        }
    }
    pages.push_back(&page);
    for (const Item &item : page.items) {
        if (item.kind() == ItemKind::Submenu && hasSameRows(item.page())) {
            collect(item.page(), pages);
        }
    }
}

bool canGoOnTheWheel(const Item &item) {
    return item.kind() == ItemKind::Toggle || item.kind() == ItemKind::Action || item.kind() == ItemKind::Choice ||
           item.kind() == ItemKind::Submenu;
}

void addGodMode() {
    test::putRest(needs<Entity::invincibleNeeds>);
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::select("God mode"));
    test::press(buttons::triangle);
    test::press(buttons::circle);
    test::press(test::openCombo);
    CHECK(!isMenuOpen());
}

const Item *godMode() {
    for (const Item &item : selfPage.items) {
        if (sameText(item.label(), "God mode")) {
            return &item;
        }
    }
    return nullptr;
}

} // namespace

/* The wheel tells rows apart by the title of their page and their label. */
TEST(theQuickWheelCanTellTheRowsApart) {
    test::start();
    std::vector<const Page *> pages;
    collect(menuDefinition.firstPage, pages);
    CHECK(pages.size() > 30);
    std::map<std::pair<uint32_t, uint32_t>, const Item *> rows;
    for (const Page *page : pages) {
        for (const Item &item : page->items) {
            const RowKey key = keyOf(*page, item);
            if (canGoOnTheWheel(item) && !rows.emplace(std::pair(key.page, key.row), &item).second) {
                std::printf("%s > %s\n", page->title, item.label());
                CHECK(!"another row looks the same");
            }
        }
    }
    CHECK(rows.size() > 300);
}

TEST(theQuickWheelSwitchesAMod) {
    test::start();
    addGodMode();
    CHECK(!godMode()->toggle());
    test::frame(buttons::r3);
    test::frame(hold);
    CHECK(isQuickWheelOpen());
    test::frame(buttons::padLeft, up);
    test::frame();
    CHECK(godMode()->toggle());

    /* It stays on the wheel when all mods are switched off. */
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Disable all mods"));
    CHECK(!godMode()->toggle());
    CHECK(test::choose("Quick wheel"));
    test::frame();
    CHECK(test::shows(">God mode<"));
    CHECK(test::shows(">Free<"));
}

TEST(theQuickWheelSlowsTheGameLikeTheMenu) {
    using TimeScale = test::Recorded<menu::natives::timeScale>;
    test::start("slow_menu=2\n");
    TimeScale::use();
    addGodMode();
    test::frames(2);
    CHECK_EQUAL(TimeScale::args[0].f, 1.0F);
    test::frame(buttons::r3);
    test::frame(hold);
    test::frame(buttons::padLeft);
    test::frame(buttons::padLeft);
    CHECK_EQUAL(TimeScale::args[0].f, 0.25F);
    test::frames(3);
    CHECK_EQUAL(TimeScale::args[0].f, 1.0F);
}

TEST(aHotkeyGoesBeforeTheQuickWheel) {
    test::start("hotkey_left=1\n"); /* God mode */
    addGodMode();
    const char *const notice = currentNotice();
    CHECK(notice && std::string_view(notice).find("do something else") != std::string_view::npos);
    test::frame(buttons::r3);
    test::frame(hold);
    CHECK(!isQuickWheelOpen());
    CHECK(godMode()->toggle());
    test::frame();
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Quick wheel"));
    test::frame();
    CHECK(test::shows(">Taken, choose others<"));
}
