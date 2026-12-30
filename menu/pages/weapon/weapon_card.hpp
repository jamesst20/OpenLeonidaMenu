#pragma once

#include "ol/ol.hpp"

/* What the card beside the menu shows about a weapon: its picture, how good a gun is, and what kind it is. */
struct WeaponCard {
    ol::Weapon weapon = ol::Weapon::None;
    int32_t rounds = 0; /* in its magazine, or 0 for a weapon without one */

    /* A new one. */
    static WeaponCard of(ol::Weapon weapon);

    [[nodiscard]] ol::Texture picture() const;
    void write(ol::PictureFacts &out) const;
};
