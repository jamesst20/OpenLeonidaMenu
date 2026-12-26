#pragma once

#include "ol/vehicle.hpp"
#include "ol/weapon.hpp"

namespace ol {

/*
 * What a feature wants to hear about. Fill in the ones you need, and give them to the feature:
 *
 *     constexpr Events events = {
 *         .playerDied = [] { showHelp("Better luck next time."); },
 *         .vehicleEntered = [](const Vehicle &vehicle) { vehicle.repair(); },
 *     };
 *
 *     const Feature exampleFeature = {.events = &events};
 *
 * They run on the game's script thread, before the `frame` of all features, so they may call natives.
 *
 * Outside of play the player counts as on foot, with empty hands and without stars. So what they have when play starts
 * is told right after `playStarted`, and what they had when it ends right before `playEnded`. This also goes for a menu
 * that is loaded in the middle of play.
 */
struct Events {
    /* The player can play: a game was loaded, or a loading screen is over. */
    void (*playStarted)() = nullptr;

    /* A loading screen begins. The player and all that was around them may be gone already. */
    void (*playEnded)() = nullptr;

    void (*playerDied)() = nullptr;

    /* They are back after they died, also when that took a loading screen. */
    void (*playerRevived)() = nullptr;

    /* They sit in it, as the driver or as a passenger. For each one there is a `vehicleLeft` later. */
    void (*vehicleEntered)(const Vehicle &vehicle) = nullptr;

    /* The vehicle may be gone, which `if (vehicle)` tells. */
    void (*vehicleLeft)(const Vehicle &vehicle) = nullptr;

    /* What they have in their hands now, and what they had. Weapon::None is for empty hands. */
    void (*weaponChanged)(Weapon weapon, Weapon before) = nullptr;

    /* From 0 to Player::mostStars. */
    void (*wantedLevelChanged)(int32_t stars, int32_t before) = nullptr;

    /* The menu. It cannot be open outside of play. */
    void (*menuOpened)() = nullptr;
    void (*menuClosed)() = nullptr;
};

} // namespace ol
