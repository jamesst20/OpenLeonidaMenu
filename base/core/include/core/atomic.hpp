#pragma once

#include "ol/types.hpp"

namespace ol {

/* A value that more than one thread uses. Reading sees everything that was written before the value was. */
template <typename T> class Atomic {
  public:
    constexpr Atomic() = default;
    explicit constexpr Atomic(T value) : value_(value) {}

    Atomic(const Atomic &) = delete;
    Atomic &operator=(const Atomic &) = delete;

    [[nodiscard]] T load() const {
        T value;
        __atomic_load(&value_, &value, __ATOMIC_ACQUIRE);
        return value;
    }

    void store(T value) { __atomic_store(&value_, &value, __ATOMIC_RELEASE); }

    /* Returns the value from before. */
    T exchange(T value) {
        T before;
        __atomic_exchange(&value_, &value, &before, __ATOMIC_ACQ_REL);
        return before;
    }

    T fetchOr(T bits) { return __atomic_fetch_or(&value_, bits, __ATOMIC_ACQ_REL); }

    /* Changes it only when it still has the expected value. */
    bool replace(T expected, T value) {
        return __atomic_compare_exchange(&value_, &expected, &value, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    }

  private:
    alignas(sizeof(T)) T value_ = {};
};

/* Lets one caller in at a time. The others are turned away, not kept waiting. */
class Gate {
  public:
    class Pass {
      public:
        explicit Pass(Atomic<bool> &taken) : taken_(taken), mine_(!taken.exchange(true)) {}
        ~Pass() {
            if (mine_) {
                taken_.store(false);
            }
        }

        Pass(const Pass &) = delete;
        Pass &operator=(const Pass &) = delete;

        explicit operator bool() const { return mine_; }

      private:
        Atomic<bool> &taken_;
        bool mine_;
    };

    [[nodiscard]] Pass enter() { return Pass(taken_); }
    void reset() { taken_.store(false); }

  private:
    Atomic<bool> taken_;
};

} // namespace ol
