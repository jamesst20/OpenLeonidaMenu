#pragma once

#include "ol/ol.hpp"

/* What is lost with a body. Weapons, ammo, money and everything else in the inventory stay with the character. */
class Belongings {
  public:
    static Belongings of(const ol::Person &person);

    /* Never less than what they have. */
    void giveArmourTo(const ol::Person &person) const;
    void giveHealthTo(const ol::Person &person) const;

  private:
    static constexpr int32_t plateCount = 6;

    float health_ = 0.0F; /* of all that they can have */
    float armour_[plateCount] = {};
};
