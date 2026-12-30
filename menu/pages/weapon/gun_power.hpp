#pragma once

#include "ol/ol.hpp"

/*
 * How good a gun is, worked out from the numbers that the game shoots with. The parts on it do not count.
 *
 *     damage      of one shot at somebody close, as the game itself reckons with it: half of the pellets of a shotgun
 * hit range       how much of the damage is left on average over the longest distance of a fight stability   how many
 * quick shots it takes until the aim is at its worst
 */
struct GunPower {
    float damage = 0.0F; /* in the points that health has */
    float range = 0.0F;  /* 0 to 1, as the next one */
    float stability = 0.0F;
    float weight = 0.0F; /* the game's own number, from 1 for a pistol to 12 for a machine gun */

    /* Only a weapon that shoots bullets has any of it. */
    explicit operator bool() const { return damage > 0.0F; }

    static GunPower of(ol::Weapon weapon);
};

/* In the magazine that a gun has when it is new, or 0. */
int32_t roundsOf(ol::Weapon weapon);
