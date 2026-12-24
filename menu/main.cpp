#include "about/about.hpp"
#include "misc/misc.hpp"
#include "settings/settings.hpp"

#include "ol/ol.hpp"

/* The first page and the features in use. To add or remove a menu, edit the two lists below. */

using namespace ol;

namespace {

constexpr Item items[] = {
    Submenu("Misc Menu", miscPage).icon(icons::chest),
    Submenu("Settings Menu", settingsPage).icon(icons::toolbox),
    Submenu("About", aboutPage).icon(icons::starWrench),
};

constexpr Page mainPage = {.title = "Main Menu", .items = items};

const Feature *const features[] = {
    &overlayFeature,
};

} // namespace

const MenuDefinition ol::menuDefinition = {.firstPage = mainPage, .features = features};
