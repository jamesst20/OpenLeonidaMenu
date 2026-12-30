#pragma once

#include "ol/ol.hpp"

/*
 * How well a vehicle drives, worked out from the numbers that the game drives it with. The best and the worst vehicle
 * on land set the scales:
 *
 *     acceleration   the root of the engine's power for each kilogram, as the speed after some seconds grows with it
 *     braking        the force of the brakes, which the game keeps for each kilogram already
 *     handling       the grip of the axle with less of it, and less for a heavy vehicle, which is slower to turn
 */
struct Performance {
    float topSpeed = 0.0F; /* metres per second */

    /* 0 to 1 */
    float acceleration = 0.0F;
    float braking = 0.0F;
    float handling = 0.0F; /* 0 when the game has no grip for it */

    explicit operator bool() const { return topSpeed > 0.0F; }

    /* As it is now, with its parts and what the menu changed. */
    static Performance of(const ol::Vehicle &vehicle);

    /* Of a new one. */
    static Performance of(ol::VehicleModel model);
};
