#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/notice.hpp"
#include "ol/ol.hpp"

#include <string_view>

using namespace ol;

namespace {

uint32_t kept[2];
int32_t picks;

bool says(std::string_view text) {
    const char *const notice = currentNotice();
    return notice && std::string_view(notice).find(text) != std::string_view::npos;
}

void startPicking() {
    test::start("button_hints=1\n");
    kept[0] = kept[1] = 0;
    picks = 0;
    test::frame();
    test::openMenu();
    pickRow([](const MenuRow &row) {
        row.write(kept);
        picks++;
    });
    test::frame();
}

} // namespace

TEST(aPickedRowIsNotUsed) {
    startPicking();
    CHECK(says("press Cross"));
    CHECK(test::choose("Inner")); /* pages still open */
    CHECK(test::select("Flag"));
    test::frame();
    CHECK(test::shows(">Pick<"));
    CHECK(test::choose("Flag"));
    CHECK_EQUAL(picks, 1);
    CHECK(test::flag);
    CHECK(test::choose("Flag")); /* and now it is used again */
    CHECK(!test::flag);
    CHECK_EQUAL(picks, 1);

    const MenuRow row = MenuRow::of(kept);
    CHECK_EQUAL(std::string_view(labelOf(row)), "Flag");
    useRow(row);
    CHECK(test::flag);
    CHECK_EQUAL(test::game.help, "Flag: on");
}

TEST(someRowsCannotBePicked) {
    startPicking();
    CHECK(test::choose("Inner"));
    CHECK(test::choose("Speed"));
    CHECK(says("Cross does nothing"));
    CHECK_EQUAL(picks, 0);
    CHECK(test::choose("Flag"));
    CHECK_EQUAL(picks, 1);
}

TEST(pickingEndsWithoutARow) {
    startPicking();
    test::press(test::openCombo);
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::choose("Flag"));
    CHECK_EQUAL(picks, 0);
    CHECK(!test::flag);

    CHECK(!labelOf({}));
    CHECK(!labelOf({.page = 1, .row = 2}));
    useRow({.page = 1, .row = 2});
    CHECK_EQUAL(test::game.help, "The menu no longer has this row.");
}
