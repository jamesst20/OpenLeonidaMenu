#include "animations/tennis.hpp"

#include "animations/clip_file.hpp"

using namespace ol;

namespace {

constexpr uint32_t swingFile = 0xa9e09b7a;

bool isWaiting; /* for the racket, once the animation is loaded */
uint32_t waitsSince;

ClipLoader loader([] {
    isWaiting = true;
    waitsSince = frameNumber();
});

bool isRacketReady(const Inventory &inventory) {
    constexpr uint32_t mostFrames = 120;
    return !inventory.hasWeapon(Weapon::TennisRacket) || inventory.currentWeapon() == Weapon::TennisRacket ||
           frameNumber() - waitsSince > mostFrames;
}

void frame() {
    constexpr float blendSeconds = 0.25F;
    loader.update();
    const Player player = Player::current();
    if (!isWaiting || !player) {
        return;
    }
    if (!isRacketReady(player.inventory())) {
        menu::natives::animationLoad.call(swingFile); /* or the game may drop it before the racket is there */
        return;
    }
    isWaiting = false;
    const Clip swing = {.file = swingFile, .name = clipIn(swingFile)};
    if (swing.name == 0) {
        showHelp("The game does not have this animation.");
    } else if (!player.vehicle()) {
        swing.play(player, blendSeconds);
    }
}

void reset() {
    loader.cancel();
    isWaiting = false;
}

} // namespace

void swingRacket() {
    const Player player = Player::current();
    if (!player || player.vehicle()) {
        showHelp("Get out of the vehicle first.");
        return;
    }
    if (player.inventory().hasWeapon(Weapon::TennisRacket)) {
        player.inventory().equip(Weapon::TennisRacket);
    } else {
        showHelp("Get a Tennis Racket in the Weapon Menu to swing one.");
    }
    isWaiting = false;
    loader.load({.file = swingFile});
}

const Feature tennisFeature = {.init = reset, .frame = frame};
