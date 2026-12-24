#pragma once

#include "ol/ol.hpp"

/* Holds one of the game's locks while it is there. The same thread may take one again. */
class GameLock {
  public:
    explicit GameLock(uintptr_t lock) : lock_(lock) { ol::addresses::lockEnter.function<Use>()(lock_); }
    ~GameLock() { ol::addresses::lockLeave.function<Use>()(lock_); }
    GameLock(const GameLock &) = delete;
    GameLock &operator=(const GameLock &) = delete;

  private:
    using Use = void(uintptr_t lock);

    uintptr_t lock_;
};
