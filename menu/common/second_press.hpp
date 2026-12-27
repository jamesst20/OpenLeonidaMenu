#pragma once

#include "ol/ol.hpp"

/* For an action that cannot be undone, so its first press only asks. */
class SecondPress {
  public:
    /* True for a press that comes soon after another one for the same thing, which has a number when there are several.
     * Shows the question for the others. */
    bool confirms(const char *question, int32_t thing = 0) {
        constexpr uint32_t patience = 150; /* frames */
        if (askedAt_ != 0 && thing == askedFor_ && ol::frameNumber() - askedAt_ <= patience) {
            askedAt_ = 0;
            return true;
        }
        askedAt_ = ol::frameNumber();
        askedFor_ = thing;
        ol::showHelp(question);
        return false;
    }

  private:
    uint32_t askedAt_ = 0;
    int32_t askedFor_ = 0;
};
