#include "about/about.hpp"
#include "adult/adult.hpp"
#include "adult/npc_actions.hpp"
#include "animations/animations.hpp"
#include "animations/behaviour.hpp"
#include "animations/expressions.hpp"
#include "animations/paired.hpp"
#include "bodyguard/bodyguard.hpp"
#include "bodyguard/convoy_models.hpp"
#include "misc/colours.hpp"
#include "misc/crash_camera.hpp"
#include "misc/idle_camera.hpp"
#include "misc/minimap_shape.hpp"
#include "misc/misc.hpp"
#include "misc/nearby_pages.hpp"
#include "misc/night_goggles.hpp"
#include "misc/wireframe.hpp"
#include "mods/mods.hpp"
#include "particles/particles.hpp"
#include "self/body_rating.hpp"
#include "self/body_shape.hpp"
#include "self/body_sliders.hpp"
#include "self/borrowed_look.hpp"
#include "self/condition.hpp"
#include "self/face_editor.hpp"
#include "self/model.hpp"
#include "self/self.hpp"
#include "self/story_role.hpp"
#include "self/wardrobe.hpp"
#include "settings/settings.hpp"
#include "spooner/around.hpp"
#include "spooner/made.hpp"
#include "spooner/peds.hpp"
#include "spooner/spooner.hpp"
#include "stats/character.hpp"
#include "stats/stats.hpp"
#include "teleport/found.hpp"
#include "teleport/locations.hpp"
#include "teleport/teleport.hpp"
#include "tree/tree.hpp"
#include "vehicle/customize.hpp"
#include "vehicle/delivery.hpp"
#include "vehicle/disguise.hpp"
#include "vehicle/exhaust_pops.hpp"
#include "vehicle/fetch.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/heavy_car.hpp"
#include "vehicle/keep_vehicle.hpp"
#include "vehicle/manual_gears.hpp"
#include "vehicle/owned.hpp"
#include "vehicle/plate.hpp"
#include "vehicle/soft_body.hpp"
#include "vehicle/stance.hpp"
#include "vehicle/theft.hpp"
#include "vehicle/tow_hook.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/tyre_smoke.hpp"
#include "vehicle/ufo.hpp"
#include "vehicle/vehicle.hpp"
#include "wanted/other_clothes.hpp"
#include "wanted/wanted.hpp"
#include "weapon/crosshair.hpp"
#include "weapon/flamethrower.hpp"
#include "weapon/no_limits.hpp"
#include "weapon/quiet_explosions.hpp"
#include "weapon/recoil.hpp"
#include "weapon/sleep_bullets.hpp"
#include "weapon/special_bullets.hpp"
#include "weapon/weapon.hpp"
#include "who/who.hpp"
#include "world/blood.hpp"
#include "world/density.hpp"
#include "world/fans.hpp"
#include "world/ped_chaos.hpp"
#include "world/snow.hpp"
#include "world/world.hpp"
#include "world/zombies.hpp"

#include "ol/ol.hpp"

/* The features in use. The pages are in tree/. */

using namespace ol;

namespace {

/* clang-format off */
const Feature *const features[] = {
    &allOffFeature, /* first, as others wait for the end of what it switches off */
    &selfFeature,
    &bodyFeature,
    &consumablesFeature,
    &movementFeature,
    &abilitiesFeature,
    &blockFeature,
    &lookFeature,
    &possessFeature,
    &storyRoleFeature,
    &whoFeature,
    &modelFeature,
    &borrowedLookFeature,
    &wardrobeFeature,
    &bodyShapeFeature,
    &bodySlidersFeature,
    &faceEditorFeature,
    &stealthFeature,
    &forcefieldFeature,
    &conditionFeature,
    &hungerFeature,
    &fetchFeature,
    &jetpackFeature,
    &statsFeature,
    &characterFeature,
    &bodyRatingFeature, /* after the pages where the ratings are chosen */
    &wantedFeature,
    &otherClothesFeature,
    &spawnFeature,
    &controlsFeature,
    &protectionFeature,
    &softBodyFeature,
    &heavyCarFeature,
    &theftFeature,
    &towHookFeature,
    &uprightFeature,
    &handlingFeature,
    &stanceFeature,
    &ownedVehiclesFeature,
    &keepVehicleFeature,
    &deliveryFeature,
    &plateFeature,
    &tuningFeature,
    &extrasFeature,
    &tyreSmokeFeature,
    &drivingFeature,
    &manualGearsFeature, /* after the flying, which it leaves alone */
    &exhaustPopsFeature, /* after the gears, which it listens to */
    &ufoFeature,
    &customizeFeature,
    &disguiseFeature,
    &teleportFeature,
    &heightFeature,
    &toVehiclesFeature,
    &placesFeature,
    &locationsFeature,
    &found::feature,
    &buildingsFeature,
    &mapLocationsFeature,
    &weaponFeature,
    &giveFeature,
    &bulletsFeature,
    &aimbotFeature,
    &recoilFeature,
    &quietExplosionsFeature,
    &specialBulletsFeature,
    &sleepBulletsFeature,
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
    &idleCameraFeature,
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
    &npcActionsFeature,
    &behaviourFeature,
    &expressionsFeature,
    &pairedFeature,
    &zombiesFeature,
    &bodyguardFeature,
    &otherPedsFeature,
    &playerActionsFeature,
    &convoyFeature,
    &convoyModels::feature,
    &chauffeurFeature,
    &guardLooksFeature,
    &companionsFeature,
    &quickAccessFeature,
    &hotkeysFeature,
    &quickWheelFeature,
    &pinsFeature,
    &firstShortcutsFeature,
    &modsFeature,
    &garageFeature, /* last, as its settings take the most room */
};
/* clang-format on */

} // namespace

const MenuDefinition ol::menuDefinition = {.firstPage = mainPage, .features = features, .prepare = arrangePages};
