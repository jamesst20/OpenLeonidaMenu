#pragma once

#include "ol/ol.hpp"

/* What the dashboard of a vehicle shows. */
struct Dashboard {
    static constexpr int32_t reverse = -1;
    static constexpr int32_t neutral = 0;
    static constexpr int32_t drive = -2; /* of an electric vehicle, which only has this and reverse */

    bool hasRevs = false; /* or else both numbers below are 0 */
    float revs = 0.0F;    /* per minute */
    float most = 0.0F;    /* the engine goes no faster */

    bool hasGear = false; /* not for a petrol engine with a single gear, and not for boats and aircraft */
    int32_t gear = neutral;

    bool hasNitrous = false; /* a tank of its own */
    float nitrous = 0.0F;    /* how full it is, from 0 to 1 */

    /* Only what fits together: a vehicle can have no engine, and another version of the game can keep it elsewhere.
     * Both speeds are in metres per second, and the top speed is 0 when it is not known. */
    static Dashboard of(const ol::Vehicle &vehicle, float speed, float topSpeed);
};
