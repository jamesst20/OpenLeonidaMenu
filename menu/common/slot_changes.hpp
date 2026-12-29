#pragma once

#include "ol/ol.hpp"

/* Asks before a slot in the settings loses what is in it, as nothing brings that back. */
class SlotChanges {
  public:
    bool canSave(bool isEmpty, int32_t slot) {
        return isEmpty || saving_.confirms("Press again to replace what is in this slot.", slot);
    }

    bool canClear(bool isEmpty, int32_t slot) {
        if (isEmpty) {
            ol::showProblem("This slot is empty.");
            return false;
        }
        return clearing_.confirms("Press again to clear this slot.", slot);
    }

  private:
    ol::SecondPress saving_;
    ol::SecondPress clearing_;
};
