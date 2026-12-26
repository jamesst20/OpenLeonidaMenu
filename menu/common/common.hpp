#pragma once

#include "ol/ol.hpp"

/* Small things that several pages use. */

/* The player's vehicle, but only while they drive it or sit in it. */
inline ol::Vehicle currentVehicle() {
    return ol::Player::current().vehicle();
}

/* Whether this frame is one of every `frames`, for work that need not be done all the time. */
inline bool isEvery(uint32_t frames) {
    return ol::frameNumber() % frames == 0;
}

/* Something that a mission needs is left alone, or the mission may fail or hang. */
inline bool isFree(const ol::Entity &entity) {
    return !entity.isFromMission();
}

/* Turns every switch of a feature off. */
void turnOff(const ol::Feature &feature);
