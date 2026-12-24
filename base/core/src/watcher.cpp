#include "core/watcher.hpp"

#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

/* What was told last. */
struct Known {
    bool isInPlay = false;
    bool isMenuOpen = false;
    bool isDead = false;
    Vehicle vehicle;
    Weapon weapon = Weapon::None;
    int32_t stars = 0;
};

Known known;

/* Whether any feature wants to hear about it. What nobody asks for is not looked up in the game. */
template <auto... events> bool isAwaited() {
    for (const Feature *feature : menuDefinition.features) {
        if (feature->events && ((feature->events->*events != nullptr) || ...)) {
            return true;
        }
    }
    return false;
}

template <auto event, typename... Args> void tell(const Args &...args) {
    for (const Feature *feature : menuDefinition.features) {
        if (feature->events && feature->events->*event) {
            (feature->events->*event)(args...);
        }
    }
}

void noticeVehicle(const Vehicle &now) {
    const Vehicle before = known.vehicle;
    if (now == before) {
        return;
    }
    known.vehicle = now;
    if (before.handle()) {
        tell<&Events::vehicleLeft>(before);
    }
    if (now.handle()) {
        tell<&Events::vehicleEntered>(now);
    }
}

void noticeWeapon(Weapon now) {
    const Weapon before = known.weapon;
    if (now != before) {
        known.weapon = now;
        tell<&Events::weaponChanged>(now, before);
    }
}

void noticeStars(int32_t now) {
    const int32_t before = known.stars;
    if (now != before) {
        known.stars = now;
        tell<&Events::wantedLevelChanged>(now, before);
    }
}

void noticeDeath(bool isDead) {
    if (isDead == known.isDead) {
        return;
    }
    known.isDead = isDead;
    if (isDead) {
        tell<&Events::playerDied>();
    } else {
        tell<&Events::playerRevived>();
    }
}

void watchPlayer() {
    const Player player = Player::current();
    if (isAwaited<&Events::playerDied, &Events::playerRevived>()) {
        noticeDeath(!player.isAlive());
    }
    if (isAwaited<&Events::vehicleEntered, &Events::vehicleLeft>()) {
        noticeVehicle(player.vehicle());
    }
    if (isAwaited<&Events::weaponChanged>()) {
        noticeWeapon(player.inventory().currentWeapon());
    }
    if (isAwaited<&Events::wantedLevelChanged>()) {
        noticeStars(player.wantedLevel());
    }
}

void noticePlay() {
    if (isInPlay() == known.isInPlay) {
        return;
    }
    known.isInPlay = isInPlay();
    if (known.isInPlay) {
        tell<&Events::playStarted>();
        return;
    }
    noticeVehicle({});
    noticeWeapon(Weapon::None);
    noticeStars(0);
    tell<&Events::playEnded>();
}

void noticeMenu() {
    if (isMenuOpen() == known.isMenuOpen) {
        return;
    }
    known.isMenuOpen = isMenuOpen();
    if (known.isMenuOpen) {
        tell<&Events::menuOpened>();
    } else {
        tell<&Events::menuClosed>();
    }
}

} // namespace

void resetWatcher() {
    known = {};
}

void updateWatcher() {
    noticePlay();
    if (isInPlay()) {
        watchPlayer();
    }
    noticeMenu();
}

} // namespace ol
