#pragma once

#include "ol/ol.hpp"

/* For an action that cannot be undone, so its first press only asks. */
class SecondPress {
  public:
    /* True for a press that comes soon after another one. Shows the question for the others. */
    bool confirms(const char *question) {
        constexpr uint32_t patience = 150; /* frames */
        if (askedAt_ != 0 && ol::frameNumber() - askedAt_ <= patience) {
            askedAt_ = 0;
            return true;
        }
        askedAt_ = ol::frameNumber();
        ol::showHelp(question);
        return false;
    }

  private:
    uint32_t askedAt_ = 0;
};
