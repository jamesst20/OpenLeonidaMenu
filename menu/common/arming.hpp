#pragma once

#include "ol/ol.hpp"

/* Gives weapons to people. The weapons arrive some frames later, and can be taken in the hands only then. */
class Arming {
  public:
    /* Returns false when the game refuses it. */
    bool give(const ol::Person &person, ol::Weapon weapon) {
        if (weapon == ol::Weapon::None || !person.inventory().giveWeapon(weapon)) {
            return false;
        }
        isWaiting_ = true;
        givenAt_ = ol::frameNumber();
        return true;
    }

    /* True once, when the last one has arrived. */
    bool isDone() {
        constexpr uint32_t arrivalFrames = 30;
        if (!isWaiting_ || ol::frameNumber() - givenAt_ <= arrivalFrames) {
            return false;
        }
        isWaiting_ = false;
        return true;
    }

    void forget() { isWaiting_ = false; }

  private:
    bool isWaiting_ = false;
    uint32_t givenAt_ = 0;
};
