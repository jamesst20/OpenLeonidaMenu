#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"
#include "ol_version.hpp"

using namespace ol;

namespace {

/* What the About page says when the loader has this answer. */
bool tells(int32_t newest, const std::string &text) {
    test::start("update_check=1\n");
    test::game.newestVersion = newest;
    test::openMenu();
    return rows::select("Newest version") && test::shows(text.c_str());
}

} // namespace

TEST(aboutTellsTheNewestVersion) {
    CHECK(tells(newest::notKnownYet, "Looking..."));
    CHECK(tells(newest::notReached, "GitHub can't be reached"));
    CHECK(tells(newest::noAnswer, "No answer"));
    CHECK(tells(newest::noVersion, "No version found"));
    CHECK(tells(999'000'001, "999.0.1, newer than yours"));
    if (const int32_t own = versionNumber(version::menu); own != 0) { /* 0 for one such as 1.2.3-beta */
        CHECK(tells(own, std::string(version::menu) + ", you have it"));
    }
}

TEST(aboutHasNoNewestVersionWhenNobodyAsks) {
    test::start();
    test::openMenu();
    CHECK(rows::choose("About"));
    CHECK(!test::shows("Newest version"));
}

TEST(asksForNewVersionsOnlyWhenSwitchedOn) {
    test::start();
    test::openMenu();
    CHECK(!config.updateCheck);
    CHECK(rows::choose("Ask GitHub for new versions"));
    CHECK(config.updateCheck);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("update_check=1\n") != std::string::npos);
}
