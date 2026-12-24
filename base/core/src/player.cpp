#include "ol/player.hpp"

#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t endChase = 0x11ca4541; /* the reason */

/* The most crime points before the next level. */
int32_t pointsWithin(int32_t stars) {
    return stars < Player::mostStars ? natives::wantedPoints.call<int32_t>(stars + 1) - 1
                                     : natives::wantedPoints.call<int32_t>(Player::mostStars);
}

} // namespace

Player Player::current() {
    return natives::playerHandle.call<Player>();
}

Vehicle Player::lastVehicle() const {
    const Vehicle now = vehicle();
    return now.handle() ? now : natives::lastVehicle.call<Vehicle>();
}

int32_t Player::wantedLevel() const {
    return natives::wantedLevel.call<int32_t>(handle());
}

void Player::setWantedLevel(int32_t stars) const {
    if (stars <= 0) {
        natives::wantedEndChase.call(handle(), endChase, 0, 0);
        natives::wantedForgetCrimes.call(handle());
        natives::wantedEndSearch.call(handle());
        natives::wantedClear.call(handle(), 0);
        natives::wantedSet.call(handle(), 0);
        return;
    }
    const int32_t level = stars < mostStars ? stars : mostStars;
    /* Story moments allow fewer stars. */
    if (level > natives::wantedMax.call<int32_t>(0)) {
        natives::wantedSetMaxPoints.call(pointsWithin(level));
    }
    natives::wantedSet.call(handle(), level);
}

} // namespace ol
