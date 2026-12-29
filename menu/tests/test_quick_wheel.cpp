#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "self/self.hpp"

#include "core/row_id.hpp"
#include "core/shortcuts.hpp"
#include "ol/ol.hpp"

#include <set>
#include <string>

using namespace ol;

namespace {

constexpr Stick up = {.x = 0, .y = -128};
constexpr uint32_t hold = buttons::r3 | buttons::padLeft;

void addGodMode() {
    test::putRest(needs<Entity::invincibleNeeds>);
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::select("God mode"));
    test::press(buttons::triangle);
    CHECK(test::choose("Quick wheel"));
    test::press(buttons::cross);
    test::press(buttons::circle);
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

namespace {

/* Goes through the pages whose rows can be added to something. */
class RowCheck {
  public:
    // NOLINTNEXTLINE(misc-no-recursion): the menu is not that deep
    void visit(const Page &page, const RowPath &path, int32_t depth) {
        if (depth > FoundPage::mostSteps || !seen_.insert(&page).second) {
            return;
        }
        for (const Item &item : page.items) {
            if (!isKindToAdd(item)) {
                continue;
            }
            char id[rowIdCapacity];
            TextWriter out(id);
            writeRowId(out, page, item);
            const RowPath row = path.with(id);
            if (findRowById(page, id) != &item || !rows_.insert(row.text).second) {
                CHECK_EQUAL(row.text, "a row of its own");
            }
            if (item.kind() == ItemKind::Submenu && !item.page().opened) {
                visit(item.page(), row, depth + 1);
            }
        }
    }

    [[nodiscard]] size_t size() const { return rows_.size(); }

  private:
    std::set<const Page *> seen_;
    std::set<std::string> rows_;
};

} // namespace

TEST(everyRowHasAPathOfItsOwn) {
    test::start();
    RowCheck check;
    check.visit(menuDefinition.firstPage, {}, 0);
    CHECK(check.size() > 300);
}

TEST(aCarCanBeAddedFromItsList) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Vehicle Menu"));
    CHECK(test::choose("Spawn Vehicle"));
    test::frame();
    const OpenedRow sports = openRow(RowPath("vehicle_menu/spawn_vehicle/sports_cars"));
    CHECK(sports && sports.on.isSteady);
    const FoundPage cars = openPage("vehicle_menu/spawn_vehicle/sports_cars");
    CHECK(cars.page && cars.isSteady);
    CHECK(cars.page->items.size() > 5);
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
    CHECK(test::shows(">1 of 40<"));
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

TEST(anOldHotkeyDoesNotTakeTheWheelsButtons) {
    test::start("hotkey_left=1\n"); /* God mode */
    addGodMode();
    test::frame(buttons::r3);
    test::frame(hold);
    CHECK(isQuickWheelOpen());
    test::frame();
    CHECK(!godMode()->toggle());
    test::press(buttons::r1 | hold);
    CHECK(!isQuickWheelOpen());
    CHECK(godMode()->toggle());
}
