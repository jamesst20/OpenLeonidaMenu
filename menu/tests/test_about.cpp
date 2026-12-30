#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"
#include "ol_version.hpp"

using namespace ol;

namespace {

constexpr int32_t newer = 999'000'001;
const std::string ownVersion = std::string(">v") + version::menu + "<";

/* What the About page says when the loader has this answer. */
bool tells(int32_t newest, const std::string &text) {
    test::start();
    test::game.newestVersion = newest;
    test::openMenu();
    return rows::select("Newest version") && test::shows(text.c_str());
}

constexpr const char *layouts[] = {"menu_style=0\n", "menu_style=1\n"};

/* In the categories it is the last one. */
void openSettings() {
    if (config.theme.style == static_cast<int32_t>(MenuStyle::Categories)) {
        test::press(buttons::l1);
    } else {
        CHECK(rows::choose("Settings"));
    }
}

} // namespace

TEST(aboutTellsTheNewestVersion) {
    CHECK(tells(newest::notKnownYet, "Looking..."));
    CHECK(tells(newest::notReached, "GitHub can't be reached"));
    CHECK(tells(newest::noAnswer, "No answer"));
    CHECK(tells(newest::noVersion, "No version found"));
    CHECK(tells(newer, "999.0.1"));
    if (const int32_t own = versionNumber(version::menu); own != 0) { /* 0 for one such as 1.2.3-beta */
        CHECK(tells(own, std::string(version::menu) + ", you have it"));
    }
}

TEST(aboutHasNoNewestVersionWhenNobodyAsks) {
    test::start("update_check=0\n");
    test::game.newestVersion = newer;
    test::openMenu();
    CHECK(rows::choose("About"));
    CHECK(!test::shows("Newest version"));
}

TEST(dotsLeadToANewerVersion) {
    for (const char *const layout : layouts) {
        test::start(layout);
        test::game.newestVersion = newer;
        test::openMenu();
        CHECK(test::hasDot("Settings"));
        CHECK(!test::hasDot("Player"));
        CHECK(test::shows(ownVersion.c_str())); /* still that of this menu */
        CHECK(!test::shows("is out"));
        openSettings();
        CHECK(rows::select("About"));
        CHECK(test::hasDot("About"));
        CHECK(test::shows(">999.0.1 is out<"));
        CHECK(!test::hasDot("Connections"));
        test::press(buttons::cross);
        CHECK(test::hasDot("Newest version"));
        CHECK(!test::hasDot(version::menuName));
        CHECK(test::shows(">999.0.1<"));
    }
}

TEST(thereIsNoDotWithoutANewerVersion) {
    for (const int32_t newest : {newest::notKnownYet, newest::notReached, newest::noAnswer, newest::noVersion,
                                 newest::notAsked, 1, versionNumber(version::menu)}) {
        for (const char *const layout : layouts) {
            test::start(layout);
            test::game.newestVersion = newest;
            test::openMenu();
            CHECK(!test::hasDot("Settings"));
            openSettings();
            CHECK(rows::select("About"));
            CHECK(!test::hasDot("About"));
            CHECK(test::shows(ownVersion.c_str()));
            CHECK(!test::shows("is out"));
            test::press(buttons::cross);
            CHECK(!test::hasDot("Newest version"));
        }
    }
}

TEST(theDotsGoWhenTheCheckIsSwitchedOff) {
    test::start();
    test::game.newestVersion = newer;
    test::openMenu();
    CHECK(config.updateCheck);
    CHECK(test::hasDot("Settings"));
    CHECK(rows::choose("Ask GitHub for new versions"));
    CHECK(!config.updateCheck);
    CHECK(rows::select("About"));
    CHECK(!test::hasDot("About"));
    CHECK(test::shows(ownVersion.c_str()));
    test::press(buttons::cross);
    CHECK(!test::shows("Newest version"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("update_check=0\n") != std::string::npos);
    test::openMenu();
    CHECK(rows::select("Player"));
    CHECK(!test::hasDot("Settings"));
}
