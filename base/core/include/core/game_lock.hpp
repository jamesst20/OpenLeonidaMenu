#pragma once

#include "ol/native.hpp"

namespace ol::detail {

/* Holds one of the game's locks while it is there. The same thread may take one again. */
class GameLock {
  public:
    explicit GameLock(const AddressId &lock) : lock_(lock.get()) { addresses::lockEnter.function<Use>()(lock_); }
    ~GameLock() { addresses::lockLeave.function<Use>()(lock_); }
    GameLock(const GameLock &) = delete;
    GameLock &operator=(const GameLock &) = delete;

  private:
    using Use = void(uintptr_t lock);

    uintptr_t lock_;
};

} // namespace ol::detail
