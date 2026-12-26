#include "about/about.hpp"
#include "chaos/chaos.hpp"
#include "common/common.hpp"
#include "fitness/fitness.hpp"
#include "misc/misc.hpp"
#include "money/money.hpp"
#include "people/people.hpp"
#include "player/player.hpp"
#include "settings/settings.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/vehicle.hpp"
#include "weapons/weapons.hpp"
#include "world/world.hpp"

#include "ol/ol.hpp"

/* The first page and the features in use. */

using namespace ol;

namespace {

const Feature *const switches[] = {&playerFeature, &weaponsFeature, &vehicleFeature, &worldFeature, &chaosFeature,
                                   &fitnessFeature};

void turnAllOff() {
    for (const Feature *const feature : switches) {
        turnOff(*feature);
    }
    stopFlying();
    showHelp("Everything is off.");
}

constexpr Item items[] = {
    Submenu("Player", playerPage).icon(icons::person),
    Submenu("Fitness and relationship", fitnessPage).icon(icons::heart),
    Submenu("Weapons", weaponsPage).icon(icons::gun),
    Submenu("Vehicles", vehiclePage).icon(icons::car),
    Submenu("Teleport", teleportPage).icon(icons::pin),
    Submenu("Money", moneyPage).icon(icons::moneyBox),
    Submenu("People", peoplePage).icon(icons::people),
    Submenu("World", worldPage).icon(icons::umbrella),
    Submenu("Chaos", chaosPage).icon(icons::bomb),
    Submenu("Quick wheel", quickWheelPage).icon(icons::joystick).about("Triangle on a row puts it on the wheel."),
    Submenu("Misc Menu", miscPage).icon(icons::chest),
    Submenu("Settings Menu", settingsPage).icon(icons::toolbox),
    Action("Turn everything off", turnAllOff).icon(icons::cross),
    Submenu("About", aboutPage).icon(icons::starWrench),
};

constexpr Page mainPage = {.title = "Main Menu", .items = items};

const Feature *const features[] = {
    &playerFeature, &weaponsFeature, &vehicleFeature, &teleportFeature,   &moneyFeature,
    &peopleFeature, &worldFeature,   &chaosFeature,   &quickWheelFeature, &overlayFeature,
    &fitnessFeature,
};

} // namespace

const MenuDefinition ol::menuDefinition = {.firstPage = mainPage, .features = features};
