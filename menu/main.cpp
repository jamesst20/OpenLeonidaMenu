#include "about/about.hpp"
#include "adult/adult.hpp"
#include "animations/animations.hpp"
#include "animations/behaviour.hpp"
#include "animations/paired.hpp"
#include "bodyguard/bodyguard.hpp"
#include "misc/colours.hpp"
#include "misc/crash_camera.hpp"
#include "misc/minimap_shape.hpp"
#include "misc/misc.hpp"
#include "misc/nearby_pages.hpp"
#include "misc/night_goggles.hpp"
#include "misc/wireframe.hpp"
#include "particles/particles.hpp"
#include "self/body_rating.hpp"
#include "self/body_shape.hpp"
#include "self/body_sliders.hpp"
#include "self/condition.hpp"
#include "self/face_editor.hpp"
#include "self/model.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"
#include "settings/settings.hpp"
#include "spooner/around.hpp"
#include "spooner/made.hpp"
#include "spooner/peds.hpp"
#include "spooner/spooner.hpp"
#include "stats/character.hpp"
#include "stats/stats.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/customize.hpp"
#include "vehicle/disguise.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/personal.hpp"
#include "vehicle/plate.hpp"
#include "vehicle/stance.hpp"
#include "vehicle/theft.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/tyre_smoke.hpp"
#include "vehicle/ufo.hpp"
#include "vehicle/vehicle.hpp"
#include "wanted/wanted.hpp"
#include "weapon/crosshair.hpp"
#include "weapon/flamethrower.hpp"
#include "weapon/no_limits.hpp"
#include "weapon/quiet_explosions.hpp"
#include "weapon/recoil.hpp"
#include "weapon/special_bullets.hpp"
#include "weapon/weapon.hpp"
#include "world/blood.hpp"
#include "world/density.hpp"
#include "world/fans.hpp"
#include "world/ped_chaos.hpp"
#include "world/snow.hpp"
#include "world/world.hpp"
#include "world/zombies.hpp"

#include "ol/ol.hpp"

/* The first page and the features in use. To add or remove a menu, edit the two lists below. */

using namespace ol;

namespace {

constexpr Item items[] = {
    Submenu("Quick access", quickAccessPage).icon(icons::star),
    Submenu("Self Menu", selfPage).icon(icons::heart),
    Submenu("Player Model Menu", modelPage).icon(icons::hanger),
    Submenu("Stats Menu", statsPage).icon(icons::weights),
    Submenu("Wanted Level Menu", wantedPage).icon(icons::star),
    Submenu("Vehicle Menu", vehiclePage).icon(icons::car),
    Submenu("Teleport Menu", teleportPage).icon(icons::pin),
    Submenu("Weapon Menu", weaponPage).icon(icons::gun),
    Submenu("World Menu", worldPage).icon(icons::umbrella),
    Submenu("Object Spooner Menu", spoonerPage).icon(icons::backpack),
    Submenu("Bodyguard Menu", bodyguardPage).icon(icons::people),
    Submenu("Animations Menu", animationsPage).icon(icons::people),
    Submenu("Particles Menu", particlesPage).icon(icons::umbrella),
    Submenu("Misc Menu", miscPage).icon(icons::chest),
    Submenu("Settings Menu", settingsPage).icon(icons::toolbox),
    Submenu("About", aboutPage).icon(icons::starWrench),
};

constexpr Page mainPage = {.title = "Main Menu", .items = items};

/* clang-format off */
const Feature *const features[] = {
    &allOffFeature, /* first, as others wait for the end of what it switches off */
    &selfFeature,
    &bodyFeature,
    &consumablesFeature,
    &movementFeature,
    &abilitiesFeature,
    &lookFeature,
    &possessFeature,
    &modelFeature,
    &wardrobeFeature,
    &bodyShapeFeature,
    &bodySlidersFeature,
    &faceEditorFeature,
    &stealthFeature,
    &forcefieldFeature,
    &conditionFeature,
    &hungerFeature,
    &jetpackFeature,
    &statsFeature,
    &characterFeature,
    &bodyRatingFeature, /* after the pages where the ratings are chosen */
    &wantedFeature,
    &spawnFeature,
    &controlsFeature,
    &protectionFeature,
    &theftFeature,
    &uprightFeature,
    &handlingFeature,
    &stanceFeature,
    &personalFeature,
    &plateFeature,
    &tuningFeature,
    &extrasFeature,
    &tyreSmokeFeature,
    &drivingFeature,
    &ufoFeature,
    &customizeFeature,
    &disguiseFeature,
    &teleportFeature,
    &heightFeature,
    &toVehiclesFeature,
    &placesFeature,
    &buildingsFeature,
    &mapLocationsFeature,
    &weaponFeature,
    &giveFeature,
    &bulletsFeature,
    &aimbotFeature,
    &recoilFeature,
    &quietExplosionsFeature,
    &specialBulletsFeature,
    &flamethrowerFeature,
    &crosshairFeature,
    &gunModesFeature,
    &inventoryFeature,
    &editorFeature,
    &funGunsFeature,
    &shootFeature,
    &noLimitsFeature,
    &timeFeature,
    &weatherFeature,
    &snowFeature,
    &waterFeature,
    &skyFeature,
    &trafficFeature,
    &densityFeature,
    &clearFeature,
    &chaosFeature,
    &bloodFeature,
    &fansFeature,
    &pedChaosFeature,
    &pedGodFeature,
    &worldFeature,
    &locksFeature,
    &viewFeature,
    &cameraFeature,
    &playerCameraFeature,
    &effectsFeature,
    &cleanPictureFeature,
    &coloursFeature,
    &crashCameraFeature,
    &nightGogglesFeature,
    &wireframeFeature,
    &miscFeature,
    &radioFeature,
    &overlayFeature,
    &mapFeature,
    &areaNamesFeature,
    &minimapShapeFeature,
    &espFeature,
    &inspectorFeature,
    &nearbyPeopleFeature,
    &nearbyVehiclesFeature,
    &nearbyObjectsFeature,
    &missionsFeature,
    &quickEventsFeature,
    &spoonerFeature,
    &aroundFeature,
    &madeFeature,
    &flightFeature,
    &punchFeature,
    &pedsFeature,
    &particlesFeature,
    &animationsFeature,
    &adultFeature,
    &behaviourFeature,
    &pairedFeature,
    &zombiesFeature,
    &bodyguardFeature,
    &otherPedsFeature,
    &playerActionsFeature,
    &convoyFeature,
    &chauffeurFeature,
    &guardLooksFeature,
    &companionsFeature,
    &quickAccessFeature,
    &hotkeysFeature,
    &quickWheelFeature,
    &pinsFeature,
    &firstShortcutsFeature,
    &garageFeature, /* last, as its settings take the most room */
};
/* clang-format on */

} // namespace

const MenuDefinition ol::menuDefinition = {.firstPage = mainPage, .features = features};
