#include "check.hpp"
#include "fake_languages.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <string>

using namespace ol;

namespace {

const test::FakeLanguage danish = {
    .file = "danish",
    .name = "Dansk",
    .texts =
        {
            {"Main Menu", "Hovedmenu"},
            {"Teleport", "Teleport til"},
            {"My places", "Mine steder"},
            {"Settings", "Indstillinger"},
            {"Language", "Sprog"},
            {"Rename", "Omdøb"},
            {"Beach", "Strand"},
            {"Saved vehicles", "Gemte biler"},
        },
};

constexpr const char *beach = "place3_x=1000\nplace3_y=-2000\nplace3_z=300\nplace_name3=Beach\n";

} // namespace

TEST(whatThePlayerTypedIsNeverTranslated) {
    test::start((std::string("language=danish\n") + beach).c_str());
    test::FakeLanguages languages({danish});
    languages.wait();
    test::openMenu();
    CHECK(test::shows(">Hovedmenu<"));
    CHECK(test::choose("Teleport til"));
    CHECK(test::choose("Mine steder"));
    CHECK(test::select("Beach"));
    CHECK(test::shows(">Beach<"));
    CHECK(!test::shows(">Strand<"));
}

TEST(theSettingsLetThePlayerChooseTheLanguage) {
    test::start();
    test::FakeLanguages languages({danish});
    languages.wait();
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Language"));
    CHECK(rows::choose("Dansk"));
    languages.wait();
    CHECK(test::shows(">Sprog<"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("language=danish\n") != std::string::npos);
}
